#pragma once
#include "Assets/Font.h"
#include "Display.hpp"
#include "ESP32-HUB75-MatrixPanel-I2S-DMA.h"
#include "Globals/Globals.hpp"
#include "Hardware/BoopSensor/BoopSensor.hpp"

struct DisplayDriver_Hub75 : DisplayDriver { // NOLINT(readability-identifier-naming)
  private:
    MatrixPanel_I2S_DMA *hub75 = nullptr;

  public:
    DisplayDriver_Hub75() {}
    virtual ~DisplayDriver_Hub75() = default;
    bool Init() override {
        if (hub75)
            return true;
        HUB75_I2S_CFG mxconfig;
        mxconfig.gpio = Config::Hub75::dispPins;
        mxconfig.mx_width = Config::Display::width;
        mxconfig.mx_height = Config::Display::height;
        mxconfig.chain_length = 2;
        mxconfig.clkphase = false;
        mxconfig.double_buff = true;

        hub75 = new MatrixPanel_I2S_DMA(mxconfig);
        if (!hub75->begin()) {
            Serial.println("ERROR: hub75->begin() failed (Driver.hpp)");
            delete hub75;
            hub75 = nullptr;
            return false;
        }
        gfxObject = static_cast<Adafruit_GFX *>(hub75);
        hub75->clearScreen();
        hub75->setBrightness8(brightness);
        hub75->setTextColor(hub75->color565(0, 0, 255));
        hub75->setFont(&TomThumb);
        return true;
    }
    void DrawPixelImpl(RGB col, FrameDrawMode drawMode, int x, int y) override {
        if (!hub75)
            return;
        switch (drawMode) {
        case FrameDrawMode::FLIP: {
            if (x >= Config::Display::width)
                break;
            if (y >= Config::Display::height)
                break;
            hub75->drawPixelRGB888(x, y, col.r, col.g, col.b);
            hub75->drawPixelRGB888((Config::Display::width * 2 - 1) - x, y, col.r, col.g, col.b);
            break;
        }
        case FrameDrawMode::DUPLICATE:
            if (x >= Config::Display::width)
                break;
            if (y >= Config::Display::height)
                break;
            hub75->drawPixelRGB888(x, y, col.r, col.g, col.b);
            hub75->drawPixelRGB888(x + Config::Display::width, y, col.r, col.g, col.b);
            break;
        case FrameDrawMode::EXTEND_X:
            if (x >= (Config::Display::width * 2))
                break;
            if (y >= Config::Display::height)
                break;

            hub75->drawPixelRGB888(x, y, col.r, col.g, col.b);
            break;
        case FrameDrawMode::EXTEND_Y:
            if (x >= Config::Display::width)
                break;
            if (y >= Config::Display::height * 2)
                break;

            if (y >= Config::Display::height)
                hub75->drawPixelRGB888(x + Config::Display::width, y - Config::Display::height, col.r, col.g, col.b);
            else
                hub75->drawPixelRGB888((Config::Display::width - 1) - x, (Config::Display::height - 1) - y, col.r, col.g, col.b);
            break;
        }
    }
    void DrawFrame(const Frame &frame, bool useFaceColors = true, const RGB &customColor = {}) override {
        if (!hub75)
            return;
        if (frame.type == FrameDataType::INT32_COLORED) {
            int progmemIndex = 0;

            for (int y = 0; y < frame.size.y; y++) {
                for (int x = 0; x < frame.size.x; x++) {
                    uint32_t pixel = ((const uint32_t *)frame.bitmap)[progmemIndex++];
                    uint8_t r = (pixel >> 16) & 0xFF;
                    uint8_t g = (pixel >> 8) & 0xFF;
                    uint8_t b = pixel & 0xFF;
                    RGB col{r, g, b};

                    if (!(col.r == 0 && col.g == 0 && col.b == 0))
                        DrawPixel(col, frame.mode, x + frame.pos.x, y + frame.pos.y);
                }
            }
        } else if (frame.type == FrameDataType::INT8_BLACKWHITE || frame.type == FrameDataType::INT8_BLACKWHITE_FLIPLSB) {
            bool flipLSB = (frame.type == FrameDataType::INT8_BLACKWHITE_FLIPLSB);
            int realWidth = (frame.size.x + 7) / 8;
            int progmemIndex = 0;
            for (int y = 0; y < frame.size.y; y++) {
                for (int xB = 0; xB < realWidth; xB++) {
                    uint8_t pixel = ((const uint8_t *)frame.bitmap)[progmemIndex++];
                    for (int i = 0; i < 8; i++) {
                        int x = xB * 8 + i;
                        if (x >= frame.size.x)
                            break;
                        bool pixelBit = (pixel >> (flipLSB ? 7 - i : i)) & 1;

                        if (pixelBit) {
                            RGB col{};
                            if (useFaceColors) {
#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
                                col = BoopSensor::current.IsBooped() ? RGB::HueToRgb(x * 8 + Globals::Face::lerpOffset)
                                                                         : RGB::Lerp(Globals::Face::lerpCol1, Globals::Face::lerpCol2, (x * 20 + Globals::Face::lerpOffset));
#else
                                col = RGB::lerp(Globals::Face::lerpCol1, Globals::Face::lerpCol2, (x * 20 + Globals::Face::lerpOffset));
#endif
                            } else {
                                col = customColor;
                            }

                            if (!col.IsBlack()) {
                                DrawPixel(col, frame.mode, x + frame.pos.x, y + frame.pos.y);
                            }
                        }
                    }
                }
            }
        }
    }
    void PreDraw() override {
        if (!hub75)
            return;
        hub75->clearScreen();
    }
    void PostDraw() override {
        if (!hub75)
            return;
        hub75->flipDMABuffer();
    }
    void SetBrightnessImpl(uint8_t val) override {
        if (!hub75)
            return;
        hub75->setBrightness8(val);
    }
};