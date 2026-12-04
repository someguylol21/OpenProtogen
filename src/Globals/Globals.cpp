#include "Globals.hpp"


namespace Globals {
#if BOOPSENSOR_TYPE != 0
    namespace BoopSensor {
        std::atomic<bool> enabled{true};
        std::atomic<bool> booped{false};
    }
#endif
#ifdef USE_FAN
    namespace Fan {
        std::atomic<uint8_t> speed{255};
    }
#endif
    namespace Display {
        uint8_t brightness = 85;
    }
    namespace General {
        int fps = 60;
    }
    namespace Face {
        RGB lerpCol1(255, 5, 0);
        RGB lerpCol2(255, 128, 0);
        int lerpOffset = 0;
    }
};