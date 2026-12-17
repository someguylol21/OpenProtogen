#include "Config.hpp"
#include "ESP32-HUB75-MatrixPanel-I2S-DMA.h"

#if IS_TYPE(DISPLAY_TYPE, HUB75)
HUB75_I2S_CFG::i2s_pins dispPins = {Config::Hub75::r1,
                                    Config::Hub75::g1,
                                    Config::Hub75::b1,
                                    Config::Hub75::r2,
                                    Config::Hub75::g2,
                                    Config::Hub75::b2,
                                    Config::Hub75::a,
                                    Config::Hub75::b,
                                    Config::Hub75::c,
                                    Config::Hub75::d,
                                    Config::Hub75::e,
                                    Config::Hub75::lat,
                                    Config::Hub75::oe,
                                    Config::Hub75::clk};
HUB75_I2S_CFG Config::Hub75::mxconfig{
    Config::Display::widthPerDisp, // width
    Config::Display::height,       // height
    Config::Display::chainLength,  // chain length
    dispPins,                      // i2s_pins pinmap
    HUB75_I2S_CFG::SHIFTREG,       // shift_driver
    HUB75_I2S_CFG::TYPE138,        // line_driver
    true,                          // double buffer
    HUB75_I2S_CFG::HZ_8M,          // clock speed
    DEFAULT_LAT_BLANKING,          // latch blanking
    Config::Hub75::clkphase        // clock phase
};

#else
#error "Invalid DISPLAY_TYPE!"
#endif