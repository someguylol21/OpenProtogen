#include "Microphone.hpp"
#include "Max4466.hpp"
#if !IS_TYPE(MICROPHONE_TYPE, NONE)
bool Microphone::enabled = true;
int Microphone::minMic{MICROPHONE_MIN_DEFAULT};

#if IS_TYPE(MICROPHONE_TYPE, MAX4466)
static Microphone_Max4466 realMic;
#else
#error "Unknown Microphone Type"
#endif

Microphone& Microphone::current = realMic;

#endif