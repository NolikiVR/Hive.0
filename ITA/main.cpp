/*
 * ============================================================================
 *  ITA («Пчёлка») - прошивка беспроводного BLE-вибротрекера v0.1b
 *  Автор: ОЭЛ "Нолики ВР" - t.me/noliki_vr 
 * ============================================================================
 *  Целевая плата:  Seeed Studio XIAO nRF52840 (стек Adafruit Bluefruit)
 *  Целевой вибромотор:  Модуль вибромоторчика с ШИМ управлением
 *  Протокол:       BLE Advertising / Manufacturer Specific Data (0xFF 0xFF),
 *                  без стандартного сопряжения Bluetooth (pairing-free).
 *  Назначение:     приём команд мощности от сервера УЛЕЙ.0 через USB-донгл,
 *                  управление вибромотором по 8-битному ШИМ и отправка заряда АКБ
 * ============================================================================
 */

#include <Arduino.h>
#include <bluefruit.h>

// ============================================================================
//  1. КОНФИГУРАЦИЯ ПИНОВ И ОСНОВНЫЕ ПАРАМЕТРЫ
// ============================================================================
#define MOTOR_PIN               1       // Пин выхода ШИМ на ключ (MOSFET/транзистор) мотора
#define LED_R_PIN               LED_RED
#define LED_G_PIN               LED_GREEN
#define LED_B_PIN               LED_BLUE
#define BATTERY_ENABLE          14      // P0.14 (сырой номер Nordic): LOW включает делитель АКБ
#define CHG_PIN                 17      // P0.17 (сырой номер Nordic): LOW = идёт зарядка

#define LED_ON                  LOW     // Встроенный RGB-диод XIAO управляется низким уровнем
#define LED_OFF                 HIGH
#define PWM_RESOLUTION          8       // Разрядность ШИМ: 0..255
#define COMMAND_TIMEOUT_MS      500     // Таймаут безопасности: выключить мотор, если пакеты пропали

// ============================================================================
//  2. ПАРАМЕТРЫ ИЗМЕРЕНИЯ БАТАРЕИ
// ============================================================================
// Штатный делитель Seeed XIAO nRF52840 по схеме: (1 МОм + 510 кОм) / 510 кОм = 2.9608f.
// В паре с опорой AR_INTERNAL_2_4 работает «из коробки» без ручной калибровки.
#define VBAT_DIVIDER            (1510.0f / 510.0f)
#define BAT_UPDATE_MS           5000    // Период фонового замера напряжения АКБ, мс
#define BAT_REST_AFTER_MOTOR_MS 1500    // Пауза после остановки мотора перед замером, мс

// Идентификатор компании в Manufacturer Specific Data (0xFFFF = тестовый/свой протокол)
#define MFG_ID_LO               0xFF
#define MFG_ID_HI               0xFF

// ============================================================================
//  3. ОПИСАНИЕ BLE-ПРОТОКОЛА (строго 20 байт полезной нагрузки)
// ============================================================================
enum PacketType {
    PACKET_DISCOVERY = 0,   // Маяк от трекера: GUID + текущий процент заряда
    PACKET_PAIR_ACK  = 1,   // Подтверждение привязки от сервера
    PACKET_COMMAND   = 2,   // Адресная команда мощности (0..255) по GUID
    PACKET_ASSIGN_ID = 3,   // Назначение короткого ID (1..255) в поле
    PACKET_MULTI     = 4    // Групповая команда на блок до 128 устройств по битовой маске
};

// Обычный пакет управления / обнаружения (20 байт с учётом выравнивания)
typedef struct struct_message {
    uint8_t  type;              // Тип пакета (PacketType)
    char     guid[11];          // Строковый GUID вида "ITA-XXXXXX" + '\0'
    uint8_t  power;             // Мощность мотора (0..255) или назначаемый ID (для PACKET_ASSIGN_ID)
    uint8_t  batteryPercent;    // Заряд батареи (0..100%)
    uint32_t id_mask;           // Резерв (дополняет структуру до 20 байт)
} struct_message;
static_assert(sizeof(struct_message) == 20, "struct_message must be 20 bytes");

// Групповой пакет MULTI (type 4): до 128 устройств в одном кадре
typedef struct multi_message {
    uint8_t type;               // PACKET_MULTI
    uint8_t power;              // Общая мощность для выбранной группы (0..255)
    uint8_t block;              // Блок ID: 0 -> ID 1..128, 1 -> ID 129..255
    uint8_t reserved;           // Пустой байт-заглушка для выравнивания структуры до ровных 20 байт
    uint8_t mask[16];           // Битовая маска (16 * 8 = 128 бит)
} multi_message;
static_assert(sizeof(multi_message) == 20, "multi_message must be 20 bytes");

// ============================================================================
//  4. ГЛОБАЛЬНОЕ СОСТОЯНИЕ УСТРОЙСТВА
// ============================================================================
enum State { SEARCHING, CONNECTED, ACTION };
State currentState = SEARCHING;

char myGuid[11];                        // Уникальный адрес вида "ITA-XXXXXX"
uint8_t myId = 0;                       // Короткий ID (1..255), выданный сервером (0 = ещё не выдан)
unsigned long lastPacketTime = 0;       // Время последнего адресованного нам пакета, мс
unsigned long lastRedBlink = 0;         // Таймер мигания красного светодиода в режиме поиска
bool redBlinkState = false;

volatile bool advSuppressed = false;    // Флаг подавления фоновых маяков после входа в связь
volatile unsigned long lastMotorOff = 0;// Время последнего выключения мотора (для замера АКБ)

// ============================================================================
//  5. ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ (LED И GUID)
// ============================================================================
// Быстрое переключение красного и зелёного каналов встроенного RGB-диода
inline void setLed(bool r, bool g) {
    digitalWrite(LED_R_PIN, r ? LED_ON : LED_OFF);
    digitalWrite(LED_G_PIN, g ? LED_ON : LED_OFF);
}

// Формирует уникальный GUID вида "ITA-XXXXXX" из последних 3 байтов BLE MAC-адреса
void generateGuid() {
    uint8_t mac[6];
    Bluefruit.getAddr(mac);
    snprintf(myGuid, sizeof(myGuid), "ITA-%02X%02X%02X", mac[3], mac[4], mac[5]);
    myGuid[10] = '\0';
}

// ============================================================================
//  6. КОНТРОЛЬ ЗАРЯДКИ И ИЗМЕРЕНИЕ НАПРЯЖЕНИЯ БАТАРЕИ
// ============================================================================
// Проверка статуса контроллера зарядки XIAO (P0.17 = LOW во время зарядки)
bool isCharging() {
    nrf_gpio_cfg_input(CHG_PIN, NRF_GPIO_PIN_PULLUP);
    return (nrf_gpio_pin_read(CHG_PIN) == 0);
}

// Табличная кривая разряда LiPo (с запасом сверху: 4.15 В = 100%, чтобы не висело 78–95% на полном АКБ)
static const float   VT[] = {
    3.30f, 3.55f, 3.68f, 3.74f, 3.79f, 3.84f, 3.89f, 3.95f, 4.02f, 4.09f, 4.15f
};
static const uint8_t PT[] = {
    0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100
};
#define CURVE_N (sizeof(VT) / sizeof(VT[0]))

static uint8_t batPercent   = 100;      // Кэшированное значение % (отправляется в донгл)
static float   vbatFiltered = 0.0f;     // Сглаженное напряжение АКБ, В
static bool    batInit      = false;    // Был ли уже выполнен первый замер
static bool    wasCharging  = false;    // Предыдущее состояние зарядки

// Линейная интерполяция по кривой LiPo с округлением до шага 10% (0, 10, 20, ..., 100)
uint8_t voltageToPercent(float v) {
    if (v <= VT[0]) return 0;
    if (v >= VT[CURVE_N - 1]) return 100;
    for (size_t i = 1; i < CURVE_N; i++) {
        if (v <= VT[i]) {
            float k = (v - VT[i - 1]) / (VT[i] - VT[i - 1]);
            float pct = PT[i - 1] + k * (PT[i] - PT[i - 1]);
            return (uint8_t)((int)((pct + 5.0f) / 10.0f) * 10);
        }
    }
    return 100;
}

// Аппаратное чтение напряжения АКБ через делитель (P0.14 = LOW включает, INPUT отключает)
// PIN_VBAT = AIN7/P0.31, стандартная опора AR_INTERNAL_2_4 (2.4 В), 12-битный АЦП
float readBatteryVoltage() {
    nrf_gpio_cfg_output(BATTERY_ENABLE);
    nrf_gpio_pin_clear(BATTERY_ENABLE);   // LOW - подключить делитель к земле
    delay(20);                            // Даём высокоомному делителю стабилизироваться

    analogReference(AR_INTERNAL_2_4);
    analogReadResolution(12);
    analogRead(PIN_VBAT);                 // Холостое чтение после смены опоры/входа
    delay(2);

    uint16_t s[16];
    for (int i = 0; i < 16; i++) {
        s[i] = analogRead(PIN_VBAT);
        delay(2);
    }

    // Возвращаем P0.14 в высокий импеданс, чтобы делитель не разряжал батарею в простое
    nrf_gpio_cfg_input(BATTERY_ENABLE, NRF_GPIO_PIN_NOPULL);

    // Сортировка вставками и усечённое среднее (отбрасываем 4 мин. и 4 макс. выброса)
    for (int i = 1; i < 16; i++) {
        uint16_t x = s[i];
        int j = i - 1;
        while (j >= 0 && s[j] > x) {
            s[j + 1] = s[j];
            j--;
        }
        s[j + 1] = x;
    }
    uint32_t sum = 0;
    for (int i = 4; i < 12; i++) sum += s[i];
    float raw = sum / 8.0f;

    return (raw / 4096.0f) * 2.4f * VBAT_DIVIDER;
}

// Периодическое обновление кэша заряда с защитой от просадки под нагрузкой мотора
void updateBattery() {
    static unsigned long last = 0;
    unsigned long now = millis();

    if (batInit) {
        if (now - last < BAT_UPDATE_MS) return;
        if (currentState == ACTION) return;                       // Не измерять во время работы мотора
        if (now - lastMotorOff < BAT_REST_AFTER_MOTOR_MS) return; // Ожидание восстановления напряжения
    }
    last = now;

    float v = readBatteryVoltage();
    vbatFiltered = batInit ? (vbatFiltered * 0.8f + v * 0.2f) : v;
    uint8_t p = voltageToPercent(vbatFiltered);
    bool chg = isCharging();

    if (!batInit) {
        batPercent = p;
        batInit = true;
    } else if (chg) {
        // При зарядке напряжение завышено зарядником ограничиваем индикацию до 99%
        batPercent = (p > 99) ? 99 : p;
    } else if (wasCharging) {
        // После отключения зарядки сразу принимаем актуальное значение
        batPercent = p;
    } else if (p < batPercent) {
        // При разряде процент только убывает (исключаем отскоки вверх)
        batPercent = p;
    }
    wasCharging = chg;
}

// Возвращает кэшированный процент заряда (для BLE-рекламы)
uint8_t getBatteryPercent() {
    return batPercent;
}

// ============================================================================
//  7. BLE-РЕКЛАМА (ОТПРАВКА ПИНГОВ ОБНАРУЖЕНИЯ И СТАТУСА)
// ============================================================================
// Формирует и запускает advertising-пакет типа PACKET_DISCOVERY
// timeoutSec = 0 означает бесконечную рекламу (пока не будет остановлена)
void fillAndStartAdvertising(uint16_t timeoutSec) {
    Bluefruit.Advertising.stop();
    Bluefruit.Advertising.clearData();

    uint8_t mfg[2 + sizeof(struct_message)];
    mfg[0] = MFG_ID_LO;
    mfg[1] = MFG_ID_HI;

    struct_message tx;
    memset(&tx, 0, sizeof(tx));
    tx.type = PACKET_DISCOVERY;
    strncpy(tx.guid, myGuid, sizeof(tx.guid) - 1);
    tx.guid[10] = '\0';
    tx.power = 0;
    tx.batteryPercent = getBatteryPercent();
    memcpy(mfg + 2, &tx, sizeof(tx));

    Bluefruit.Advertising.addManufacturerData(mfg, sizeof(mfg));
    Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
    Bluefruit.Advertising.setType(BLE_GAP_ADV_TYPE_NONCONNECTABLE_SCANNABLE_UNDIRECTED);
    Bluefruit.Advertising.restartOnDisconnect(false);
    Bluefruit.Advertising.setInterval(160, 80); // 100 мс / 50 мс (в единицах 0.625 мс)
    Bluefruit.Advertising.start(timeoutSec);
}

// Запуск фоновой рекламы для поиска сервера (если ещё не подавлена)
void startDiscoveryAdvertising() {
    if (advSuppressed) return;
    fillAndStartAdvertising(0);
}

// Короткий ответ с текущим статусом/зарядом на 1 секунду после остановки мотора
void sendSingleStatusResponse() {
    fillAndStartAdvertising(1);
}

// ============================================================================
//  8. УПРАВЛЕНИЕ МОТОРОМ
// ============================================================================
// Устанавливает силу ШИМ на MOTOR_PIN и фиксирует момент остановки
inline void motorSet(uint8_t power) {
    analogWrite(MOTOR_PIN, power);
    // digitalWrite(LED_G_PIN, power > 0 ? LED_ON : LED_OFF); // Раскомментировать для отладки
    if (power == 0) lastMotorOff = millis();
}

// ============================================================================
//  9. ПРИЁМ И РАЗБОР ВХОДЯЩИХ BLE-ПАКЕТОВ
// ============================================================================
void scanCallback(ble_gap_evt_adv_report_t* report) {
    uint8_t buffer[31];
    uint8_t len = Bluefruit.Scanner.parseReportByType(
        report, BLE_GAP_AD_TYPE_MANUFACTURER_SPECIFIC_DATA, buffer, sizeof(buffer));

    // Отсеиваем короткие пакеты и чужие устройства с другим Company ID
    if (len < 2 + sizeof(struct_message) || buffer[0] != MFG_ID_LO || buffer[1] != MFG_ID_HI) {
        Bluefruit.Scanner.resume();
        return;
    }

    struct_message rx;
    char rxGuid[11];
    rxGuid[0] = '\0';
    bool addressedToMe = false;

    // Разбор либо группового пакета PACKET_MULTI, либо адресного struct_message
    if (buffer[2] == PACKET_MULTI) {
        multi_message mm;
        memcpy(&mm, buffer + 2, sizeof(mm));
        memset(&rx, 0, sizeof(rx));
        rx.type = PACKET_MULTI;
        rx.power = mm.power;
        if (myId > 0) {
            uint8_t blk = (myId - 1) / 128;
            uint8_t bit = (myId - 1) % 128;
            if (mm.block == blk && (mm.mask[bit / 8] & (1 << (bit % 8)))) {
                addressedToMe = true;
            }
        }
    } else {
        memcpy(&rx, buffer + 2, sizeof(rx));
        memcpy(rxGuid, rx.guid, 10);
        rxGuid[10] = '\0';
    }

    // Проверка адресации для одиночных пакетов
    if (rx.type == PACKET_ASSIGN_ID) {
        if (strcmp(rxGuid, myGuid) == 0) {
            myId = rx.power;
            addressedToMe = true;
            currentState = CONNECTED;
        }
    } else if (rx.type != PACKET_MULTI) {
        if (strcmp(rxGuid, myGuid) == 0) {
            addressedToMe = true;
        }
    }

    if (!addressedToMe) {
        Bluefruit.Scanner.resume();
        return;
    }

    // Пакет предназначен нам: обновляем таймер связи и гасим фоновую рекламу
    lastPacketTime = millis();
    advSuppressed = true;
    Bluefruit.Advertising.stop();

    if (rx.type == PACKET_PAIR_ACK) {
        if (currentState == SEARCHING) {
            currentState = CONNECTED;
        }
    } else if (rx.type == PACKET_COMMAND || rx.type == PACKET_MULTI) {
        if (rx.power > 0) {
            motorSet(rx.power);
            currentState = ACTION;
        } else {
            motorSet(0);
            currentState = CONNECTED;
            if (rx.type == PACKET_COMMAND) {
                sendSingleStatusResponse();
            }
        }
    }

    Bluefruit.Scanner.resume();
}

// ============================================================================
//  10. ИНДИКАЦИЯ СОСТОЯНИЯ НА СВЕТОДИОДЕ
// ============================================================================
// SEARCHING -> мигающий красный (500 мс). CONNECTED / ACTION -> все диоды выключены
void updateLed() {
    unsigned long now = millis();

    digitalWrite(LED_B_PIN, LED_OFF); // Синий всегда выключен

    if (currentState == SEARCHING) {
        if (now - lastRedBlink >= 500) {
            lastRedBlink = now;
            redBlinkState = !redBlinkState;
        }
        digitalWrite(LED_R_PIN, redBlinkState ? LED_ON : LED_OFF);
    } else {
        digitalWrite(LED_R_PIN, LED_OFF);
    }
}

// ============================================================================
//  11. ИНИЦИАЛИЗАЦИЯ И ОСНОВНОЙ ЦИКЛ
// ============================================================================
void setup() {
    pinMode(LED_R_PIN, OUTPUT);
    pinMode(LED_G_PIN, OUTPUT);
    pinMode(LED_B_PIN, OUTPUT);

    digitalWrite(LED_B_PIN, LED_OFF);
    setLed(false, false);

    // По умолчанию отключаем делитель батареи (высокий импеданс, нулевой ток утечки)
    nrf_gpio_cfg_input(BATTERY_ENABLE, NRF_GPIO_PIN_NOPULL);
    analogReadResolution(12);

    // Короткая стартовая индикация: красный -> зелёный
    setLed(true, false);  delay(80);
    setLed(false, true);  delay(80);
    setLed(false, false);

    analogWriteResolution(PWM_RESOLUTION);
    analogWrite(MOTOR_PIN, 0);

    Bluefruit.begin();
    Bluefruit.setName("ITA_Tracker");
    generateGuid();

    // Первый замер батареи при гарантированно выключенном моторе
    updateBattery();

    // Пассивное непрерывное сканирование входящих широковещательных команд
    Bluefruit.Scanner.setRxCallback(scanCallback);
    Bluefruit.Scanner.useActiveScan(false);
    Bluefruit.Scanner.setInterval(160, 80);
    Bluefruit.Scanner.start(0);

    startDiscoveryAdvertising();
}

void loop() {
    unsigned long now = millis();

    // Периодический контроль заряда АКБ
    updateBattery();

    // Повторный запуск маяков, пока сервер не вышел на связь
    if (currentState == SEARCHING && !advSuppressed) {
        static unsigned long lastBeacon = 0;
        if (now - lastBeacon >= 1000) {
            lastBeacon = now;
            startDiscoveryAdvertising();
        }
    }

    // Таймаут безопасности: останавливаем мотор, если команды перестали приходить
    if (lastPacketTime > 0 && (now - lastPacketTime > COMMAND_TIMEOUT_MS)) {
        if (currentState == ACTION) {
            motorSet(0);
            currentState = CONNECTED;
        }
    }

    updateLed();
    delay(20); // Небольшая пауза в прослушке. Можно увеличить (вплоть до 200мс) сэкономив копейки питания
}
