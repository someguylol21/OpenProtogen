#include "BoopSensor.hpp"
#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
struct BoopSensor_TTP223 : BoopSensor { // NOLINT(readability-identifier-naming)
  private:
    bool initialized = false;

  public:
    BoopSensor_TTP223() {}

    bool Init() override {
        pinMode(Config::TTP223::pin, INPUT);
        initialized = true;
        return true;
    }
    bool IsBooped() override {
        if (!initialized || !BoopSensor::enabled)
            return false;
        return digitalRead(Config::TTP223::pin) == HIGH;
    }
};
#endif