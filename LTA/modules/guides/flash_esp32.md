### Прошивка в VS Code + PlatformIO

1. Откройте PlatformIO Home → **New Project**.
2. В поле **Board** выберите: **`{{PIO_BOARD}}`**.
3. В поле **Framework** выберите: **`Arduino`** (платформа **`{{PIO_PLATFORM}}`**).
4. Замените содержимое `platformio.ini` блоком ниже.
5. Вставьте сгенерированный код в `src/main.cpp`.
6. Нажмите **Build** (галочка ✓) → **Upload** (стрелочка →).
7. Код автоматически работает и на `Arduino-ESP32 2.x`, и на `3.x`.
