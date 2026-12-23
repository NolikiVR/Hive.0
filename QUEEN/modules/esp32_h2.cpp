// @BLOCK:NOTES
 *  Примечание:     Без Wi-Fi — минимум помех в диапазоне 2.4 ГГц.
// @END

// @BLOCK:PLATFORMIO_INI
[env:esp32-h2-devkitm-1]
platform = espressif32
board = esp32-h2-devkitm-1
framework = arduino
lib_deps =
    h2zero/NimBLE-Arduino@^1.4.2
// @END
