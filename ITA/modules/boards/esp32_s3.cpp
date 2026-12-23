// @BLOCK:INCLUDES
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEAdvertising.h>
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
#include <esp_mac.h>
#endif
// @END

// @BLOCK:PINS
#define MOTOR_PIN               4     // Выход ШИМ (ESP32-S3)
#define LED_PIN                 48       // Статусный светодиод
#define LED_ON                  HIGH
#define LED_OFF                 LOW
// @END

// @BLOCK:LED_AND_BAT
void updateBattery() {}
uint8_t getBatteryPercent() { return 100; }

void updateLed() {
    unsigned long now = millis();
    if (currentState == SEARCHING) {
        if (now - lastRedBlink >= 500) { lastRedBlink = now; redBlinkState = !redBlinkState; }
        digitalWrite(LED_PIN, redBlinkState ? LED_ON : LED_OFF);
    } else if (currentState == ACTION) {
        digitalWrite(LED_PIN, LED_ON);
    } else {
        digitalWrite(LED_PIN, LED_OFF);
    }
}

void boardInit() {
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LED_OFF);
}
// @END

// @BLOCK:BLE_STACK
static BLEScan* pBLEScan = nullptr;
static BLEAdvertising* pBLEAdvertising = nullptr;
static bool advActive = false;
static volatile bool needStopAdv = false;

void generateGuid() {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_BT);
    snprintf(myGuid, sizeof(myGuid), "ITA-%02X%02X%02X", mac[3], mac[4], mac[5]);
    myGuid[10] = '\0';
}

void _startEspAdv() {
    BLEAdvertisementData advData;
    advData.setFlags(0x06);
    uint8_t mfg[2 + sizeof(struct_message)];
    mfg[0] = MFG_ID_LO; mfg[1] = MFG_ID_HI;
    struct_message tx;
    memset(&tx, 0, sizeof(tx));
    tx.type = PACKET_DISCOVERY;
    strncpy(tx.guid, myGuid, sizeof(tx.guid) - 1);
    tx.guid[10] = '\0';
    tx.batteryPercent = getBatteryPercent();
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

void bleStopAdvertising() { if (advActive) needStopAdv = true; }
void bleStartDiscovery() { if (!advSuppressed) _startEspAdv(); }
void bleSendStatusResponse() { _startEspAdv(); }
void bleTick() {
    if (needStopAdv) {
        needStopAdv = false;
        if (advActive) { pBLEAdvertising->stop(); advActive = false; }
    }
}

class ItaScanCb : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice dev) override {
        if (!dev.haveManufacturerData()) return;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
        String mfg = dev.getManufacturerData();
        processBlePayload((const uint8_t*)mfg.c_str(), mfg.length());
#else
        std::string mfg = dev.getManufacturerData();
        processBlePayload((const uint8_t*)mfg.data(), mfg.length());
#endif
    }
};

void bleInit() {
    BLEDevice::init("ITA_Tracker");
    generateGuid();
    pBLEAdvertising = BLEDevice::getAdvertising();
    pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new ItaScanCb(), true);
    pBLEScan->setActiveScan(false);
    pBLEScan->setInterval(100);
    pBLEScan->setWindow(100);
    pBLEScan->start(0, nullptr, false);
}
// @END

// @BLOCK:PLATFORMIO_INI
[env:esp32-s3-devkitc-1]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
build_flags =
    -D ARDUINO_USB_MODE=1
    -D ARDUINO_USB_CDC_ON_BOOT=1
// @END
