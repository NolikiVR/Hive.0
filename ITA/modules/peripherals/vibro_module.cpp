// @BLOCK:INCLUDES
// Доп. библиотеки не требуются (готовый 3-контактный вибромодуль)
// @END

// @BLOCK:PARAMS
// Готовый модуль вибромотора (VCC / GND / SIG) со встроенным ключом и защитой
// @END

// @BLOCK:DRIVER
void motorInit() {
    analogWriteResolution(PWM_RESOLUTION);
    pinMode(MOTOR_PIN, OUTPUT);
    analogWrite(MOTOR_PIN, 0);
}

inline void motorSet(uint8_t power) {
    analogWrite(MOTOR_PIN, power);
    if (power == 0) lastMotorOff = millis();
}
// @END
