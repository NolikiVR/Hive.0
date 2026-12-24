// @BLOCK:NOTES
 *  Примечание:     Современный RISC-V с хорошим радиомодулем.
// @END

// @BLOCK:PLATFORMIO_INI
[env:esp32-c6-devkitc-1]
platform = espressif32
board = esp32-c6-devkitc-1
framework = arduino
lib_deps =
    h2zero/NimBLE-Arduino@^1.4.2
// @END
