#pragma once
#define IS_TYPE(type, value) ((type) == type##_##value)

#define BOOPSENSOR_TYPE_NONE 0
#define BOOPSENSOR_TYPE_TTP223 1

#define MICROPHONE_TYPE_NONE 0
#define MICROPHONE_TYPE_MAX4466 1
#define MICROPHONE_TYPE_SERIAL 2
#define OLED_TYPE_NONE 0
#define OLED_TYPE_SSD1306 1
#define DISPLAY_TYPE_NONE 0
#define DISPLAY_TYPE_HUB75 1
#define FAN_TYPE_NONE 0
#define FAN_TYPE_PWM 1

#ifdef CONFIG_ESP32DEVKITC_1
#include "driver/adc.h"
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#define BOOPSENSOR_TYPE BOOPSENSOR_TYPE_TTP223
#define MICROPHONE_TYPE MICROPHONE_TYPE_MAX4466
#define MICROPHONE_MIN_DEFAULT 2000
#define OLED_TYPE OLED_TYPE_SSD1306
#define DISPLAY_TYPE DISPLAY_TYPE_HUB75
#define FAN_TYPE FAN_TYPE_PWM
#define USE_BLUETOOTH
#define PROTOGEN_NAME "ChangeMyName"
namespace Config {
    namespace Max4466 {
        constexpr int pin = ADC1_CHANNEL_3;
    }
    namespace TTP223 {
        constexpr int8_t pin = 36;
    }
    namespace PWM {
        constexpr int8_t pin = 23;
        constexpr uint32_t freq = 10;
    }
    namespace Fan {
        constexpr bool flipSpeed = false;
        constexpr uint8_t defaultSpeed = 0;
    }
    namespace Oled {
        constexpr int8_t scl = 22;
        constexpr int8_t sda = 14;
        constexpr uint8_t width = 128;
        constexpr uint8_t height = 64;
        constexpr uint8_t address = 0x3C;
        constexpr uint8_t fps = 30;
    }
    namespace Display {
        constexpr uint16_t widthPerDisp = 64;
        constexpr uint16_t height = 32;
        constexpr uint16_t chainLength = 2;
        constexpr uint16_t widthFull = widthPerDisp * chainLength;
        constexpr uint8_t fps = 75;
        constexpr uint8_t defaultBrightness = 85;
    }
    namespace Hub75 {
        constexpr bool clkphase = false;
        constexpr int8_t r1 = 16;
        constexpr int8_t b1 = 4;
        constexpr int8_t r2 = 13;
        constexpr int8_t g2 = 19;
        constexpr int8_t b2 = 27;
        constexpr int8_t a = 26;
        constexpr int8_t c = 25;
        constexpr int8_t e = -1;
        constexpr int8_t oe = 32;
        constexpr int8_t clk = 33;
        constexpr int8_t g1 = 21;
        constexpr int8_t b = 18;
        constexpr int8_t d = 5;
        constexpr int8_t lat = 17;
        extern HUB75_I2S_CFG mxconfig;
    }
}
#else
#error "Zero CONFIGs Defined!"
#endif