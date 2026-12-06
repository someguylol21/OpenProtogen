#pragma once
#include "Adafruit_GFX.h"
#include "Face/Face.hpp"
#include "Config/Config.hpp"
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

struct DisplayDriver;

namespace Display {
    extern DisplayDriver &current;

#if !IS_TYPE(OLED_TYPE, NONE)
    constexpr int facePrevW = Config::Display::width * 2;
    constexpr int facePrevH = Config::Display::height;
    constexpr int facePrevS = (facePrevW + 7) / 8;
    extern uint8_t facePreview[facePrevH][facePrevS];
    extern SemaphoreHandle_t previewMutex;
    extern DisplayDriver& oled;

    inline void DrawPixelPreview(RGB col, FrameDrawMode drawMode, int x, int y) {
        switch (drawMode) {
        case FrameDrawMode::FLIP: {
            if (x >= Config::Display::width)
                break;
            if (y >= Config::Display::height)
                break;

            const int x2 = Config::Display::width * 2 - 1 - x;
            facePreview[y][x >> 3] |= 0x80 >> (x & 7);
            facePreview[y][x2 >> 3] |= 0x80 >> (x2 & 7);
            break;
        }
        case FrameDrawMode::DUPLICATE: {
            if (x >= Config::Display::width)
                break;
            if (y >= Config::Display::height)
                break;

            const int x2 = x + Config::Display::width;
            facePreview[y][x >> 3] |= 0x80 >> (x & 7);
            facePreview[y][x2 >> 3] |= 0x80 >> (x2 & 7);
            break;
        }
        case FrameDrawMode::EXTEND_X: {
            if (x >= (Config::Display::width * 2))
                break;
            if (y >= Config::Display::height)
                break;

            facePreview[y][(x) >> 3] |= 0x80 >> (x & 7);
            break;
        }
        case FrameDrawMode::EXTEND_Y: {
            if (x >= Config::Display::width)
                break;
            if (y >= Config::Display::height * 2)
                break;

            if (y >= Config::Display::height) {
                x += Config::Display::width;
                y -= Config::Display::height;
                facePreview[y][x >> 3] |= 0x80 >> (x & 7);
            } else {
                x = (Config::Display::width - 1) - x;
                y = (Config::Display::height - 1) - y;
                facePreview[y][x >> 3] |= 0x80 >> (x & 7);
            }
            break;
        }
        }
    }
#endif
}

struct DisplayDriver {
    DisplayDriver() {}
    virtual ~DisplayDriver() = default;

  protected:
    uint8_t brightness = Config::Display::defaultBrightness;
    virtual void DrawPixelImpl(RGB col, FrameDrawMode drawMode, int x, int y) = 0;
    virtual void SetBrightnessImpl(uint8_t val) = 0;

  public:
    Adafruit_GFX *gfxObject = nullptr;
    virtual bool Init() = 0;
    virtual void PreDraw() = 0;
    virtual void PostDraw() = 0;
    uint8_t GetBrightness() {
        return brightness;
    };
    void SetBrightness(uint8_t val) {
        SetBrightnessImpl(val);
        brightness = val;
    }
    void DrawPixel(RGB col, FrameDrawMode drawMode, int x, int y) {
        DrawPixelImpl(col, drawMode, x, y);
#if !IS_TYPE(OLED_TYPE, NONE)
        Display::DrawPixelPreview(col, drawMode, x, y);
#endif
    }
    virtual void DrawFrame(const Frame &frame, bool useFaceColors = true, const RGB &customColor = {}) = 0; // For single-color displays just ignore useFaceColors and customColor,
                                                                                                            // no need to implement int32_colored too in that case
                                                                                                            // Use DrawPixel to draw it (needed for preview)
};