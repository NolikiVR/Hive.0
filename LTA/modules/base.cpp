/*
 * ============================================================================
 *  LTA («Трутень») — прошивка контроллера линейного привода v0.1b
 *  Собрано генератором УЛЕЙ.0 (Hive.0)
 * ============================================================================
 *  Целевая плата:  {{BOARD_TITLE}}
 *  Драйвер / ШИМ:  {{PERIPH_TITLE}}
 *  Протокол:       BLE Advertising / Manufacturer Specific Data (0xFF 0xFF),
 *                  без стандартного сопряжения Bluetooth (pairing-free).
 * ============================================================================
 */

#include <Arduino.h>
{{BOARD_INCLUDES}}
{{PERIPH_INCLUDES}}

// ============================================================================
//  1. КОНФИГУРАЦИЯ ПИНОВ И ОСНОВНЫЕ ПАРАМЕТРЫ
// ============================================================================
{{BOARD_PINS}}
{{PERIPH_PARAMS}}

#define PWM_FREQ    5000    // Частота ШИМ, Гц (при писке поднимите до 15000–20000 Гц)
#define PWM_RES     8       // Разрядность ШИМ, бит (0..255)
#define PWM_CH_R    0       // Канал LEDC (ESP32 Arduino 2.x)
#define PWM_CH_L    1

#define COMMAND_TIMEOUT_MS 500

// ============================================================================
//  2. ОПИСАНИЕ BLE-ПРОТОКОЛА (строго 20 байт)
// ============================================================================
#define COMPANY_ID_LSB  0xFF
#define COMPANY_ID_MSB  0xFF

enum PacketType {
    PACKET_DISCOVERY = 0,
    PACKET_PAIR_ACK  = 1,
    PACKET_COMMAND   = 2,
    PACKET_ASSIGN_ID = 3,
    PACKET_MULTI     = 4
};

typedef struct struct_message {
    uint8_t  type;
    char     guid[11];      // "LTA-XXXXXX\0"
    uint8_t  power;         // 0=стоп, 1..127=вперёд, 128..255=назад
    uint8_t  batteryPercent;
    uint32_t id_mask;
} struct_message;
static_assert(sizeof(struct_message) == 20, "struct_message must be 20 bytes");

typedef struct __attribute__((packed)) multi_message {
    uint8_t type;
    uint8_t power;
    uint8_t block;
    uint8_t reserved;
    uint8_t mask[16];
} multi_message;
static_assert(sizeof(multi_message) == 20, "multi_message must be 20 bytes");

enum State { SEARCHING, CONNECTED, ACTION };
volatile State currentState = SEARCHING;

char myGuid[11];
volatile uint8_t myId = 0;
volatile unsigned long lastPacketTime = 0;
volatile bool ledFlashActive = false;
volatile unsigned long ledFlashStart = 0;
volatile bool needStopAdv = false;
volatile bool needStatusBeacon = false; // 1-сек. ответ DISCOVERY на PACKET_COMMAND(0)

bool advActive = false;
unsigned long lastBeacon = 0;
unsigned long statusAdvUntil = 0;
unsigned long lastRedBlink = 0;
bool redBlinkState = false;

const unsigned long LED_FLASH_MS = 150;
const unsigned long BEACON_INTERVAL_MS = 1000;

BLEScan* pBLEScan = nullptr;
BLEAdvertising* pBLEAdvertising = nullptr;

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
//  3. ДРАЙВЕР ДВИГАТЕЛЯ (H-МОСТ)
// ============================================================================
{{PERIPH_DRIVER}}

void generateGuid() {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_BT);
    snprintf(myGuid, sizeof(myGuid), "LTA-%02X%02X%02X", mac[3], mac[4], mac[5]);
    myGuid[10] = '\0';
}

void startDiscoveryAdvertising() {
    BLEAdvertisementData advData;
    advData.setFlags(0x06);
    uint8_t mfg[2 + sizeof(struct_message)];
    mfg[0] = COMPANY_ID_LSB; mfg[1] = COMPANY_ID_MSB;
    struct_message tx;
    memset(&tx, 0, sizeof(tx));
    tx.type = PACKET_DISCOVERY;
    strncpy(tx.guid, myGuid, sizeof(tx.guid) - 1);
    tx.guid[10] = '\0';
    tx.batteryPercent = 100;
    memcpy(mfg + 2, &tx, sizeof(tx));
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    advData.setManufacturerData(String((const char*)mfg, sizeof(mfg)));
#else
    advData.setManufacturerData(std::string((const char*)mfg, sizeof(mfg)));
#endif
    if (advActive) pBLEAdvertising->stop();
    pBLEAdvertising->setAdvertisementData(advData);
    pBLEAdvertising->start();
    advActive = true;
}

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
        if (mfgLen < 2 + sizeof(struct_message)) return;
        if (mfgData[0] != COMPANY_ID_LSB || mfgData[1] != COMPANY_ID_MSB) return;

        struct_message rx;
        char rxGuid[11];
        rxGuid[0] = '\0';
        bool addressedToMe = false;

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
                if (mm.block == blk && (mm.mask[bit / 8] & (1 << (bit % 8)))) addressedToMe = true;
            }
        } else {
            memcpy(&rx, mfgData + 2, sizeof(rx));
            memcpy(rxGuid, rx.guid, 10);
            rxGuid[10] = '\0';
        }

        if (rx.type == PACKET_ASSIGN_ID) {
            if (strcmp(rxGuid, myGuid) == 0 && rx.power > 0) {
                myId = rx.power; addressedToMe = true;
                if (currentState == SEARCHING) { ledFlashActive = true; ledFlashStart = millis(); }
                currentState = CONNECTED;
            }
        } else if (rx.type == PACKET_MULTI) {
        } else if (rx.type == PACKET_COMMAND || rx.type == PACKET_PAIR_ACK) {
            if (strcmp(rxGuid, myGuid) == 0) addressedToMe = true;
        } else { return; }

        if (!addressedToMe) return;
        lastPacketTime = millis();
        if (advActive) needStopAdv = true;

        if (rx.type == PACKET_PAIR_ACK) {
            if (currentState == SEARCHING) { currentState = CONNECTED; ledFlashActive = true; ledFlashStart = millis(); }
        } else if (rx.type == PACKET_COMMAND || rx.type == PACKET_MULTI) {
            if (rx.power > 0) { motorSet(rx.power); currentState = ACTION; }
            else {
                motorSet(0);
                currentState = CONNECTED;
                if (rx.type == PACKET_COMMAND) { needStopAdv = false; needStatusBeacon = true; }
            }
        }
    }
};

void updateLed() {
    unsigned long now = millis();
    if (ledFlashActive && (now - ledFlashStart >= LED_FLASH_MS)) ledFlashActive = false;
    if (ledFlashActive || currentState == ACTION) { digitalWrite(LED_PIN, LED_ON); return; }
    if (currentState == SEARCHING) {
        if (now - lastRedBlink >= 500) { lastRedBlink = now; redBlinkState = !redBlinkState; }
        digitalWrite(LED_PIN, redBlinkState ? LED_ON : LED_OFF);
        return;
    }
    digitalWrite(LED_PIN, LED_OFF);
}

void setup() {
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LED_OFF);
    motorDriverInit();
    pwmInit();
    pwmWriteR(0);
    pwmWriteL(0);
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
    if (needStopAdv) { needStopAdv = false; statusAdvUntil = 0; if (advActive) { pBLEAdvertising->stop(); advActive = false; } }
    if (needStatusBeacon) { needStatusBeacon = false; startDiscoveryAdvertising(); statusAdvUntil = now + BEACON_INTERVAL_MS; }
    if (statusAdvUntil > 0 && (long)(now - statusAdvUntil) >= 0) { statusAdvUntil = 0; if (advActive && currentState != SEARCHING) { pBLEAdvertising->stop(); advActive = false; } }
    if (currentState == SEARCHING && (now - lastBeacon >= BEACON_INTERVAL_MS)) { lastBeacon = now; startDiscoveryAdvertising(); }
    unsigned long lastPkt = lastPacketTime;
    if (lastPkt > 0 && (now - lastPkt > COMMAND_TIMEOUT_MS)) {
        if (currentState == ACTION) { motorSet(0); currentState = CONNECTED; }
    }
    updateLed();
    delay(20);
}
