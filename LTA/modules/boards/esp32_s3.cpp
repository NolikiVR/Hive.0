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
// Распиновка для ESP32-S3
#define PIN_RPWM    4      // Прямой ШИМ (RPWM / IN1)
#define PIN_LPWM    5      // Обратный ШИМ (LPWM / IN2)
#define PIN_R_EN    6       // Разрешение правого плеча
#define PIN_L_EN    7       // Разрешение левого плеча
#define LED_PIN     48       // Встроенный светодиод
#define LED_ON      HIGH
#define LED_OFF     LOW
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
