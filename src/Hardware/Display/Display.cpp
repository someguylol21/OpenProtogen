#include "Display.hpp"
#include "BaseStructs.hpp"
#include "Hardware/Display/Hub75.hpp"
#include "Hardware/Display/Ssd1306.hpp"

#if IS_TYPE(DISPLAY_TYPE, HUB75)

static DisplayDriver_Hub75 realDisp;
#else
#error "Invalid DISPLAY_TYPE!"
#endif

#if !IS_TYPE(OLED_TYPE, NONE)

#if IS_TYPE(OLED_TYPE, SSD1306)
static DisplayDriver_Ssd1306 realOled;
#else
#error "Invalid OLED_TYPE!"
#endif

#endif

template <typename T>
void DisplayDriver::DrawColInternal(const T &col, FrameDrawMode drawMode, Vec2_int16 pos) {
    constexpr int halfOfDisp = (Config::Display::widthFull + 1) >> 1;
    switch (drawMode) {
    case FrameDrawMode::REGULAR: {
        if (pos.x >= Config::Display::widthFull)
            break;
        if (pos.y >= Config::Display::height)
            break;

        this->DrawRawCol(col, pos);
#if !IS_TYPE(OLED_TYPE, NONE)
        if (drawToPreview) {
            Display::DrawPreviewPixel(col, pos + previewOffset);
        }
#endif
        break;
    }
    case FrameDrawMode::FLIP: {
        if (pos.x >= halfOfDisp)
            break;
        if (pos.y >= Config::Display::height)
            break;

        this->DrawRawCol(col, pos);
#if !IS_TYPE(OLED_TYPE, NONE)
        if (drawToPreview) {
            Display::DrawPreviewPixel(col, pos + previewOffset);
        }
#endif

        pos.x = Config::Display::widthFull - 1 - pos.x;
        this->DrawRawCol(col, pos);
#if !IS_TYPE(OLED_TYPE, NONE)
        if (drawToPreview) {
            Display::DrawPreviewPixel(col, pos + previewOffset);
        }
#endif
        break;
    }
    case FrameDrawMode::DUPLICATE: {
        if (pos.x >= halfOfDisp)
            break;
        if (pos.y >= Config::Display::height)
            break;

        this->DrawRawCol(col, pos);
#if !IS_TYPE(OLED_TYPE, NONE)
        if (drawToPreview) {
            Display::DrawPreviewPixel(col, pos + previewOffset);
        }
#endif

        pos.x += halfOfDisp;
        this->DrawRawCol(col, pos);
#if !IS_TYPE(OLED_TYPE, NONE)
        if (drawToPreview) {
            Display::DrawPreviewPixel(col, pos + previewOffset);
        }
#endif
        break;
    }
    }
}

void DisplayDriver::DrawFrame(const Frame &frame, bool useFaceColor) {
    if (!initialized)
        return;
    switch (frame.type) {
    case FrameDataType::INT32_COLORED: { // Alpha currenly wont work, need to update bitmaps, once I do this code will be changed too (bitmaps are 0 alpha)
        int progmemIndex = 0;

        for (int y = 0; y < frame.size.y; y++) {
            for (int x = 0; x < frame.size.x; x++) {
                uint32_t pixel = ((const uint32_t *)frame.bitmap)[progmemIndex++];
                if (pixel == 0)
                    continue;
                uint8_t r = (pixel >> 16) & 0xFF;
                uint8_t g = (pixel >> 8) & 0xFF;
                uint8_t b = pixel & 0xFF;
                RGB888 col{r, g, b};
                Vec2_int16 pxPos = Vec2_int16{(int16_t)x, (int16_t)y} + frame.pos;
                DrawCol(col, frame.mode, pxPos);
            }
        }
        break;
    }
    case FrameDataType::INT8_BLACKWHITE:
    case FrameDataType::INT8_BLACKWHITE_FLIPLSB: {
        bool flipLSB = (frame.type == FrameDataType::INT8_BLACKWHITE_FLIPLSB);
        uint16_t realWidth = (frame.size.x + 7) / 8;
        uint16_t progmemIndex = 0;
        for (int16_t y = 0; y < frame.size.y; y++) {
            for (int16_t xB = 0; xB < realWidth; xB++) {
                uint8_t pixel = ((const uint8_t *)frame.bitmap)[progmemIndex++];
                for (int i = 0; i < 8; i++) {
                    int16_t x = xB * 8 + i;
                    if (x >= frame.size.x)
                        break;
                    bool pixelBit = (pixel >> (flipLSB ? 7 - i : i)) & 1;

                    if (pixelBit) {
                        Vec2_int16 pxPos = Vec2_int16{(int16_t)x, (int16_t)y} + frame.pos;
                        if (useFaceColor) {
                            DrawCol(RGB888::FaceColor(pxPos), frame.mode, pxPos);
                        } else {
                            DrawCol(pixelBit, frame.mode, pxPos);
                        }
                    }
                }
            }
        }
        break;
    }
    }
}

namespace Display {
    DisplayDriver &current = realDisp;
#if !IS_TYPE(OLED_TYPE, NONE)
    uint8_t facePreview[facePrevH][facePrevS] = {0};
    SemaphoreHandle_t previewMutex = nullptr;
    DisplayDriver &oled = realOled;

    void SetPreviewBit(Vec2_int16 pos, bool val) {
        if (pos.x < 0 || pos.y < 0 || pos.x >= facePrevW || pos.y >= facePrevH)
            return;
        uint8_t &byte = Display::facePreview[pos.y][pos.x >> 3];
        const uint8_t mask = 0x80 >> (pos.x & 7);
        if (val)
            byte |= mask;
        else
            byte &= ~mask;
    }
    void DrawPreviewPixel(const RGBA8888 &col, Vec2_int16 pos) {
        if (col.IsInvisible())
            return;
        SetPreviewBit(pos, !col.IsBlack());
    }
    void DrawPreviewPixel(const RGB888 &col, Vec2_int16 pos) {
        SetPreviewBit(pos, !col.IsBlack());
    }
    void DrawPreviewPixel(uint16_t col, Vec2_int16 pos) {
        SetPreviewBit(pos, col != 0);
    }
    void DrawPreviewPixel(bool col, Vec2_int16 pos) {
        SetPreviewBit(pos, col);
    }
#endif
}