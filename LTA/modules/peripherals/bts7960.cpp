// @BLOCK:INCLUDES
// Драйвер HW-039 / IBT-2 (BTS7960) — доп. библиотеки не нужны
// @END

// @BLOCK:PARAMS
// BTS7960: 5.5–27 В, до 43 А (пик). 4 сигнала: RPWM, LPWM, R_EN, L_EN
// @END

// @BLOCK:DRIVER
void motorDriverInit() {
    pinMode(PIN_R_EN, OUTPUT);
    pinMode(PIN_L_EN, OUTPUT);
    digitalWrite(PIN_R_EN, LOW);
    digitalWrite(PIN_L_EN, LOW);
}

void motorSet(uint8_t power) {
    if (power == 0) {
        pwmWriteR(0); pwmWriteL(0);
        digitalWrite(PIN_R_EN, LOW); digitalWrite(PIN_L_EN, LOW);
        return;
    }
    digitalWrite(PIN_R_EN, HIGH); digitalWrite(PIN_L_EN, HIGH);
    if (power <= 127) {
        pwmWriteR((uint8_t)map(power, 1, 127, 1, 255)); pwmWriteL(0);
    } else {
        pwmWriteR(0); pwmWriteL((uint8_t)map(power, 128, 255, 1, 255));
    }
}
// @END
