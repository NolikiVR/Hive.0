// @BLOCK:INCLUDES
// Драйвер TB6612FNG — доп. библиотеки не нужны
// @END

// @BLOCK:PARAMS
// TB6612FNG: до 15 В, 1.2 А (3.2 А пик). STBY -> 3.3V, AIN1 -> PIN_R_EN, AIN2 -> PIN_L_EN, PWMA -> PIN_RPWM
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
