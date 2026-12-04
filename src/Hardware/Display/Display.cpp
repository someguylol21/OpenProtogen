#include "Display.hpp"
#include "Hardware/Display/Hub75.hpp"
#include "Hardware/Display/Ssd1306.hpp"

#if DISPLAY_TYPE == DISPLAY_TYPE_HUB75
static DisplayDriver_Hub75 realDisp;
#else
#error "Invalid DISPLAY_TYPE!"
#endif

#if OLED_TYPE != 0
#if OLED_TYPE == OLED_TYPE_SSD1306
static DisplayDriver_Ssd1306 realOled;
#else
#error "Invalid OLED_TYPE!"
#endif
#endif

namespace Display {
    DisplayDriver &current = realDisp;
#if OLED_TYPE != 0
    uint8_t facePreview[facePrevH][facePrevS] = {0};
    SemaphoreHandle_t previewMutex = nullptr;
    DisplayDriver& oled = realOled;
#endif
}