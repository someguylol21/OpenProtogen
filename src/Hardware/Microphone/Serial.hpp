#pragma once
#include "Config/Config.hpp"
#if MICROPHONE_TYPE == MICROPHONE_TYPE_SERIAL // Can't use IS_TYPE because SERIAL is 0x0 in Arduino.h
#include "Microphone.hpp"
#include <atomic>

struct Microphone_Serial : Microphone { // NOLINT(readability-identifier-naming)
  private:
    uint8_t rxBuf[4]{};
    uint8_t rxIdx = 0;
    bool synced = false;

    std::atomic<uint16_t> loudness{0};
    std::atomic<uint16_t> centroid{0};

  public:
    Microphone_Serial() {}
    bool Init() override { return true; }
    void Update() override {
        if (!Microphone::enabled)
            return;

        while (Serial.available() > 0) {
            uint8_t b = static_cast<uint8_t>(Serial.read());

            if (!synced) {
                if (b == 'b') {
                    synced = true;
                    rxIdx = 0;
                }
                continue;
            }

            rxBuf[rxIdx++] = b;
            if (rxIdx < 4)
                continue;

            uint16_t newLoudness = uint16_t(rxBuf[0]) | (uint16_t(rxBuf[1]) << 8);
            uint16_t newCentroid = uint16_t(rxBuf[2]) | (uint16_t(rxBuf[3]) << 8);

            loudness.store(newLoudness, std::memory_order_relaxed);
            centroid.store(newCentroid, std::memory_order_relaxed);
            synced = false;
        }
    }

    uint16_t GetLoudness() override {
        return loudness.load(std::memory_order_relaxed);
    }

    uint16_t GetCentroid() override {
        return centroid.load(std::memory_order_relaxed);
    }
};
#endif