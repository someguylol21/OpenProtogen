#pragma once
#include "Config/Config.hpp"
#if MICROPHONE_TYPE != 0
struct Microphone {
    static Microphone& current;
    static bool enabled;
    static int minMic;

    Microphone() {}
    virtual bool Init() = 0;
    virtual void Update() = 0;
    virtual int GetLoudness() = 0;
};
#endif