#pragma once
#include "Adafruit_SSD1306.h"
#include "Hardware/Display/Display.hpp"

struct DisplayDriver_Ssd1306 : DisplayDriver { // NOLINT(readability-identifier-naming)
  private:
    Adafruit_SSD1306 ssd1306{Config::Oled::width, Config::Oled::height, &Wire, -1, 400000UL, 400000UL};

  public:
    DisplayDriver_Ssd1306() {}
    virtual ~DisplayDriver_Ssd1306() = default;
    void DrawPixelImpl(RGB col, FrameDrawMode drawMode, int x, int y) override {}
    void DrawFrame(const Frame &frame, bool useFaceColors = true, const RGB &customColor = {}) override {}
    void PreDraw() override { ssd1306.clearDisplay(); }
    void PostDraw() override { ssd1306.display(); }
    void SetBrightnessImpl(uint8_t val) override {}
    bool Init() override {
        if (!Wire.begin(Config::Oled::sda, Config::Oled::scl)) {
            Serial.println(F("Wire.begin() failed"));
            return false;
        }
        if (!ssd1306.begin(SSD1306_SWITCHCAPVCC, Config::Oled::address)) {
            Serial.println(F("Adafruit_SSD1306.begin() failed"));
            return false;
        }
        Serial.printf("OLED Clock: %d\n", Wire.getClock());
        gfxObject = static_cast<Adafruit_GFX *>(&ssd1306);
        ssd1306.clearDisplay();
        ssd1306.display();
        return true;
    }
};