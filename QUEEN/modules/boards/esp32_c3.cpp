// @BLOCK:NOTES
 *  Примечание:     Компактная плата, включён USB CDC On Boot.
// @END

// @BLOCK:PLATFORMIO_INI
[env:lolin_c3_mini]
platform = espressif32
board = lolin_c3_mini
framework = arduino
lib_deps =
    h2zero/NimBLE-Arduino@^1.4.2
build_flags =
    -D ARDUINO_USB_MODE=1
    -D ARDUINO_USB_CDC_ON_BOOT=1
// @END
