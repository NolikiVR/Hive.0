### Прошивка в VS Code + PlatformIO (нативный USB)

1. Откройте PlatformIO Home → **New Project**.
2. В поле **Board** выберите: **`{{PIO_BOARD}}`**.
3. В поле **Framework** выберите: **`Arduino`** (платформа **`{{PIO_PLATFORM}}`**).
4. Замените `platformio.ini` блоком ниже — в нём уже включены флаги **`ARDUINO_USB_MODE=1`**, **`ARDUINO_USB_CDC_ON_BOOT=1`** и **`h2zero/NimBLE-Arduino@^1.4.2`**.
5. Вставьте код в `src/main.cpp` и нажмите **Build** (✓) → **Upload** (→).
6. После запуска `УЛЕЙ.0` в логе появится строка вида `Донгл подсоединен: COM3`.
