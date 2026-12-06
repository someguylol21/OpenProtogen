#include "BoopSensor.hpp"
#include "TTP223.hpp"
#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
bool BoopSensor::enabled = true;

#if IS_TYPE(BOOPSENSOR_TYPE, TTP223)
static BoopSensor_TTP223 realBoop;
#else
#error "Unknown BOOPSENSOR_TYPE"
#endif

BoopSensor& BoopSensor::current = realBoop;

#endif