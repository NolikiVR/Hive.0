// @BLOCK:INCLUDES
#include <bluefruit.h>
// @END

// @BLOCK:PINS
#define MOTOR_PIN               1       // D1 -> затвор MOSFET / вход вибромодуля
#define LED_R_PIN               LED_RED
#define LED_G_PIN               LED_GREEN
#define LED_B_PIN               LED_BLUE
#define BATTERY_ENABLE          14      // P0.14: LOW включает делитель АКБ
#define CHG_PIN                 17      // P0.17: LOW = идёт зарядка
#define LED_ON                  LOW
#define LED_OFF                 HIGH
#define VBAT_DIVIDER            (1510.0f / 510.0f)
#define BAT_UPDATE_MS           5000
#define BAT_REST_AFTER_MOTOR_MS 1500
// @END

// @BLOCK:LED_AND_BAT
inline void setLed(bool r, bool g) {
    digitalWrite(LED_R_PIN, r ? LED_ON : LED_OFF);
    digitalWrite(LED_G_PIN, g ? LED_ON : LED_OFF);
}

bool isCharging() {
    nrf_gpio_cfg_input(CHG_PIN, NRF_GPIO_PIN_PULLUP);
    return (nrf_gpio_pin_read(CHG_PIN) == 0);
}

static const float   VT[] = { 3.30f, 3.55f, 3.68f, 3.74f, 3.79f, 3.84f, 3.89f, 3.95f, 4.02f, 4.09f, 4.15f };
static const uint8_t PT[] = { 0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100 };
#define CURVE_N (sizeof(VT) / sizeof(VT[0]))

static uint8_t batPercent = 100;
static float   vbatFiltered = 0.0f;
static bool    batInit = false;
static bool    wasCharging = false;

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

float readBatteryVoltage() {
    nrf_gpio_cfg_output(BATTERY_ENABLE);
    nrf_gpio_pin_clear(BATTERY_ENABLE);
    delay(20);
    analogReference(AR_INTERNAL_2_4);
    analogReadResolution(12);
    analogRead(PIN_VBAT);
    delay(2);
    uint16_t s[16];
    for (int i = 0; i < 16; i++) { s[i] = analogRead(PIN_VBAT); delay(2); }
    nrf_gpio_cfg_input(BATTERY_ENABLE, NRF_GPIO_PIN_NOPULL);
    for (int i = 1; i < 16; i++) {
        uint16_t x = s[i]; int j = i - 1;
        while (j >= 0 && s[j] > x) { s[j + 1] = s[j]; j--; }
        s[j + 1] = x;
    }
    uint32_t sum = 0;
    for (int i = 4; i < 12; i++) sum += s[i];
    return ((sum / 8.0f) / 4096.0f) * 2.4f * VBAT_DIVIDER;
}

void updateBattery() {
    static unsigned long last = 0;
    unsigned long now = millis();
    if (batInit) {
        if (now - last < BAT_UPDATE_MS) return;
        if (currentState == ACTION) return;
        if (now - lastMotorOff < BAT_REST_AFTER_MOTOR_MS) return;
    }
    last = now;
    float v = readBatteryVoltage();
    vbatFiltered = batInit ? (vbatFiltered * 0.8f + v * 0.2f) : v;
    uint8_t p = voltageToPercent(vbatFiltered);
    bool chg = isCharging();
    if (!batInit) { batPercent = p; batInit = true; }
    else if (chg) { batPercent = (p > 99) ? 99 : p; }
    else if (wasCharging) { batPercent = p; }
    else if (p < batPercent) { batPercent = p; }
    wasCharging = chg;
}

uint8_t getBatteryPercent() { return batPercent; }

void updateLed() {
    unsigned long now = millis();
    digitalWrite(LED_B_PIN, LED_OFF);
    if (currentState == SEARCHING) {
        if (now - lastRedBlink >= 500) { lastRedBlink = now; redBlinkState = !redBlinkState; }
        digitalWrite(LED_R_PIN, redBlinkState ? LED_ON : LED_OFF);
    } else {
        digitalWrite(LED_R_PIN, LED_OFF);
    }
}

void boardInit() {
    pinMode(LED_R_PIN, OUTPUT);
    pinMode(LED_G_PIN, OUTPUT);
    pinMode(LED_B_PIN, OUTPUT);
    digitalWrite(LED_B_PIN, LED_OFF);
    setLed(false, false);
    nrf_gpio_cfg_input(BATTERY_ENABLE, NRF_GPIO_PIN_NOPULL);
    analogReadResolution(12);
    setLed(true, false); delay(80);
    setLed(false, true); delay(80);
    setLed(false, false);
}
// @END

// @BLOCK:BLE_STACK
void generateGuid() {
    uint8_t mac[6];
    Bluefruit.getAddr(mac);
    snprintf(myGuid, sizeof(myGuid), "ITA-%02X%02X%02X", mac[3], mac[4], mac[5]);
    myGuid[10] = '\0';
}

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
    tx.batteryPercent = getBatteryPercent();
    memcpy(mfg + 2, &tx, sizeof(tx));
    Bluefruit.Advertising.addManufacturerData(mfg, sizeof(mfg));
    Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
    Bluefruit.Advertising.setType(BLE_GAP_ADV_TYPE_NONCONNECTABLE_SCANNABLE_UNDIRECTED);
    Bluefruit.Advertising.restartOnDisconnect(false);
    Bluefruit.Advertising.setInterval(160, 80);
    Bluefruit.Advertising.start(timeoutSec);
}

void bleStopAdvertising() { Bluefruit.Advertising.stop(); }
void bleStartDiscovery() { if (!advSuppressed) fillAndStartAdvertising(0); }
void bleSendStatusResponse() { fillAndStartAdvertising(1); }
void bleTick() {}

void scanCallback(ble_gap_evt_adv_report_t* report) {
    uint8_t buffer[31];
    uint8_t len = Bluefruit.Scanner.parseReportByType(
        report, BLE_GAP_AD_TYPE_MANUFACTURER_SPECIFIC_DATA, buffer, sizeof(buffer));
    if (len > 0) processBlePayload(buffer, len);
    Bluefruit.Scanner.resume();
}

void bleInit() {
    Bluefruit.begin();
    Bluefruit.setName("ITA_Tracker");
    generateGuid();
    Bluefruit.Scanner.setRxCallback(scanCallback);
    Bluefruit.Scanner.useActiveScan(false);
    Bluefruit.Scanner.setInterval(160, 80);
    Bluefruit.Scanner.start(0);
}
// @END

// @BLOCK:PLATFORMIO_INI
[env:seeed_xiao_nrf52840]
platform = nordicnrf52
board = seeed_xiao_nrf52840
framework = arduino
// @END
