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
// Распиновка для ESP32 WROOM / DevKit
#define PIN_RPWM    25      // Прямой ШИМ (RPWM / IN1)
#define PIN_LPWM    26      // Обратный ШИМ (LPWM / IN2)
#define PIN_R_EN    27       // Разрешение правого плеча
#define PIN_L_EN    14       // Разрешение левого плеча
#define LED_PIN     2       // Встроенный светодиод
#define LED_ON      HIGH
#define LED_OFF     LOW
// @END

// @BLOCK:PLATFORMIO_INI
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
// @END
