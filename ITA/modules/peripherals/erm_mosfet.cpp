// @BLOCK:INCLUDES
// Доп. библиотеки не требуются (ERM через N-MOSFET / NPN-ключ)
// @END

// @BLOCK:PARAMS
// ERM «таблетка» / цилиндрический вибромотор 3В через MOSFET-ключ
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
