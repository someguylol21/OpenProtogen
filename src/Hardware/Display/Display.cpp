#include "Display.hpp"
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

namespace Display {
    DisplayDriver &current = realDisp;
#if !IS_TYPE(OLED_TYPE, NONE)
    uint8_t facePreview[facePrevH][facePrevS] = {0};
    SemaphoreHandle_t previewMutex = nullptr;
    DisplayDriver& oled = realOled;
#endif
}