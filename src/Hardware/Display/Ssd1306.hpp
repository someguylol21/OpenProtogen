#pragma once
#include "Adafruit_SSD1306.h"
#include "Hardware/Display/Display.hpp"

struct DisplayDriver_Ssd1306 : DisplayDriver { // NOLINT(readability-identifier-naming)
  private:
    Adafruit_SSD1306 ssd1306{Config::Oled::width, Config::Oled::height, &Wire, -1, 400000UL, 400000UL};

  public:
    DisplayDriver_Ssd1306() {}
    virtual ~DisplayDriver_Ssd1306() = default;
    bool Init() override {
        if (initialized) {
            lastMessage = "Display already initialized!";
            return false;
        }
        if (!Wire.begin(Config::Oled::sda, Config::Oled::scl)) {
            lastMessage = "Wire.begin() failed";
            return false;
        }
        if (!ssd1306.begin(SSD1306_SWITCHCAPVCC, Config::Oled::address)) {
            lastMessage = "Adafruit_SSD1306.begin() failed";
            return false;
        }
        Serial.printf("OLED Clock: %d\n", Wire.getClock());
        gfxObject = static_cast<Adafruit_GFX *>(&ssd1306);
        ssd1306.clearDisplay();
        ssd1306.display();
        initialized = true;
        return true;
    }
    void PreDraw() override {
        if (!initialized)
            return;
        ssd1306.clearDisplay();
    }
    void PostDraw() override {
        if (!initialized)
            return;
        ssd1306.display();
    }

    void SetBrightness(uint8_t val) override {}
    uint8_t GetBrightness() override { return 255; }
    void DrawRawCol(const RGBA8888 &col, Vec2_int16 pos) override {
        if (!initialized)
            return;
        if (col.IsInvisible())
            return;
        if (col.IsBlack())
            ssd1306.drawPixel(pos.x, pos.y, SSD1306_BLACK);
        else
            ssd1306.drawPixel(pos.x, pos.y, SSD1306_WHITE);
    }
    void DrawRawCol(const RGB888 &col, Vec2_int16 pos) override {
        if (!initialized)
            return;
        if (col.IsBlack())
            ssd1306.drawPixel(pos.x, pos.y, SSD1306_BLACK);
        else
            ssd1306.drawPixel(pos.x, pos.y, SSD1306_WHITE);
    }
    void DrawRawCol(uint16_t col, Vec2_int16 pos) override {
        if (!initialized)
            return;
        if (col == 0)
            ssd1306.drawPixel(pos.x, pos.y, SSD1306_BLACK);
        else
            ssd1306.drawPixel(pos.x, pos.y, SSD1306_WHITE);
    }
    void DrawRawCol(bool col, Vec2_int16 pos) override {
        if (!initialized)
            return;
        ssd1306.drawPixel(pos.x, pos.y, col);
    }
};