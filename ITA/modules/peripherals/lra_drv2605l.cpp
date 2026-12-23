// @BLOCK:INCLUDES
#include <Wire.h>
#include <Adafruit_DRV2605.h>   // lib_deps: adafruit/Adafruit DRV2605 Library
// @END

// @BLOCK:PARAMS
// LRA-мотор через I2C-драйвер DRV2605L (вместо голого ШИМ)
// @END

// @BLOCK:DRIVER
static Adafruit_DRV2605 drv;
static bool drvOk = false;

void motorInit() {
    Wire.begin();
    if (drv.begin()) {
        drv.useLRA();
        drv.selectLibrary(6);
        drv.setMode(DRV2605_MODE_REALTIME);
        drv.setRealtimeValue(0);
        drvOk = true;
    }
}

inline void motorSet(uint8_t power) {
    if (drvOk) {
        drv.setRealtimeValue((uint8_t)(power >> 1));
    }
    if (power == 0) lastMotorOff = millis();
}
// @END
