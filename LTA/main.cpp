/*
 * ============================================================================
 *  LTA ("Трутень") - прошивка беспроводного контроллера линейного привода v0.1b
 *  Автор: ОЭЛ "Нолики ВР" - t.me/noliki_vr 
 * ============================================================================
 *  Целевая плата:  ESP32-C3 Super Mini
 *  Целевой ШИМ:    BTS7960
 *  Протокол:       BLE Advertising / Manufacturer Specific Data (0xFF 0xFF),
 *                  без стандартного сопряжения Bluetooth (pairing-free)
 *  Назначение:     приём команд мощности от сервера УЛЕЙ.0 через USB-донгл,
 *                  управление линейным приводом через ШИМ
 * ============================================================================
 */

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEAdvertising.h>

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
#include <esp_mac.h>
#endif

// ============================================================================
//  1. КОНФИГУРАЦИЯ ПИНОВ И ОСНОВНЫЕ ПАРАМЕТРЫ
// ============================================================================
#define PIN_RPWM    4       // Прямое направление (Forward PWM)
#define PIN_LPWM    5       // Обратное направление (Reverse PWM)
#define PIN_R_EN    2       // Разрешение правого плеча (Enable Forward)
#define PIN_L_EN    3       // Разрешение левого плеча (Enable Reverse)
#define LED_PIN     8       // Встроенный светодиод ESP32-C3 Super Mini (активный LOW)

#define PWM_FREQ    5000    // Частота ШИМ, Гц (для HW-039 обычно 1–25 кГц)
#define PWM_RES     8       // Разрядность ШИМ, бит (0..255)
#define PWM_CH_R    0       // Канал LEDC для RPWM (используется в ESP32 Arduino 2.x)
#define PWM_CH_L    1       // Канал LEDC для LPWM (используется в ESP32 Arduino 2.x)

// Таймаут безопасности: если пакеты не приходят дольше 500 мс, привод останавливается,
// чтобы шток не упёрся в край при потере связи или зависании сервера.
#define COMMAND_TIMEOUT_MS 500

// ============================================================================
//  2. ОПИСАНИЕ BLE-ПРОТОКОЛА (строго 20 байт полезной нагрузки)
// ============================================================================
#define COMPANY_ID_LSB  0xFF
#define COMPANY_ID_MSB  0xFF

enum PacketType {
    PACKET_DISCOVERY = 0,   // Маяк от платы: GUID и заряд батареи
    PACKET_PAIR_ACK  = 1,   // Подтверждение привязки от сервера
    PACKET_COMMAND   = 2,   // Прямая команда мощности (0..255) по GUID (используется кнопкой «ТЕСТ»)
    PACKET_ASSIGN_ID = 3,   // Назначение короткого ID (1..255) в поле power
    PACKET_MULTI     = 4    // Групповая команда по битовой маске (до 128 устройств в одном пакете)
};

// Обычный пакет (строго 20 байт)
typedef struct struct_message {
    uint8_t  type;
    char     guid[11];      // "LTA-XXXXXX\0"
    uint8_t  power;         // Для COMMAND: 0=стоп, 1..127=вперёд, 128..255=назад; для ASSIGN_ID: myId
    uint8_t  batteryPercent;
    uint32_t id_mask;       // Резерв под совместимость (размер структуры строго 20 байт)
} struct_message;
static_assert(sizeof(struct_message) == 20, "struct_message must be 20 bytes");

// Групповой пакет MULTI (строго 20 байт): блок номеров 1..128 (0) / 129..255 (1)
typedef struct __attribute__((packed)) multi_message {
    uint8_t type;
    uint8_t power;
    uint8_t block;
    uint8_t reserved;       // Выравнивание структуры ровно до 20 байт
    uint8_t mask[16];       // Битовая маска: 16 байт * 8 бит = 128 устройств
} multi_message;
static_assert(sizeof(multi_message) == 20, "multi_message must be 20 bytes");

// ============================================================================
//  3. ГЛОБАЛЬНОЕ СОСТОЯНИЕ УСТРОЙСТВА
// ============================================================================
enum State { SEARCHING, CONNECTED, ACTION };
volatile State currentState = SEARCHING;

char myGuid[11];
volatile uint8_t myId = 0;

volatile unsigned long lastPacketTime = 0;
volatile bool ledFlashActive = false;
volatile unsigned long ledFlashStart = 0;
volatile bool needStopAdv = false;      // Остановку рекламы делаем из loop(), а не внутри BLE callback
volatile bool needStatusBeacon = false; // Флаг отправки 1-сек. ответа DISCOVERY после PACKET_COMMAND(0)

bool advActive = false;                 // Текущее состояние BLE-рекламы
unsigned long lastBeacon = 0;
unsigned long statusAdvUntil = 0;       // Время окончания короткого ответа статуса (0 = не активен)
unsigned long lastRedBlink = 0;
bool redBlinkState = false;

const unsigned long LED_FLASH_MS = 150;
const unsigned long BEACON_INTERVAL_MS = 1000;

// ============================================================================
//  4. BLE-объекты
// ============================================================================
BLEScan* pBLEScan = nullptr;
BLEAdvertising* pBLEAdvertising = nullptr;

// ============================================================================
//  5. Аппаратная обёртка для ШИМ (ESP32 Arduino 2.x и 3.x)
// ============================================================================
inline void pwmInit() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcAttach(PIN_RPWM, PWM_FREQ, PWM_RES);
    ledcAttach(PIN_LPWM, PWM_FREQ, PWM_RES);
#else
    ledcSetup(PWM_CH_R, PWM_FREQ, PWM_RES);
    ledcSetup(PWM_CH_L, PWM_FREQ, PWM_RES);
    ledcAttachPin(PIN_RPWM, PWM_CH_R);
    ledcAttachPin(PIN_LPWM, PWM_CH_L);
#endif
}

inline void pwmWriteR(uint8_t duty) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcWrite(PIN_RPWM, duty);
#else
    ledcWrite(PWM_CH_R, duty);
#endif
}

inline void pwmWriteL(uint8_t duty) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcWrite(PIN_LPWM, duty);
#else
    ledcWrite(PWM_CH_L, duty);
#endif
}

// ============================================================================
//  6. Генерация уникального GUID из BLE MAC-адреса
// ============================================================================
void generateGuid() {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_BT);
    snprintf(myGuid, sizeof(myGuid), "LTA-%02X%02X%02X", mac[3], mac[4], mac[5]);
    myGuid[10] = '\0';
}

// ============================================================================
//  7. Управление драйвером HW-039 (BTS7960)
// ============================================================================
// Диапазон power:
//   0        -> стоп, оба плеча выключены (R_EN = LOW, L_EN = LOW)
//   1..127   -> прямое направление (RPWM = 1..255, LPWM = 0)
//   128..255 -> обратное направление (RPWM = 0, LPWM = 1..255)
// Используется map(), чтобы power=128 не давал нулевой ШИМ, а края достигали полных 255
void motorSet(uint8_t power) {
    if (power == 0) {
        pwmWriteR(0);
        pwmWriteL(0);
        digitalWrite(PIN_R_EN, LOW);
        digitalWrite(PIN_L_EN, LOW);
        return;
    }

    digitalWrite(PIN_R_EN, HIGH);
    digitalWrite(PIN_L_EN, HIGH);

    if (power <= 127) {
        uint8_t duty = (uint8_t)map(power, 1, 127, 1, 255);
        pwmWriteR(duty);
        pwmWriteL(0);
    } else {
        uint8_t duty = (uint8_t)map(power, 128, 255, 1, 255);
        pwmWriteR(0);
        pwmWriteL(duty);
    }
}

// ============================================================================
//  8. BLE-РЕКЛАМА (ОТПРАВКА ПИНГОВ ОБНАРУЖЕНИЯ И СТАТУСА)
// ============================================================================
void startDiscoveryAdvertising() {
    BLEAdvertisementData advData;
    advData.setFlags(0x06);

    uint8_t mfg[2 + sizeof(struct_message)];
    mfg[0] = COMPANY_ID_LSB;
    mfg[1] = COMPANY_ID_MSB;

    struct_message tx;
    memset(&tx, 0, sizeof(tx));
    tx.type = PACKET_DISCOVERY;
    strncpy(tx.guid, myGuid, sizeof(tx.guid) - 1);
    tx.guid[10] = '\0';
    tx.power = 0;
    tx.batteryPercent = 100; // Для сетевого питания линейного привода отдаётся 100%
    memcpy(mfg + 2, &tx, sizeof(tx));

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    advData.setManufacturerData(String((const char*)mfg, sizeof(mfg)));
#else
    advData.setManufacturerData(std::string((const char*)mfg, sizeof(mfg)));
#endif

    if (advActive) {
        pBLEAdvertising->stop();
    }
    pBLEAdvertising->setAdvertisementData(advData);
    pBLEAdvertising->start();
    advActive = true;
}

// ============================================================================
//  9. ПРИЁМ И РАЗБОР ВХОДЯЩИХ BLE-ПАКЕТОВ
// ============================================================================
class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) override {
        if (!advertisedDevice.haveManufacturerData()) return;

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
        String mfg = advertisedDevice.getManufacturerData();
        const size_t mfgLen = mfg.length();
        const uint8_t* mfgData = (const uint8_t*)mfg.c_str();
#else
        std::string mfg = advertisedDevice.getManufacturerData();
        const size_t mfgLen = mfg.length();
        const uint8_t* mfgData = (const uint8_t*)mfg.data();
#endif

        // Проверяем минимальную длину и префикс компании 0xFF 0xFF
        if (mfgLen < 2 + sizeof(struct_message)) return;
        if (mfgData[0] != COMPANY_ID_LSB || mfgData[1] != COMPANY_ID_MSB) return;

        struct_message rx;
        char rxGuid[11];
        rxGuid[0] = '\0';
        bool addressedToMe = false;

        // Разбираем пакет MULTI или обычный пакет
        if (mfgData[2] == PACKET_MULTI) {
            multi_message mm;
            memcpy(&mm, mfgData + 2, sizeof(mm));
            memset(&rx, 0, sizeof(rx));
            rx.type = PACKET_MULTI;
            rx.power = mm.power;

            uint8_t localId = myId;
            if (localId > 0) {
                uint8_t blk = (localId - 1) / 128;
                uint8_t bit = (localId - 1) % 128;
                if (mm.block == blk && (mm.mask[bit / 8] & (1 << (bit % 8)))) {
                    addressedToMe = true;
                }
            }
        } else {
            memcpy(&rx, mfgData + 2, sizeof(rx));
            memcpy(rxGuid, rx.guid, 10);
            rxGuid[10] = '\0';
        }

        // Проверяем адресацию по типу пакета
        if (rx.type == PACKET_ASSIGN_ID) {
            if (strcmp(rxGuid, myGuid) == 0 && rx.power > 0) {
                myId = rx.power;
                addressedToMe = true;
                if (currentState == SEARCHING) {
                    ledFlashActive = true;
                    ledFlashStart = millis();
                }
                currentState = CONNECTED;
            }
        } else if (rx.type == PACKET_MULTI) {
            // Адресация по битовой маске уже проверена выше
        } else if (rx.type == PACKET_COMMAND || rx.type == PACKET_PAIR_ACK) {
            if (strcmp(rxGuid, myGuid) == 0) {
                addressedToMe = true;
            }
        } else {
            return;
        }

        if (!addressedToMe) return;

        lastPacketTime = millis();
        // Просим loop() остановить рекламу - не вызываем BLE stop() напрямую из callback
        if (advActive) {
            needStopAdv = true;
        }

        // Обработка рукопожатия
        if (rx.type == PACKET_PAIR_ACK) {
            if (currentState == SEARCHING) {
                currentState = CONNECTED;
                ledFlashActive = true;
                ledFlashStart = millis();
            }
        }
        // Обработка команд движения (и MULTI, и прямая команда по GUID)
        else if (rx.type == PACKET_COMMAND || rx.type == PACKET_MULTI) {
            if (rx.power > 0) {
                motorSet(rx.power);
                currentState = ACTION;
            } else {
                motorSet(0);
                currentState = CONNECTED;
                // Ответ на heartbeat / остановку по прямой команде (как в ITA)
                if (rx.type == PACKET_COMMAND) {
                    needStopAdv = false;
                    needStatusBeacon = true;
                }
            }
        }
    }
};

// ============================================================================
//  10. ИНДИКАЦИЯ СОСТОЯНИЯ НА СВЕТОДИОДЕ
// ============================================================================
// На ESP32-C3 Super Mini светодиод активный LOW (LOW = вкл, HIGH = выкл)
void updateLed() {
    unsigned long now = millis();
    if (ledFlashActive && (now - ledFlashStart >= LED_FLASH_MS)) {
        ledFlashActive = false;
    }

    // 1. Короткая вспышка при привязке (PAIR_ACK / ASSIGN_ID)
    if (ledFlashActive) {
        digitalWrite(LED_PIN, LOW);
        return;
    }

    // 2. Привод работает (ACTION) - светодиод горит постоянно
    if (currentState == ACTION) {
        digitalWrite(LED_PIN, LOW);
        return;
    }

    // 3. Поиск сервера (SEARCHING) - мигание раз в 500 мс
    if (currentState == SEARCHING) {
        if (now - lastRedBlink >= 500) {
            lastRedBlink = now;
            redBlinkState = !redBlinkState;
        }
        digitalWrite(LED_PIN, redBlinkState ? LOW : HIGH);
        return;
    }

    // 4. Подключен, в ожидании (CONNECTED) - светодиод выключен
    digitalWrite(LED_PIN, HIGH);
}

// ============================================================================
//  11. ИНИЦИАЛИЗАЦИЯ И ОСНОВНОЙ ЦИКЛ
// ============================================================================
void setup() {
    // Светодиод
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, HIGH);

    // Драйвер HW-039 (сразу выключаем оба плеча для безопасности)
    pinMode(PIN_R_EN, OUTPUT);
    pinMode(PIN_L_EN, OUTPUT);
    digitalWrite(PIN_R_EN, LOW);
    digitalWrite(PIN_L_EN, LOW);

    pwmInit();
    pwmWriteR(0);
    pwmWriteL(0);

    // BLE-стек
    BLEDevice::init("LTA_Tracker");
    generateGuid();

    pBLEAdvertising = BLEDevice::getAdvertising();
    pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks(), true);
    pBLEScan->setActiveScan(false);
    pBLEScan->setInterval(100);
    pBLEScan->setWindow(100);
    pBLEScan->start(0, nullptr, false);

    startDiscoveryAdvertising();
}

void loop() {
    unsigned long now = millis();

    // Остановка маяка после получения пакета от сервера
    if (needStopAdv) {
        needStopAdv = false;
        statusAdvUntil = 0;
        if (advActive) {
            pBLEAdvertising->stop();
            advActive = false;
        }
    }

    // Короткий 1-секундный ответ DISCOVERY (на heartbeat или PACKET_COMMAND с power=0)
    if (needStatusBeacon) {
        needStatusBeacon = false;
        startDiscoveryAdvertising();
        statusAdvUntil = now + BEACON_INTERVAL_MS;
    }

    // Автоматическая остановка 1-секундного ответа статуса
    if (statusAdvUntil > 0 && (long)(now - statusAdvUntil) >= 0) {
        statusAdvUntil = 0;
        if (advActive && currentState != SEARCHING) {
            pBLEAdvertising->stop();
            advActive = false;
        }
    }

    // Пока не привязаны - повторяем маяк DISCOVERY раз в секунду
    if (currentState == SEARCHING && (now - lastBeacon >= BEACON_INTERVAL_MS)) {
        lastBeacon = now;
        startDiscoveryAdvertising();
    }

    // Аварийная остановка привода при потере пакетов дольше COMMAND_TIMEOUT_MS
    unsigned long lastPkt = lastPacketTime;
    if (lastPkt > 0 && (now - lastPkt > COMMAND_TIMEOUT_MS)) {
        if (currentState == ACTION) {
            motorSet(0);
            currentState = CONNECTED;
        }
    }

    updateLed();
    delay(20);
}
