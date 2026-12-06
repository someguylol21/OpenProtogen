#pragma once
#include "Config/Config.hpp"
#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
struct BoopSensor {
    static BoopSensor& current;
    static bool enabled;

    BoopSensor() {}
    virtual bool Init() = 0;
    virtual bool IsBooped() = 0;
};
#endif