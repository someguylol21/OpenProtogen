#pragma once
#include "Config/Config.hpp"
#if !IS_TYPE(FAN_TYPE, NONE)
struct Fan {
    static Fan& current;
    static bool enabled;

    Fan() {}
    virtual bool Init() = 0;
    virtual int GetSpeed() = 0;
    virtual void SetSpeedImpl(uint8_t speed);
    void SetSpeed(uint8_t speed) {
        if (Config::Fan::flipSpeed)
            speed = (255 - speed);
        SetSpeedImpl(speed);
    }
};
#endif