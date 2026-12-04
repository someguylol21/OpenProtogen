#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include "Config/Config.hpp"

// clang-format off
#define DMA_PLATFORM_NONE   0
#define DMA_PLATFORM_PICO   1
#define DMA_PLATFORM_ESP    2
#define DMA_PLATFORM_TEENSY 3

#ifndef DMA_PLATFORM

    #if defined(PICO_RP2040) || defined(PICO_RP2350) || \
        defined(ARDUINO_ARCH_RP2040)

        #define DMA_PLATFORM DMA_PLATFORM_PICO

    #elif defined(ARDUINO_ARCH_ESP32) || defined(ESP_PLATFORM) || \
          defined(ESP32)

        #define DMA_PLATFORM DMA_PLATFORM_ESP

    #elif defined(TEENSYDUINO)

        #define DMA_PLATFORM DMA_PLATFORM_TEENSY

    #else

        #define DMA_PLATFORM DMA_PLATFORM_NONE
        #warning "DMA: Unknown Platform (No DMA Implementation, check DMA/DMA.hpp)"

    #endif

#endif

// clang-format on

class DMABackend;

class DMA {
  public:
    // ringSize: software ring capacity in samples.
    // sampleRate: samples per second for this stream.
    explicit DMA(size_t ringSize = 512, uint32_t sampleRate = 8000);

    ~DMA();

    DMA(const DMA &) = delete;
    DMA &operator=(const DMA &) = delete;

    // ESP32: ADC1 channel.
    // Teensy: analog pin.
    // Pico: GPIO number connected to an ADC input.
    //
    // adcIndex is used by platforms with multiple ADC modules.
    bool Init(int pin, unsigned adcIndex = 0xFFFFFFFFu);

    void End();

    // Transfers newly received hardware samples into the software ring.
    // On Pico, the DMA interrupt does this continuously.
    void Drain();

    // Copies the newest n samples, oldest first.
    bool CopyLatest(uint16_t *dst, size_t n);

    uint16_t ReadLatest();

    // Median of the five newest samples.
    uint16_t ReadMedian5();

    size_t Available();

  private:
    friend class DMABackend;

    std::vector<uint16_t> ring_;

    size_t writePos_ = 0;
    size_t stored_ = 0;

    uint32_t sampleRateHz_;

    int pin_ = -1;
    int adcChannel_ = -1;

    unsigned adcIndex_ = 0xFFFFFFFFu;

    bool initialized_ = false;

    void PushSample(uint16_t sample);
    void Reset();
};