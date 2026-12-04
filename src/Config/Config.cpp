#include "Config.hpp"
#ifdef CONFIG_ESP32DEVKITC_1
#if DISPLAY_TYPE == DISPLAY_TYPE_HUB75
HUB75_I2S_CFG::i2s_pins Config::Hub75::dispPins = {Config::Hub75::r1,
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
#endif
#endif