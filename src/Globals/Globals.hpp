#pragma once
#include "Config/Config.hpp"
#include "BaseStructs.hpp"
#include <atomic>

namespace Globals {
    namespace General {
        extern int fps;
    }
    namespace Face {
        extern RGB lerpCol1;
        extern RGB lerpCol2;
        extern int lerpOffset;

        constexpr float eyeBetweenTime = 1.0f / 14.0f * 1000;
        constexpr float eyeOpenTime = 4.5 * 1000;
        constexpr float eyeCloseTime = 0.25 * 1000;
    }
};