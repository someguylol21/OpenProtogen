#pragma once
#include "Assets/Font.h"
#include "Config/Config.hpp"
#include "Display.hpp"
#include "ESP32-HUB75-MatrixPanel-I2S-DMA.h"

struct DisplayDriver_Hub75 : DisplayDriver { // NOLINT(readability-identifier-naming)
  private:
    MatrixPanel_I2S_DMA *hub75 = nullptr;
    uint8_t brightness = Config::Display::defaultBrightness;

  public:
    DisplayDriver_Hub75() {}
    virtual ~DisplayDriver_Hub75() { delete hub75; };
    bool Init() override {
        if (initialized) {
            lastMessage = "Display already initialized!";
            return false;
        }
        hub75 = new MatrixPanel_I2S_DMA(Config::Hub75::mxconfig);
        if (!hub75->begin()) {
            lastMessage = "ERROR: hub75->begin() failed";
            delete hub75;
            hub75 = nullptr;
            return false;
        }
        gfxObject = static_cast<Adafruit_GFX *>(hub75);
        hub75->clearScreen();
        hub75->setBrightness8(brightness);
        hub75->setTextColor(hub75->color565(0, 0, 255));
        hub75->setFont(&TomThumb);
        initialized = true;
        return true;
    }
    void PreDraw() override {
        if (!initialized)
            return;
        hub75->clearScreen();
    }
    void PostDraw() override {
        if (!initialized)
            return;
        hub75->flipDMABuffer();
    }
    void SetBrightness(uint8_t val) override {
        if (!initialized)
            return;
        brightness = val;
        hub75->setBrightness8(val);
    }
    uint8_t GetBrightness() override {
        return brightness;
    }
    void DrawRawCol(const RGBA8888 &col, Vec2_int16 pos) override {
        // TODO: Implement Alpha blending
        if (!initialized)
            return;
        hub75->drawPixelRGB888(pos.x, pos.y, col.r, col.g, col.b);
    }
    void DrawRawCol(const RGB888 &col, Vec2_int16 pos) override {
        if (!initialized)
            return;
        hub75->drawPixelRGB888(pos.x, pos.y, col.r, col.g, col.b);
    }
    void DrawRawCol(uint16_t col, Vec2_int16 pos) override {
        if (!initialized)
            return;
        hub75->drawPixel(pos.x, pos.y, col);
    }
    void DrawRawCol(bool col, Vec2_int16 pos) override {
        if (!initialized)
            return;
        hub75->drawPixel(pos.x, pos.y, col ? 0xFFFF : 0x0000);
    }
};