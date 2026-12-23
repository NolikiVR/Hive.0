### Прошивка в VS Code + PlatformIO

1. Откройте PlatformIO Home → **New Project**.
2. В поле **Board** выберите: **`{{PIO_BOARD}}`**.
3. В поле **Framework** выберите: **`Arduino`** (платформа **`{{PIO_PLATFORM}}`**).
4. Замените `platformio.ini` блоком ниже — зависимость **`h2zero/NimBLE-Arduino@^1.4.2`** обязательна (прошивка под API `1.x`).
5. Вставьте код в `src/main.cpp` и нажмите **Build** (✓) → **Upload** (→).
6. Подключите плату к ПК и запустите `УЛЕЙ.0` — донгл найдётся сам (`PING_TRANSMITTER` → `PONG_TRANSMITTER_OK`).
