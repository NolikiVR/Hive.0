// @BLOCK:INCLUDES
// Драйвер L298N — доп. библиотеки не нужны
// @END

// @BLOCK:PARAMS
// L298N: 5–35 В, до 2 А (бюджетный, греется). ENA -> PIN_RPWM, IN1 -> PIN_R_EN, IN2 -> PIN_L_EN
// @END

// @BLOCK:DRIVER
void motorDriverInit() {
    pinMode(PIN_R_EN, OUTPUT);
    pinMode(PIN_L_EN, OUTPUT);
    digitalWrite(PIN_R_EN, LOW); digitalWrite(PIN_L_EN, LOW);
}

void motorSet(uint8_t power) {
    if (power == 0) { pwmWriteR(0); digitalWrite(PIN_R_EN, LOW); digitalWrite(PIN_L_EN, LOW); return; }
    if (power <= 127) {
        digitalWrite(PIN_R_EN, HIGH); digitalWrite(PIN_L_EN, LOW);
        pwmWriteR((uint8_t)map(power, 1, 127, 1, 255));
    } else {
        digitalWrite(PIN_R_EN, LOW); digitalWrite(PIN_L_EN, HIGH);
        pwmWriteR((uint8_t)map(power, 128, 255, 1, 255));
    }
}
// @END
