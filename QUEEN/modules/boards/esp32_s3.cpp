// @BLOCK:NOTES
 *  Примечание:     Нативный USB, используйте если уже есть в наличии.
// @END

// @BLOCK:PLATFORMIO_INI
[env:esp32-s3-devkitc-1]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
lib_deps =
    h2zero/NimBLE-Arduino@^1.4.2
build_flags =
    -D ARDUINO_USB_MODE=1
    -D ARDUINO_USB_CDC_ON_BOOT=1
// @END
