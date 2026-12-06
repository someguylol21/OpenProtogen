#include "Fan.hpp"
#include "Pwm.hpp"
#if !IS_TYPE(FAN_TYPE, NONE)
bool Fan::enabled = true;

#if IS_TYPE(FAN_TYPE, PWM)
static Fan_PWM realFan;
#else
#error "Unknown BOOPSENSOR_TYPE"
#endif

Fan& Fan::current = realFan;

#endif