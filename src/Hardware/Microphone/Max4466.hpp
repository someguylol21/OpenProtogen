#pragma once
#include "Config/Config.hpp"
#include "DMA/DMA.hpp"
#include "Microphone.hpp"

#if IS_TYPE(DMA_PLATFORM, NONE)
#else
struct Microphone_Max4466 : Microphone { // NOLINT(readability-identifier-naming)
  private:
    int loudness = 0;
    DMA dma{512, 16000};

  public:
    Microphone_Max4466() {}

    bool Init() override {
#if IS_TYPE(DMA_PLATFORM, ESP)
        adc1_config_width(ADC_WIDTH_BIT_12);
        adc1_config_channel_atten(Config::Mic::pin, ADC_ATTEN_DB_12);
#endif
        dma.Init(Config::Mic::pin);
        return true;
    }
    void Update() override {
        static uint16_t win[64];
        dma.CopyLatest(win, 64);
        std::sort(win, win + 64);
        int spread = (win[61] - win[2]) - Microphone::minMic;
        if (spread < 0)
            spread = 0;

        static int hist[3] = {0, 0, 0};
        static int h = 0;
        hist[h] = spread;
        h = (h + 1) % 3;
        int a = hist[0], b = hist[1], c = hist[2];
        loudness = std::max(std::min(a, b), std::min(std::max(a, b), c));
    }
    int GetLoudness() override {
        return loudness;
    }
};
#endif