#pragma once
#include "Adafruit_GFX.h"
#include "BaseStructs.hpp"
#include "Config/Config.hpp"
#include "Face/Face.hpp"
#include "Globals/Globals.hpp"
struct DisplayDriver {
    DisplayDriver() {}
    virtual ~DisplayDriver() = default;

  private:
    template <typename T>
    void DrawColInternal(const T &col, FrameDrawMode drawMode, Vec2_int16 pos);

  protected:
    bool initialized = false;
    std::string lastMessage = "Unknown, the DisplayDriver didn't set this.";

  public:
    Adafruit_GFX *gfxObject = nullptr; // optional, useful if the display driver uses adafruit gfx
#if !IS_TYPE(OLED_TYPE, NONE)
    bool drawToPreview = false;
    Vec2_int16 previewOffset{};
#endif
    bool Initialized() { return initialized; }
    const std::string &LastMessage() { return lastMessage; }
    virtual bool Init() = 0;
    virtual void PreDraw() = 0;
    virtual void PostDraw() = 0;

    // If display is single color then just check col.IsBlack() or col == 0
    virtual void DrawRawCol(const RGBA8888 &col, Vec2_int16 pos) = 0; // RGBA8888
    virtual void DrawRawCol(const RGB888 &col, Vec2_int16 pos) = 0;   // RGB888
    virtual void DrawRawCol(uint16_t col, Vec2_int16 pos) = 0;        // RGB565
    virtual void DrawRawCol(bool col, Vec2_int16 pos) = 0;            // Single Color

    void DrawCol(const RGBA8888 &col, FrameDrawMode drawMode, Vec2_int16 pos) { DrawColInternal(col, drawMode, pos); }
    void DrawCol(const RGB888 &col, FrameDrawMode drawMode, Vec2_int16 pos) { DrawColInternal(col, drawMode, pos); }
    void DrawCol(uint16_t col, FrameDrawMode drawMode, Vec2_int16 pos) { DrawColInternal(col, drawMode, pos); }
    void DrawCol(bool col, FrameDrawMode drawMode, Vec2_int16 pos) { DrawColInternal(col, drawMode, pos); }
    void DrawFrame(const Frame &frame, bool useFaceColor = true);

    virtual uint8_t GetBrightness() = 0;
    virtual void SetBrightness(uint8_t val) = 0; // Use DrawPixel to draw it (needed for preview)
};

namespace Display {
    extern DisplayDriver &current;

#if !IS_TYPE(OLED_TYPE, NONE)
    constexpr int facePrevW = Config::Display::widthFull;
    constexpr int facePrevH = Config::Display::height;
    constexpr int facePrevS = (facePrevW + 7) / 8;
    extern uint8_t facePreview[facePrevH][facePrevS];
    extern SemaphoreHandle_t previewMutex;
    extern DisplayDriver &oled;

    void DrawPreviewPixel(const RGBA8888 &col, Vec2_int16 pos);
    void DrawPreviewPixel(const RGB888 &col, Vec2_int16 pos);
    void DrawPreviewPixel(uint16_t col, Vec2_int16 pos);
    void DrawPreviewPixel(bool col, Vec2_int16 pos);
#endif
}