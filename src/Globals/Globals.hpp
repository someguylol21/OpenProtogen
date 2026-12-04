#pragma once
#include "Config/Config.hpp"
#include "BaseStructs.hpp"
#include <atomic>

namespace Globals {
#if BOOPSENSOR_TYPE != 0
    namespace BoopSensor {
        extern std::atomic<bool> enabled;
        extern std::atomic<bool> booped;
    }
#endif
#ifdef USE_FAN
    namespace Fan {
        extern std::atomic<uint8_t> speed;
    }
#endif
    namespace General {
        extern int fps;
    }
    namespace Face {
        extern RGB lerpCol1;
        extern RGB lerpCol2;
        extern int lerpOffset;

        constexpr float eyeBetweenTime = 1.0f / 14.0f * 1000;
        constexpr float eyeOpenTime = 3 * 1000;
        constexpr float eyeCloseTime = 0.25 * 1000;
    }
};