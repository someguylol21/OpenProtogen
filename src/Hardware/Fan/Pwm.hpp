#include "Config/Config.hpp"
#include "Fan.hpp"
#include "esp32-hal-ledc.h"
#if IS_TYPE(FAN_TYPE, PWM)
struct Fan_PWM : Fan { // NOLINT
    uint8_t speed = Config::Fan::flipSpeed ? 255 - Config::Fan::defaultSpeed : Config::Fan::defaultSpeed;
    bool Init() override {
        ledcSetup(0, Config::PWM::freq, 8);
        ledcAttachPin(Config::PWM::pin, 0);
        ledcWrite(0, speed);
        return true;
    }
    int GetSpeed() override {
        return speed;
    }
    void SetSpeedImpl(uint8_t val) override {
        speed = val;
        ledcWrite(0, val);
    }
};
#endif