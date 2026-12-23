/*
 * ============================================================================
 *  МАТКА - `Модуль Аппаратной Трансляции Команд Актюаторам` - прошивка USB-BLE трансмиттера v0.1b
 *  Автор: ОЭЛ "Нолики ВР" - t.me/noliki_vr
 * ============================================================================
 *  Целевая плата:  Любая ESP32 с поддержкой BLE (ESP32, ESP32-C3, ESP32-S3 и др.)
 *  Стек:           NimBLE-Arduino (<NimBLEDevice.h>)
 *  Протокол:       USB Serial (115200 бод) <-> BLE Advertising (0xFF 0xFF),
 *                  без стандартного сопряжения Bluetooth (pairing-free)
 *  Назначение:     мост между сервером УЛЕЙ.0 и устройствами ITA ("Пчёлка") /
 *                  LTA ("Трутень"): принимает маяки DISCOVERY и рассылает
 *                  команды ACK / ASSIGN / COMMAND / MULTI из очереди в эфир
 * ============================================================================
 */

#include <Arduino.h>
#include <NimBLEDevice.h>

// ============================================================================
//  1. КОНФИГУРАЦИЯ И ОСНОВНЫЕ ПАРАМЕТРЫ
// ============================================================================
const String PING_ANCHOR   = "PING_TRANSMITTER";      // Запрос проверки порта от сервера УЛЕЙ.0
const String PONG_RESPONSE = "PONG_TRANSMITTER_OK";   // Ответ, подтверждающий что это наш донгл

// Идентификатор компании в Manufacturer Specific Data (0xFFFF = свой протокол)
#define MFG_ID_LO           0xFF
#define MFG_ID_HI           0xFF

const unsigned long TX_GUARD_MS        = 300;   // Через сколько мс тишины после последнего пакета гасить рекламу
const unsigned long PKT_HOLD_MS        = 60;    // Сколько пакет держится в эфире (~3 пакета при 20 мс интервале — надёжнее попадает в окно сканирования)
const unsigned long DISCOVERY_DEDUP_MS = 500;   // Интервал подавления повторных DISCOVERY от одного и того же GUID

const uint8_t Q_SIZE        = 32;               // Глубина очереди исходящих BLE-пакетов (по 20 байт)
const uint8_t D_SIZE        = 8;                // Размер кольца входящих строк DISCOVERY для вывода в Serial
const uint8_t DEDUP_SLOTS   = 8;                // Сколько последних GUID запоминать для анти-дубля DISCOVERY

// ============================================================================
//  2. ОПИСАНИЕ BLE-ПРОТОКОЛА (строго 20 байт полезной нагрузки)
// ============================================================================
// Типы пакетов:
//   0: DISCOVERY   (от устройства: GUID + заряд батареи)
//   1: PAIR_ACK    (от донгла: подтверждение привязки)
//   2: COMMAND     (от донгла: адресная мощность 0..255 по GUID)
//   3: ASSIGN_ID   (от донгла: назначение короткого ID 1..255 в поле power)
//   4: MULTI       (от донгла: групповая команда по битовой маске, до 128 устройств в кадре)
typedef struct struct_message {
    uint8_t  type;              // Тип пакета (0..4)
    char     guid[11];          // Строковый GUID вида "ITA-XXXXXX" или "LTA-XXXXXX" + '\0'
    uint8_t  power;             // Мощность мотора (0..255) или назначаемый ID (для type = 3)
    uint8_t  batteryPercent;    // Заряд батареи трекера (0..100%)
    uint32_t id_mask;           // Резерв под совместимость (дополняет структуру до 20 байт с выравниванием)
} struct_message;
static_assert(sizeof(struct_message) == 20, "struct_message must be 20 bytes");

// Групповой пакет MULTI (type 4): номера 1..255 разбиты на 2 блока по 128 бит
// Размер совпадает со struct_message (20 байт), поэтому приёмники проверяют длину как раньше
typedef struct multi_message {
    uint8_t type;               // 4
    uint8_t power;              // Общая мощность группы (0..255)
    uint8_t block;              // 0: номера 1..128, 1: номера 129..255
    uint8_t reserved;           // Выравнивание структуры ровно до 20 байт
    uint8_t mask[16];           // Битовая маска: бит (id - 1) % 128 в блоке
} multi_message;
static_assert(sizeof(multi_message) == 20, "multi_message must be 20 bytes");

// ============================================================================
//  3. ГЛОБАЛЬНОЕ СОСТОЯНИЕ, ОЧЕРЕДЬ ПЕРЕДАЧИ И БУФЕР DISCOVERY
// ============================================================================
NimBLEAdvertising* pAdv  = nullptr;
NimBLEScan*        pScan = nullptr;

volatile bool txBusy    = false;    // Флаг активной перенастройки рекламы (игнорируем собственный эфир)
unsigned long lastTxEnd = 0;        // Время завершения последней отправки пакета, мс
unsigned long pktStart  = 0;        // Время выхода текущего пакета в эфир, мс
bool onAir              = false;    // Идёт ли сейчас BLE-реклама с командой

// Очередь исходящих пакетов: пакеты уходят в эфир строго по очереди и не затирают друг друга
uint8_t txQueue[Q_SIZE][20];
uint8_t qHead  = 0;
uint8_t qCount = 0;

// Кэш дедупликации DISCOVERY (несколько слотов, чтобы маяки разных точек не перебивали друг друга)
struct DedupEntry {
    char          guid[11];
    unsigned long time;
};
DedupEntry dedupCache[DEDUP_SLOTS];
uint8_t    dedupIdx = 0;

// Кольцевой буфер строк DISCOVERY:
// BLE-колбэк (отдельная задача FreeRTOS) только кладёт строку в кольцо, а печатает её только loop()
// Это исключает перемешивание символов в Serial при параллельной работе задач
char             discLines[D_SIZE][32];
volatile uint8_t discHead = 0;
volatile uint8_t discTail = 0;

// ============================================================================
//  4. ВАЛИДАЦИЯ GUID И ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ
// ============================================================================
// Проверяет, что GUID соответствует формату "ITA-XXXXXX" или "LTA-XXXXXX" (6 hex-символов + '\0')
bool isValidGuid(const char* g) {
    if (memcmp(g, "ITA-", 4) != 0 && memcmp(g, "LTA-", 4) != 0) return false;
    for (int i = 4; i < 10; i++) {
        char c = g[i];
        bool ok = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
        if (!ok) return false;
    }
    return (g[10] == '\0');
}

// Проверяет, приходил ли DISCOVERY от этого GUID за последние DISCOVERY_DEDUP_MS
bool isDuplicateDiscovery(const char* guid, unsigned long now) {
    for (uint8_t i = 0; i < DEDUP_SLOTS; i++) {
        if (dedupCache[i].guid[0] != '\0' && strcmp(dedupCache[i].guid, guid) == 0) {
            if ((now - dedupCache[i].time) < DISCOVERY_DEDUP_MS) {
                return true;
            }
            dedupCache[i].time = now;
            return false;
        }
    }
    strncpy(dedupCache[dedupIdx].guid, guid, 10);
    dedupCache[dedupIdx].guid[10] = '\0';
    dedupCache[dedupIdx].time = now;
    dedupIdx = (dedupIdx + 1) % DEDUP_SLOTS;
    return false;
}

// Выгружает накопленные строки DISCOVERY из кольца в Serial (вызывается из loop())
void flushDiscovery() {
    while (discTail != discHead) {
        Serial.println(discLines[discTail]);
        discTail = (discTail + 1) % D_SIZE;
    }
}

// ============================================================================
//  5. ПРИЁМ РУКОПОЖАТИЙ DISCOVERY ОТ УСТРОЙСТВ (BLE SCAN)
// ============================================================================
class ScanCallbacks : public NimBLEAdvertisedDeviceCallbacks {
    void onResult(NimBLEAdvertisedDevice* dev) override {
        if (txBusy) return;
        if (!dev->haveManufacturerData()) return;

        std::string mfg = dev->getManufacturerData();
        // Отсеиваем короткие пакеты и чужие устройства с другим Company ID
        if (mfg.length() < 2 + sizeof(struct_message)) return;
        if ((uint8_t)mfg[0] != MFG_ID_LO || (uint8_t)mfg[1] != MFG_ID_HI) return;

        struct_message rx;
        memcpy(&rx, mfg.data() + 2, sizeof(rx));
        rx.guid[10] = '\0'; // Защита от мусора без завершающего нуля

        if (rx.type != 0) return;          // Принимаем только PACKET_DISCOVERY
        if (!isValidGuid(rx.guid)) return;

        unsigned long now = millis();
        if (isDuplicateDiscovery(rx.guid, now)) return;

        uint8_t next = (discHead + 1) % D_SIZE;
        if (next == discTail) return;      // Кольцо заполнено: пропускаем, устройство пришлет повторно
        snprintf(discLines[discHead], sizeof(discLines[0]),
                 "DISCOVERY:%s:%u", rx.guid, (unsigned)rx.batteryPercent);
        discHead = next;
    }
};

// ============================================================================
//  6. ОТПРАВКА КОМАНД В ЭФИР И ОЧЕРЕДЬ ПАКЕТОВ
// ============================================================================
// Формирует BLE-рекламу с 20-байтной командой и запускает ее в эфир
void startAdvertising(const uint8_t* data) {
    txBusy = true;
    if (onAir) {
        pAdv->stop();
    }

    NimBLEAdvertisementData advData;
    advData.setFlags(0x06);

    uint8_t mfg[2 + sizeof(struct_message)];
    mfg[0] = MFG_ID_LO;
    mfg[1] = MFG_ID_HI;
    memcpy(mfg + 2, data, 20);

    advData.setManufacturerData(std::string((char*)mfg, sizeof(mfg)));
    pAdv->setAdvertisementData(advData);
    pAdv->setMinInterval(32);   // 20 мс (в единицах 0.625 мс)
    pAdv->setMaxInterval(32);
    pAdv->start(0);

    lastTxEnd = millis();
    pktStart  = lastTxEnd;
    onAir     = true;
    txBusy    = false;
}

// Кладёт пакет в очередь (точный дубликат уже ждущего пакета не добавляется
// при переполнении вытесняется самый старый пакет)
void enqueuePacket(const uint8_t* data) {
    for (uint8_t i = 0; i < qCount; i++) {
        if (memcmp(txQueue[(qHead + i) % Q_SIZE], data, 20) == 0) return;
    }
    if (qCount == Q_SIZE) {
        qHead = (qHead + 1) % Q_SIZE;
        qCount--;
    }
    memcpy(txQueue[(qHead + qCount) % Q_SIZE], data, 20);
    qCount++;
}

// Упаковывает одиночную команду (ACK / COMMAND / ASSIGN_ID) в struct_message и ставит в очередь
void broadcastMessage(uint8_t type, const char* guid, uint8_t power) {
    struct_message tx;
    memset(&tx, 0, sizeof(tx));
    tx.type = type;
    if (guid) {
        strncpy(tx.guid, guid, sizeof(tx.guid) - 1);
        tx.guid[10] = '\0';
    }
    tx.power = power;
    enqueuePacket((const uint8_t*)&tx);
}

// Отправляет следующий пакет из очереди, когда предыдущий отработал свои PKT_HOLD_MS
void pumpTx() {
    if (qCount == 0) return;
    if (onAir && (millis() - pktStart < PKT_HOLD_MS)) return;

    uint8_t data[20];
    memcpy(data, txQueue[qHead], 20);
    qHead = (qHead + 1) % Q_SIZE;
    qCount--;
    startAdvertising(data);
}

// ============================================================================
//  7. РАЗБОР ТЕКСТОВЫХ КОМАНД ИЗ USB SERIAL (ОТ СЕРВЕРА УЛЕЙ.0)
// ============================================================================
void handleSerialCommand(String& input) {
    input.trim();
    if (input.length() == 0) return;

    // 1. Проверка связи с донглом
    if (input == PING_ANCHOR) {
        Serial.println(PONG_RESPONSE);
        return;
    }

    // 2. Подтверждение привязки: ACK:ITA-XXXXXX
    if (input.startsWith("ACK:")) {
        String guid = input.substring(4);
        guid.trim();
        if (guid.length() > 0) {
            broadcastMessage(1, guid.c_str(), 0);
        }
        return;
    }

    // 3. Назначение короткого ID: ASSIGN:ITA-XXXXXX:2 (диапазон ID: 1..255)
    if (input.startsWith("ASSIGN:")) {
        int sep1 = input.indexOf(':', 0);
        if (sep1 > 0) {
            int sep2 = input.indexOf(':', sep1 + 1);
            if (sep2 > 0) {
                String guid = input.substring(sep1 + 1, sep2);
                guid.trim();
                int idVal = input.substring(sep2 + 1).toInt();
                if (guid.length() > 0 && idVal >= 1 && idVal <= 255) {
                    uint8_t id = (uint8_t)idVal;
                    broadcastMessage(3, guid.c_str(), id); // type = 3, поле power переносит ID
                    Serial.print("Assigned ID ");
                    Serial.print(id);
                    Serial.print(" to ");
                    Serial.println(guid);
                }
            }
        }
        return;
    }

    // 4. Групповая команда: MULTI:1,2,3:255 (ID 1..255, мощность 0..255)
    if (input.startsWith("MULTI:")) {
        int sep1 = input.indexOf(':', 0);
        if (sep1 > 0) {
            int sep2 = input.indexOf(':', sep1 + 1);
            if (sep2 > 0) {
                String ids = input.substring(sep1 + 1, sep2);
                int pwrVal = constrain(input.substring(sep2 + 1).toInt(), 0, 255);
                uint8_t pwr = (uint8_t)pwrVal;

                uint8_t masks[2][16];
                memset(masks, 0, sizeof(masks));
                int start = 0;
                for (unsigned int i = 0; i <= ids.length(); i++) {
                    if (i == ids.length() || ids[i] == ',') {
                        int id = ids.substring(start, i).toInt();
                        if (id >= 1 && id <= 255) {
                            int bit = (id - 1) % 128;
                            masks[(id - 1) / 128][bit / 8] |= (1 << (bit % 8));
                        }
                        start = i + 1;
                    }
                }

                // Кладём в очередь только те блоки (0 или 1), где выбран хотя бы один ID
                for (uint8_t blk = 0; blk < 2; blk++) {
                    bool any = false;
                    for (int k = 0; k < 16; k++) {
                        if (masks[blk][k]) {
                            any = true;
                            break;
                        }
                    }
                    if (!any) continue;

                    multi_message mm;
                    memset(&mm, 0, sizeof(mm));
                    mm.type  = 4;
                    mm.power = pwr;
                    mm.block = blk;
                    memcpy(mm.mask, masks[blk], 16);
                    enqueuePacket((const uint8_t*)&mm);
                }
            }
        }
        return;
    }

    // 5. Формат для кнопки "ТЕСТ": ITA-XXXXXX 255
    int sep = input.indexOf(' ');
    if (sep > 0) {
        String guid = input.substring(0, sep);
        guid.trim();
        int pwrVal = constrain(input.substring(sep + 1).toInt(), 0, 255);
        if (guid.length() > 0) {
            broadcastMessage(2, guid.c_str(), (uint8_t)pwrVal);
        }
    }
}

// ============================================================================
//  8. ИНИЦИАЛИЗАЦИЯ И ОСНОВНОЙ ЦИКЛ
// ============================================================================
void setup() {
    Serial.begin(115200);
    Serial.setTimeout(20);
    delay(500);

    memset(dedupCache, 0, sizeof(dedupCache));

    NimBLEDevice::init("QUEEN");

    pAdv  = NimBLEDevice::getAdvertising();
    pScan = NimBLEDevice::getScan();
    pScan->setAdvertisedDeviceCallbacks(new ScanCallbacks(), true);
    pScan->setActiveScan(false);
    pScan->setInterval(100);
    pScan->setWindow(100);
    pScan->start(0, nullptr, false);

    Serial.println("NimBLE Transmitter ready");
}

void loop() {
    pumpTx();
    flushDiscovery();

    // Гасим BLE-рекламу только если она реально запущена и очередь пуста дольше TX_GUARD_MS
    if (onAir && qCount == 0 && (millis() - lastTxEnd > TX_GUARD_MS)) {
        pAdv->stop();
        onAir = false;
    }

    if (Serial.available() > 0) {
        String input = Serial.readStringUntil('\n');
        handleSerialCommand(input);
    }
}
