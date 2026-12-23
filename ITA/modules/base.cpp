/*
 * ============================================================================
 *  ITA («Пчёлка») — прошивка беспроводного BLE-вибротрекера v0.1b
 *  Собрано генератором УЛЕЙ.0 (Hive.0)
 * ============================================================================
 *  Целевая плата:  {{BOARD_TITLE}}
 *  Периферия:      {{PERIPH_TITLE}}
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

#define PWM_RESOLUTION          8       // Разрядность ШИМ: 0..255
#define COMMAND_TIMEOUT_MS      500     // Таймаут безопасности: выключить мотор, если пакеты пропали

#define MFG_ID_LO               0xFF
#define MFG_ID_HI               0xFF

// ============================================================================
//  2. ОПИСАНИЕ BLE-ПРОТОКОЛА (строго 20 байт полезной нагрузки)
// ============================================================================
enum PacketType {
    PACKET_DISCOVERY = 0,
    PACKET_PAIR_ACK  = 1,
    PACKET_COMMAND   = 2,
    PACKET_ASSIGN_ID = 3,
    PACKET_MULTI     = 4
};

typedef struct struct_message {
    uint8_t  type;
    char     guid[11];          // "ITA-XXXXXX\0"
    uint8_t  power;
    uint8_t  batteryPercent;
    uint32_t id_mask;
} struct_message;
static_assert(sizeof(struct_message) == 20, "struct_message must be 20 bytes");

typedef struct multi_message {
    uint8_t type;
    uint8_t power;
    uint8_t block;
    uint8_t reserved;
    uint8_t mask[16];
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
unsigned long lastRedBlink = 0;
bool redBlinkState = false;

volatile bool advSuppressed = false;
volatile unsigned long lastMotorOff = 0;

// ============================================================================
//  4. ПЛАТФОРМЕННЫЕ ФУНКЦИИ (LED, БАТАРЕЯ, МОТОР, BLE)
// ============================================================================
{{BOARD_LED_AND_BAT}}

{{PERIPH_DRIVER}}

{{BOARD_BLE_STACK}}

// ============================================================================
//  5. ОБЩИЙ РАЗБОР ВХОДЯЩЕГО BLE-ПАКЕТА
// ============================================================================
void processBlePayload(const uint8_t* mfgData, size_t mfgLen) {
    if (mfgLen < 2 + sizeof(struct_message)) return;
    if (mfgData[0] != MFG_ID_LO || mfgData[1] != MFG_ID_HI) return;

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
            if (mm.block == blk && (mm.mask[bit / 8] & (1 << (bit % 8)))) {
                addressedToMe = true;
            }
        }
    } else {
        memcpy(&rx, mfgData + 2, sizeof(rx));
        memcpy(rxGuid, rx.guid, 10);
        rxGuid[10] = '\0';
    }

    if (rx.type == PACKET_ASSIGN_ID) {
        if (strcmp(rxGuid, myGuid) == 0 && rx.power > 0) {
            myId = rx.power;
            addressedToMe = true;
            currentState = CONNECTED;
        }
    } else if (rx.type != PACKET_MULTI) {
        if (strcmp(rxGuid, myGuid) == 0) addressedToMe = true;
    }

    if (!addressedToMe) return;

    lastPacketTime = millis();
    advSuppressed = true;
    bleStopAdvertising();

    if (rx.type == PACKET_PAIR_ACK) {
        if (currentState == SEARCHING) currentState = CONNECTED;
    } else if (rx.type == PACKET_COMMAND || rx.type == PACKET_MULTI) {
        if (rx.power > 0) {
            motorSet(rx.power);
            currentState = ACTION;
        } else {
            motorSet(0);
            currentState = CONNECTED;
            if (rx.type == PACKET_COMMAND) bleSendStatusResponse();
        }
    }
}

void setup() {
    boardInit();
    motorInit();
    motorSet(0);
    bleInit();
    updateBattery();
    bleStartDiscovery();
}

void loop() {
    unsigned long now = millis();
    updateBattery();

    if (currentState == SEARCHING && !advSuppressed) {
        static unsigned long lastBeacon = 0;
        if (now - lastBeacon >= 1000) {
            lastBeacon = now;
            bleStartDiscovery();
        }
    }

    if (lastPacketTime > 0 && (now - lastPacketTime > COMMAND_TIMEOUT_MS)) {
        if (currentState == ACTION) {
            motorSet(0);
            currentState = CONNECTED;
        }
    }

    bleTick();
    updateLed();
    delay(20);
}
