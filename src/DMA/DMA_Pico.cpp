#include "DMA.hpp"
#if IS_TYPE(DMA_PLATFORM, PICO)

#include <algorithm>
#include <cstdint>

#include <pico/platform.h>

#include <hardware/adc.h>
#include <hardware/dma.h>
#include <hardware/irq.h>
#include <hardware/sync.h>

#include <hardware/structs/adc.h>
#include <hardware/structs/dma.h>


namespace {

constexpr size_t MaxPicoStreams = 8;

// Number of ADC samples captured by each hardware DMA buffer.
// Two buffers alternate continuously.
constexpr size_t DMABlockSize = 128;

alignas(4) uint16_t dmaBufferA[DMABlockSize];
alignas(4) uint16_t dmaBufferB[DMABlockSize];


// Convert a physical GPIO number to an ADC input number.
//
// RP2040 and RP2350A:
//   GPIO26 -> ADC0
//   GPIO27 -> ADC1
//   GPIO28 -> ADC2
//   GPIO29 -> ADC3
//
// RP2350B:
//   GPIO40 -> ADC0
//   GPIO41 -> ADC1
//   ...
//   GPIO47 -> ADC7

bool GPIOToADCChannel(int gpio, int& channel) {
    if (gpio >= 26 && gpio <= 29) {
        channel = gpio - 26;
        return true;
    }

#if defined(PICO_RP2350)

    if (gpio >= 40 && gpio <= 47) {
        channel = gpio - 40;
        return true;
    }

#endif

    return false;
}

}


// ============================================================
// Backend
// ============================================================

class DMABackend {
public:
    static bool Init(DMA& dma, int pin, unsigned adcIndex);
    static void End(DMA& dma);

    static void Drain(DMA& dma);

    static bool CopyLatest(DMA& dma, uint16_t* dst, size_t n);
    static size_t Available(DMA& dma);

    // Registered as a shared DMA IRQ handler.
    static void PicoIRQ();

private:
    struct State {
        DMA* streams[MaxPicoStreams]{};

        size_t count = 0;
        size_t phase = 0;

        uint32_t sampleRate = 0;

        int dmaA = -1;
        int dmaB = -1;

        bool adcInitialized = false;
        bool irqRegistered = false;
        bool running = false;
    };

    static State& GetState() {
        static State state;
        return state;
    }

    static void ProcessBuffer(const uint16_t* buffer, size_t count);

    static bool Configure();

    static void Shutdown();

    static bool LockAndCopy(
        DMA& dma,
        uint16_t* dst,
        size_t n
    );
};


// ============================================================
// Process completed hardware DMA buffer
// ============================================================

void DMABackend::ProcessBuffer(
    const uint16_t* buffer,
    size_t count
) {
    State& state = GetState();

    if (!state.running || state.count == 0)
        return;

    for (size_t i = 0; i < count; i++) {
        DMA* stream = state.streams[state.phase];

        if (stream)
            stream->PushSample(buffer[i] & 0x0FFF);

        state.phase++;

        if (state.phase >= state.count)
            state.phase = 0;
    }
}


// ============================================================
// DMA interrupt
// ============================================================

void DMABackend::PicoIRQ() {
    State& state = GetState();

    const uint32_t pending = dma_hw->ints0;

    if (state.dmaA >= 0) {
        const uint32_t bitA = 1u << state.dmaA;

        if (pending & bitA) {
            // Acknowledge the completed channel.
            dma_hw->ints0 = bitA;

            // Copy its samples into the individual software rings.
            ProcessBuffer(dmaBufferA, DMABlockSize);

            // Re-arm channel A. Channel B is currently capturing.
            dma_channel_set_write_addr(
                state.dmaA,
                dmaBufferA,
                false
            );

            dma_channel_set_trans_count(
                state.dmaA,
                DMABlockSize,
                false
            );
        }
    }

    if (state.dmaB >= 0) {
        const uint32_t bitB = 1u << state.dmaB;

        if (pending & bitB) {
            dma_hw->ints0 = bitB;

            ProcessBuffer(dmaBufferB, DMABlockSize);

            // Re-arm channel B. Channel A is currently capturing.
            dma_channel_set_write_addr(
                state.dmaB,
                dmaBufferB,
                false
            );

            dma_channel_set_trans_count(
                state.dmaB,
                DMABlockSize,
                false
            );
        }
    }
}


// ============================================================
// Configure ADC and the two alternating DMA channels
// ============================================================

bool DMABackend::Configure() {
    State& state = GetState();

    if (state.count == 0)
        return false;

    const uint64_t totalRate =
        static_cast<uint64_t>(state.sampleRate) * state.count;

    // RP2040/RP2350 ADC clock is 48 MHz.
    // One conversion takes at least 96 ADC clock cycles.
    if (totalRate == 0 || totalRate > 500000)
        return false;

    const float clockDiv =
        (48000000.0f / static_cast<float>(totalRate)) - 1.0f;

    // ADC clock divider has a 16-bit integer part and 8-bit fraction.
    if (clockDiv < 0.0f || clockDiv >= 65536.0f)
        return false;

    // Stop conversions before modifying the scan configuration.
    adc_run(false);

    if (state.dmaA >= 0)
        dma_channel_abort(state.dmaA);

    if (state.dmaB >= 0)
        dma_channel_abort(state.dmaB);

    // Clear any pending DMA IRQs.
    if (state.dmaA >= 0)
        dma_hw->ints0 = 1u << state.dmaA;

    if (state.dmaB >= 0)
        dma_hw->ints0 = 1u << state.dmaB;

    // Stop FIFO writes and clear any old samples.
    adc_fifo_setup(false, false, 1, false, false);
    adc_fifo_drain();

    uint32_t channelMask = 0;

    // Streams are sorted by ADC channel before Configure().
    // This is important because round-robin conversion advances
    // through the enabled ADC inputs.
    for (size_t i = 0; i < state.count; i++) {
        const int channel = state.streams[i]->adcChannel_;

        if (channel < 0 || channel >= 8)
            return false;

        channelMask |= 1u << channel;
    }

    // Enable round-robin sampling over the registered ADC inputs.
    adc_set_round_robin(channelMask);

    // The first conversion uses the currently selected input.
    adc_select_input(
        static_cast<uint>(state.streams[0]->adcChannel_)
    );

    adc_set_clkdiv(clockDiv);

    // FIFO:
    // - write each conversion into FIFO
    // - enable DMA requests
    // - request DMA when at least one sample is present
    // - keep 12-bit sample values in 16-bit transfers
    adc_fifo_setup(
        true,
        true,
        1,
        false,
        false
    );

    // --------------------------------------------------------
    // DMA channel A
    // --------------------------------------------------------

    dma_channel_config configA =
        dma_channel_get_default_config(state.dmaA);

    channel_config_set_transfer_data_size(
        &configA,
        DMA_SIZE_16
    );

    channel_config_set_read_increment(
        &configA,
        false
    );

    channel_config_set_write_increment(
        &configA,
        true
    );

    channel_config_set_dreq(
        &configA,
        DREQ_ADC
    );

    channel_config_set_chain_to(
        &configA,
        state.dmaB
    );

    // --------------------------------------------------------
    // DMA channel B
    // --------------------------------------------------------

    dma_channel_config configB =
        dma_channel_get_default_config(state.dmaB);

    channel_config_set_transfer_data_size(
        &configB,
        DMA_SIZE_16
    );

    channel_config_set_read_increment(
        &configB,
        false
    );

    channel_config_set_write_increment(
        &configB,
        true
    );

    channel_config_set_dreq(
        &configB,
        DREQ_ADC
    );

    channel_config_set_chain_to(
        &configB,
        state.dmaA
    );

    // Configure both channels without starting either one.
    dma_channel_configure(
        state.dmaA,
        &configA,
        dmaBufferA,
        &adc_hw->fifo,
        DMABlockSize,
        false
    );

    dma_channel_configure(
        state.dmaB,
        &configB,
        dmaBufferB,
        &adc_hw->fifo,
        DMABlockSize,
        false
    );

    // Enable interrupts for both channels.
    dma_channel_set_irq0_enabled(state.dmaA, true);
    dma_channel_set_irq0_enabled(state.dmaB, true);

    // Reset sampling phase and software rings.
    state.phase = 0;

    for (size_t i = 0; i < state.count; i++)
        state.streams[i]->Reset();

    state.running = true;

    // Start A. When A finishes, it chains to B.
    // When B finishes, it chains back to A.
    dma_start_channel_mask(1u << state.dmaA);

    // Start ADC only after the DMA channels are armed.
    adc_run(true);

    return true;
}


// ============================================================
// Release all Pico hardware resources
// ============================================================

void DMABackend::Shutdown() {
    State& state = GetState();

    adc_run(false);

    if (state.dmaA >= 0) {
        dma_channel_abort(state.dmaA);
        dma_channel_set_irq0_enabled(state.dmaA, false);
        dma_hw->ints0 = 1u << state.dmaA;
    }

    if (state.dmaB >= 0) {
        dma_channel_abort(state.dmaB);
        dma_channel_set_irq0_enabled(state.dmaB, false);
        dma_hw->ints0 = 1u << state.dmaB;
    }

    adc_fifo_setup(false, false, 1, false, false);
    adc_fifo_drain();

    state.running = false;

    if (state.irqRegistered) {
        irq_remove_handler(
            DMA_IRQ_0,
            &DMABackend::PicoIRQ
        );

        state.irqRegistered = false;
    }

    if (state.dmaA >= 0) {
        dma_channel_unclaim(state.dmaA);
        state.dmaA = -1;
    }

    if (state.dmaB >= 0) {
        dma_channel_unclaim(state.dmaB);
        state.dmaB = -1;
    }

    state.adcInitialized = false;
    state.sampleRate = 0;
    state.phase = 0;
}


// ============================================================
// Init
// ============================================================

bool DMABackend::Init(
    DMA& dma,
    int pin,
    unsigned adcIndex
) {
    State& state = GetState();

    if (dma.initialized_ ||
        dma.ring_.empty() ||
        dma.sampleRateHz_ == 0) {
        return false;
    }

    // RP2040/RP2350 have one ADC peripheral.
    if (adcIndex != 0xFFFFFFFFu && adcIndex != 0)
        return false;

    int adcChannel = -1;

    if (!GPIOToADCChannel(pin, adcChannel))
        return false;

    if (state.count >= MaxPicoStreams)
        return false;

    // All streams must use the same per-channel sampling rate.
    if (state.count && state.sampleRate != dma.sampleRateHz_)
        return false;

    // Reject duplicate ADC inputs.
    for (size_t i = 0; i < state.count; i++) {
        if (state.streams[i]->adcChannel_ == adcChannel)
            return false;
    }

    const uint64_t newTotalRate =
        static_cast<uint64_t>(dma.sampleRateHz_) *
        (state.count + 1);

    if (newTotalRate > 500000)
        return false;

    // Allocate the two hardware DMA channels on first Init().
    if (state.dmaA < 0) {
        const int channelA = dma_claim_unused_channel(false);

        if (channelA < 0)
            return false;

        const int channelB = dma_claim_unused_channel(false);

        if (channelB < 0) {
            dma_channel_unclaim(channelA);
            return false;
        }

        state.dmaA = channelA;
        state.dmaB = channelB;

        adc_init();
        state.adcInitialized = true;

        // Shared IRQ handler so other software can also use DMA_IRQ_0.
        irq_add_shared_handler(
            DMA_IRQ_0,
            &DMABackend::PicoIRQ,
            PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY
        );

        irq_set_enabled(DMA_IRQ_0, true);

        state.irqRegistered = true;
    }

    // Prepare the GPIO for ADC use.
    adc_gpio_init(static_cast<uint>(pin));

    dma.pin_ = pin;
    dma.adcChannel_ = adcChannel;
    dma.adcIndex_ = 0;
    dma.initialized_ = true;

    state.streams[state.count++] = &dma;
    state.sampleRate = dma.sampleRateHz_;

    // Sort the registered streams by ADC input number.
    // This keeps the software sample distribution aligned with
    // the hardware round-robin scan order.
    std::sort(
        state.streams,
        state.streams + state.count,
        [](const DMA* a, const DMA* b) {
            return a->adcChannel_ < b->adcChannel_;
        }
    );

    if (!Configure()) {
        // Remove the stream if configuration failed.
        for (size_t i = 0; i < state.count; i++) {
            if (state.streams[i] != &dma)
                continue;

            for (size_t j = i; j + 1 < state.count; j++)
                state.streams[j] = state.streams[j + 1];

            state.streams[--state.count] = nullptr;
            break;
        }

        dma.initialized_ = false;
        dma.pin_ = -1;
        dma.adcChannel_ = -1;

        if (state.count == 0)
            Shutdown();
        else
            Configure();

        return false;
    }

    return true;
}


// ============================================================
// End
// ============================================================

void DMABackend::End(DMA& dma) {
    State& state = GetState();

    if (!dma.initialized_)
        return;

    // Stop ADC before changing the round-robin list.
    adc_run(false);

    for (size_t i = 0; i < state.count; i++) {
        if (state.streams[i] != &dma)
            continue;

        for (size_t j = i; j + 1 < state.count; j++)
            state.streams[j] = state.streams[j + 1];

        state.streams[--state.count] = nullptr;
        break;
    }

    dma.initialized_ = false;
    dma.pin_ = -1;
    dma.adcChannel_ = -1;
    dma.Reset();

    if (state.count == 0) {
        Shutdown();
        return;
    }

    Configure();
}


// ============================================================
// Public backend operations
// ============================================================

void DMABackend::Drain(DMA&) {
    // Pico samples are continuously transferred from the ADC FIFO
    // and distributed into software rings by the DMA IRQ.
}

bool DMABackend::LockAndCopy(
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

    // The DMA IRQ handler is registered on the core that called Init().
    // Disable that core's interrupts while copying the ring.
    const uint32_t irqState = save_and_disable_interrupts();

    if (dma.stored_ < n) {
        restore_interrupts(irqState);
        return false;
    }

    const size_t start =
        (dma.writePos_ + dma.ring_.size() - n) %
        dma.ring_.size();

    for (size_t i = 0; i < n; i++) {
        dst[i] = dma.ring_[
            (start + i) % dma.ring_.size()
        ];
    }

    restore_interrupts(irqState);

    return true;
}

bool DMABackend::CopyLatest(
    DMA& dma,
    uint16_t* dst,
    size_t n
) {
    return LockAndCopy(dma, dst, n);
}

size_t DMABackend::Available(DMA& dma) {
    if (!dma.initialized_)
        return 0;

    const uint32_t irqState = save_and_disable_interrupts();

    const size_t result = dma.stored_;

    restore_interrupts(irqState);

    return result;
}


// ============================================================
// DMA common implementation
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

    for (int i = 1; i < 5; i++) {
        const uint16_t value = samples[i];

        int j = i - 1;

        while (j >= 0 && samples[j] > value) {
            samples[j + 1] = samples[j];
            j--;
        }

        samples[j + 1] = value;
    }

    return samples[2];
}

#endif // DMA_PLATFORM_PICO