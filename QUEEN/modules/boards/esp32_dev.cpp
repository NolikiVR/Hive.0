// @BLOCK:NOTES
 *  Примечание:     Аппаратный USB-UART, стабильный COM-порт, отличная антенна.
// @END

// @BLOCK:PLATFORMIO_INI
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
lib_deps =
    h2zero/NimBLE-Arduino@^1.4.2
// @END
