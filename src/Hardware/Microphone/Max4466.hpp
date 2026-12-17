#pragma once
#include "Config/Config.hpp"
#if IS_TYPE(MICROPHONE_TYPE, MAX4466)
#include "DMA/DMA.hpp"
#include "Microphone.hpp"
#include "driver/adc.h"
#include <atomic>

#if IS_TYPE(DMA_PLATFORM, NONE)
// TODO: Implement non-DMA Max4466
#else
struct Microphone_Max4466 : Microphone { // NOLINT(readability-identifier-naming)
  private:
    bool initialized = false;
    std::atomic<int> loudness{0};
    DMA dma{512, 16000};

  public:
    Microphone_Max4466() {}

    bool Init() override {
#if IS_TYPE(DMA_PLATFORM, ESP)
        adc1_config_width(ADC_WIDTH_BIT_12);
        adc1_config_channel_atten((adc1_channel_t)Config::Max4466::pin, ADC_ATTEN_DB_12);
#endif
        if (!dma.Init(Config::Max4466::pin))
            return false;
        initialized = true;
        return true;
    }
    void Update() override {
        if (!initialized || !Microphone::enabled)
            return;
        static uint16_t win[64];
        if (!dma.CopyLatest(win, 64))
            return;
        std::sort(win, win + 64);
        int val = (win[61] - win[2]) - Microphone::minMic; // peak to peak loudness with some padding
        if (val < 0)
            val = 0;

        constexpr size_t histSize = 3;
        static int hist[histSize] = {0};
        static int sorted[histSize];
        static int h = 0;
        hist[h] = val;
        h = (h + 1) % histSize;
        std::copy(hist, hist + histSize, sorted);
        std::sort(sorted, sorted + histSize);
        if ((histSize % 2) == 1)
            loudness = sorted[histSize / 2];
        else
            loudness = (sorted[histSize / 2 - 1] + sorted[histSize / 2]) / 2;
    }
    uint16_t GetLoudness() override {
        return loudness;
    }
    uint16_t GetCentroid() override { return 0; }
};
#endif

#endif