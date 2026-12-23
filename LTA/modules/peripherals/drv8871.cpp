// @BLOCK:INCLUDES
// Драйвер DRV8871 — доп. библиотеки не нужны
// @END

// @BLOCK:PARAMS
// DRV8871: 6.5–45 В, до 3.6 А. Без отдельных EN — IN1=PIN_RPWM, IN2=PIN_LPWM
// @END

// @BLOCK:DRIVER
void motorDriverInit() {}

void motorSet(uint8_t power) {
    if (power == 0) { pwmWriteR(0); pwmWriteL(0); return; }
    if (power <= 127) {
        pwmWriteR((uint8_t)map(power, 1, 127, 1, 255)); pwmWriteL(0);
    } else {
        pwmWriteR(0); pwmWriteL((uint8_t)map(power, 128, 255, 1, 255));
    }
}
// @END
