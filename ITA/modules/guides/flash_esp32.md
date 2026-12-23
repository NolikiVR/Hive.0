### Прошивка в VS Code + PlatformIO

1. Откройте PlatformIO Home → **New Project**.
2. В поле **Board** выберите: **`{{PIO_BOARD}}`**.
3. В поле **Framework** выберите: **`Arduino`** (платформа **`{{PIO_PLATFORM}}`**).
4. Откройте `platformio.ini` и замените содержимое блоком ниже (сохраните флаги USB CDC, если они есть!).
5. Вставьте сгенерированный код в `src/main.cpp`.
6. Нажмите **Build** (галочка ✓) → **Upload** (стрелочка →) на нижней панели VS Code.
