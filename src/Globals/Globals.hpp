#pragma once

struct RGB888;

namespace Globals {
    namespace General {
        extern int fps;
    }
    namespace Face {
        extern RGB888 lerpCol1;
        extern RGB888 lerpCol2;
        extern int lerpOffset;

        constexpr float eyeBetweenTime = 1.0f / 14.0f * 1000;
        constexpr float eyeOpenTime = 4.5 * 1000;
        constexpr float eyeCloseTime = 0.25 * 1000;
    }
};