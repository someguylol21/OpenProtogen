#include "DMA.hpp"

#if IS_TYPE(DMA_PLATFORM, ESP)

#include <algorithm>

#include <driver/adc.h>
#include <driver/i2s.h>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <soc/soc.h>
#include <soc/syscon_reg.h>


class DMABackend {
public:
    static bool Init(DMA& dma, int pin, unsigned adcIndex);
    static void End(DMA& dma);

    static void Drain(DMA& dma);

    static bool CopyLatest(DMA& dma, uint16_t* dst, size_t n);
    static size_t Available(DMA& dma);

private:
    static constexpr i2s_port_t I2SPort = I2S_NUM_0;
    static constexpr size_t MaxStreams = ADC1_CHANNEL_MAX;
    static constexpr size_t ScratchSize = 256;

    struct State {
        DMA* streams[MaxStreams]{};

        size_t count = 0;
        uint32_t sampleRate = 0;

        bool driverInstalled = false;
        bool adcEnabled = false;

        SemaphoreHandle_t mutex = nullptr;

        uint16_t scratch[ScratchSize]{};
    };

    static State& GetState() {
        static State state;
        return state;
    }

    static bool Lock(State& state) {
        if (!state.mutex)
            state.mutex = xSemaphoreCreateMutex();

        return state.mutex &&
               xSemaphoreTake(state.mutex, portMAX_DELAY) == pdTRUE;
    }

    static void Unlock(State& state) {
        xSemaphoreGive(state.mutex);
    }

    static void Stop(State& state);

    static bool Configure(State& state);

    static void DrainUnlocked(State& state);

    static void WritePattern(const State& state);
};


// ============================================================
// Stop I2S ADC
// ============================================================

void DMABackend::Stop(State& state) {
    if (state.adcEnabled) {
        i2s_adc_disable(I2SPort);
        state.adcEnabled = false;
    }

    if (state.driverInstalled) {
        i2s_driver_uninstall(I2SPort);
        state.driverInstalled = false;
    }
}


// ============================================================
// ADC scan pattern
// ============================================================

void DMABackend::WritePattern(const State& state) {
    uint32_t pattern[4] = {};

    for (size_t i = 0; i < state.count; i++) {
        const uint8_t channel =
            static_cast<uint8_t>(state.streams[i]->pin_) & 0x0F;

        // Pattern entry:
        // [7:4] ADC channel
        // [3:2] ADC width: 3 = 12-bit
        // [1:0] attenuation: 3 = 11/12 dB
        const uint8_t entry =
            (channel << 4) |
            (3 << 2) |
            3;

        pattern[i / 4] |=
            static_cast<uint32_t>(entry) << (24 - (i % 4) * 8);
    }

    WRITE_PERI_REG(
        SYSCON_SARADC_SAR1_PATT_TAB1_REG,
        pattern[0]
    );

    WRITE_PERI_REG(
        SYSCON_SARADC_SAR1_PATT_TAB2_REG,
        pattern[1]
    );

    WRITE_PERI_REG(
        SYSCON_SARADC_SAR1_PATT_TAB3_REG,
        pattern[2]
    );

    WRITE_PERI_REG(
        SYSCON_SARADC_SAR1_PATT_TAB4_REG,
        pattern[3]
    );

    // Pattern length register stores length - 1.
    SET_PERI_REG_BITS(
        SYSCON_SARADC_CTRL_REG,
        SYSCON_SARADC_SAR1_PATT_LEN,
        state.count - 1,
        SYSCON_SARADC_SAR1_PATT_LEN_S
    );
}


// ============================================================
// Configure shared I2S ADC scanner
// ============================================================

bool DMABackend::Configure(State& state) {
    Stop(state);

    if (state.count == 0)
        return true;

    const uint64_t totalSampleRate =
        static_cast<uint64_t>(state.sampleRate) * state.count;

    // ESP32 built-in ADC through I2S: maximum 150 kHz.
    if (totalSampleRate > 150000)
        return false;

    i2s_config_t config = {};

    config.mode = static_cast<i2s_mode_t>(
        I2S_MODE_MASTER |
        I2S_MODE_RX |
        I2S_MODE_ADC_BUILT_IN
    );

    config.sample_rate = static_cast<int>(totalSampleRate);
    config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    config.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
    config.communication_format = I2S_COMM_FORMAT_STAND_MSB;
    config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;

    config.dma_buf_count = 4;
    config.dma_buf_len = 256;

    if (i2s_driver_install(
            I2SPort,
            &config,
            0,
            nullptr
        ) != ESP_OK) {
        return false;
    }

    state.driverInstalled = true;

    if (i2s_set_adc_mode(
            ADC_UNIT_1,
            static_cast<adc1_channel_t>(state.streams[0]->pin_)
        ) != ESP_OK) {
        Stop(state);
        return false;
    }

    // Program scan pattern before enabling ADC sampling.
    WritePattern(state);

    if (i2s_adc_enable(I2SPort) != ESP_OK) {
        Stop(state);
        return false;
    }

    state.adcEnabled = true;

    // Reconfiguration restarts sampling.
    for (size_t i = 0; i < state.count; i++)
        state.streams[i]->Reset();

    return true;
}


// ============================================================
// Drain I2S samples into the corresponding rings
// ============================================================

void DMABackend::DrainUnlocked(State& state) {
    if (!state.driverInstalled || state.count == 0)
        return;

    while (true) {
        size_t bytes = 0;

        const esp_err_t result = i2s_read(
            I2SPort,
            state.scratch,
            sizeof(state.scratch),
            &bytes,
            0
        );

        if (result != ESP_OK || bytes < sizeof(uint16_t))
            break;

        const size_t count = bytes / sizeof(uint16_t);

        for (size_t i = 0; i < count; i++) {
            const uint16_t raw = state.scratch[i];

            const uint8_t channel = (raw >> 12) & 0x0F;
            const uint16_t value = raw & 0x0FFF;

            for (size_t j = 0; j < state.count; j++) {
                DMA* stream = state.streams[j];

                if (static_cast<uint8_t>(stream->pin_) == channel) {
                    stream->PushSample(value);
                    break;
                }
            }
        }
    }
}


// ============================================================
// Init
// ============================================================

bool DMABackend::Init(DMA& dma, int pin, unsigned adcIndex) {
    if (dma.initialized_ ||
        dma.ring_.empty() ||
        dma.sampleRateHz_ == 0 ||
        pin < 0 ||
        pin >= ADC1_CHANNEL_MAX) {
        return false;
    }

    // ESP32 built-in ADC scanner uses ADC1.
    if (adcIndex != 0xFFFFFFFFu && adcIndex != 0)
        return false;

    State& state = GetState();

    if (!Lock(state))
        return false;

    if (state.count >= MaxStreams ||
        (state.count && state.sampleRate != dma.sampleRateHz_)) {
        Unlock(state);
        return false;
    }

    // No duplicate ADC channels.
    for (size_t i = 0; i < state.count; i++) {
        if (state.streams[i]->pin_ == pin) {
            Unlock(state);
            return false;
        }
    }

    if (static_cast<uint64_t>(dma.sampleRateHz_) *
            (state.count + 1) > 150000) {
        Unlock(state);
        return false;
    }

    dma.pin_ = pin;
    dma.adcIndex_ = 0;
    dma.initialized_ = true;

    state.streams[state.count++] = &dma;
    state.sampleRate = dma.sampleRateHz_;

    if (!Configure(state)) {
        state.streams[--state.count] = nullptr;

        dma.pin_ = -1;
        dma.initialized_ = false;

        if (state.count == 0)
            state.sampleRate = 0;
        else
            Configure(state);

        Unlock(state);
        return false;
    }

    Unlock(state);
    return true;
}


// ============================================================
// End
// ============================================================

void DMABackend::End(DMA& dma) {
    if (!dma.initialized_)
        return;

    State& state = GetState();

    if (!Lock(state))
        return;

    for (size_t i = 0; i < state.count; i++) {
        if (state.streams[i] != &dma)
            continue;

        for (size_t j = i; j + 1 < state.count; j++)
            state.streams[j] = state.streams[j + 1];

        state.streams[--state.count] = nullptr;
        break;
    }

    dma.pin_ = -1;
    dma.initialized_ = false;
    dma.Reset();

    if (state.count == 0)
        state.sampleRate = 0;

    Configure(state);

    Unlock(state);
}


// ============================================================
// Public operations
// ============================================================

void DMABackend::Drain(DMA&) {
    State& state = GetState();

    if (!Lock(state))
        return;

    DrainUnlocked(state);

    Unlock(state);
}

bool DMABackend::CopyLatest(
    DMA& dma,
    uint16_t* dst,
    size_t n
) {
    if (!dma.initialized_ ||
        !dst ||
        n == 0 ||
        n > dma.ring_.size()) {
        return false;
    }

    State& state = GetState();

    if (!Lock(state))
        return false;

    DrainUnlocked(state);

    if (dma.stored_ < n) {
        Unlock(state);
        return false;
    }

    const size_t start =
        (dma.writePos_ + dma.ring_.size() - n) %
        dma.ring_.size();

    for (size_t i = 0; i < n; i++)
        dst[i] = dma.ring_[(start + i) % dma.ring_.size()];

    Unlock(state);
    return true;
}

size_t DMABackend::Available(DMA& dma) {
    if (!dma.initialized_)
        return 0;

    State& state = GetState();

    if (!Lock(state))
        return 0;

    DrainUnlocked(state);

    const size_t result = dma.stored_;

    Unlock(state);
    return result;
}


// ============================================================
// DMA common methods
// ============================================================

DMA::DMA(size_t ringSize, uint32_t sampleRate)
    : ring_(ringSize, 0),
      sampleRateHz_(sampleRate) {}

DMA::~DMA() {
    End();
}

void DMA::PushSample(uint16_t sample) {
    if (ring_.empty())
        return;

    ring_[writePos_] = sample;
    writePos_ = (writePos_ + 1) % ring_.size();

    if (stored_ < ring_.size())
        stored_++;
}

void DMA::Reset() {
    writePos_ = 0;
    stored_ = 0;
}

bool DMA::Init(int pin, unsigned adcIndex) {
    return DMABackend::Init(*this, pin, adcIndex);
}

void DMA::End() {
    DMABackend::End(*this);
}

void DMA::Drain() {
    DMABackend::Drain(*this);
}

bool DMA::CopyLatest(uint16_t* dst, size_t n) {
    return DMABackend::CopyLatest(*this, dst, n);
}

size_t DMA::Available() {
    return DMABackend::Available(*this);
}

uint16_t DMA::ReadLatest() {
    uint16_t sample = 0;
    CopyLatest(&sample, 1);
    return sample;
}

uint16_t DMA::ReadMedian5() {
    uint16_t samples[5];

    if (!CopyLatest(samples, 5))
        return 0;

    std::sort(samples, samples + 5);
    return samples[2];
}

#endif // IS_TYPE(DMA_PLATFORM, ESP)