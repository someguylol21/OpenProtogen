#include "DMA.hpp"

#if IS_TYPE(DMA_PLATFORM, TEENSY)

#include <algorithm>
#include <cstdint>

#include <ADC.h>

#if !defined(ADC_USE_DMA)
    #error "DMA: Teensy ADC library must have DMA support enabled."
#endif

#if !defined(ADC_USE_TIMER)
    #error "DMA: Teensy backend requires ADC timer support. Teensy LC is not supported."
#endif

#include <AnalogBufferDMA.h>


namespace {

constexpr size_t TransferBufferSize = 128;

#if defined(ADC_DUAL_ADCS)
constexpr unsigned ADCCount = 2;
#else
constexpr unsigned ADCCount = 1;
#endif


// ============================================================
// Hardware DMA buffers
// ============================================================

// ADC0

DMAMEM static volatile uint16_t adc0BufferA[TransferBufferSize]
    __attribute__((aligned(32)));

DMAMEM static volatile uint16_t adc0BufferB[TransferBufferSize]
    __attribute__((aligned(32)));

static AnalogBufferDMA adc0DMA(
    adc0BufferA,
    TransferBufferSize,
    adc0BufferB,
    TransferBufferSize
);


// ADC1, only on boards with two ADC modules.

#if defined(ADC_DUAL_ADCS)

DMAMEM static volatile uint16_t adc1BufferA[TransferBufferSize]
    __attribute__((aligned(32)));

DMAMEM static volatile uint16_t adc1BufferB[TransferBufferSize]
    __attribute__((aligned(32)));

static AnalogBufferDMA adc1DMA(
    adc1BufferA,
    TransferBufferSize,
    adc1BufferB,
    TransferBufferSize
);

#endif


// One shared ADC controller.

ADC* GetADC() {
    static ADC* adc = new ADC();
    return adc;
}


AnalogBufferDMA* GetCapture(unsigned index) {
    if (index == 0)
        return &adc0DMA;

#if defined(ADC_DUAL_ADCS)
    if (index == 1)
        return &adc1DMA;
#endif

    return nullptr;
}


// ============================================================
// ADC slots
// ============================================================

struct Slot {
    DMA* owner = nullptr;
    ADC_Module* module = nullptr;
    AnalogBufferDMA* capture = nullptr;
};

Slot slots[ADCCount]{};


// ============================================================
// Interrupt-state helpers
// ============================================================

uint32_t DisableInterrupts() {
    const uint32_t previous = __get_PRIMASK();
    __disable_irq();
    return previous;
}

void RestoreInterrupts(uint32_t previous) {
    if (previous == 0)
        __enable_irq();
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

private:
    static void DrainSlot(Slot& slot);
    static void DrainAll();
};


// ============================================================
// Drain completed DMA buffers into software rings
// ============================================================

void DMABackend::DrainSlot(Slot& slot) {
    if (!slot.owner || !slot.capture)
        return;

    uint16_t samples[TransferBufferSize];
    uint16_t count = 0;

    const uint32_t irqState = DisableInterrupts();

    if (slot.capture->interrupted()) {
        volatile uint16_t* source =
            slot.capture->bufferLastISRFilled();

        count = slot.capture->bufferCountLastISRFilled();

        if (count > TransferBufferSize)
            count = TransferBufferSize;

        // Copy the completed hardware buffer while its index
        // cannot change through the DMA completion ISR.
        for (uint16_t i = 0; i < count; i++)
            samples[i] = source[i];

        slot.capture->clearInterrupt();
    }

    RestoreInterrupts(irqState);

    // Copy into the software ring outside the critical section.
    for (uint16_t i = 0; i < count; i++)
        slot.owner->PushSample(samples[i]);
}


void DMABackend::DrainAll() {
    for (unsigned i = 0; i < ADCCount; i++)
        DrainSlot(slots[i]);
}


// ============================================================
// Init
// ============================================================

bool DMABackend::Init(
    DMA& dma,
    int pin,
    unsigned adcIndex
) {
    if (dma.initialized_ ||
        dma.ring_.empty() ||
        dma.sampleRateHz_ == 0 ||
        pin < 0 ||
        pin > 255) {
        return false;
    }

    ADC* adc = GetADC();

    unsigned selectedADC = ADCCount;

    // Explicit ADC selection.
    if (adcIndex != 0xFFFFFFFFu) {
        if (adcIndex >= ADCCount)
            return false;

        if (slots[adcIndex].owner)
            return false;

        if (!adc->adc[adcIndex]->checkPin(
                static_cast<uint8_t>(pin))) {
            return false;
        }

        selectedADC = adcIndex;
    }

    // Automatic ADC selection.
    else {
        for (unsigned i = 0; i < ADCCount; i++) {
            if (slots[i].owner)
                continue;

            if (adc->adc[i]->checkPin(
                    static_cast<uint8_t>(pin))) {
                selectedADC = i;
                break;
            }
        }
    }

    if (selectedADC >= ADCCount)
        return false;

    Slot& slot = slots[selectedADC];

    ADC_Module* module = adc->adc[selectedADC];
    AnalogBufferDMA* capture = GetCapture(selectedADC);

    if (!module || !capture)
        return false;


    // ========================================================
    // ADC configuration
    // ========================================================

    pinMode(pin, INPUT_DISABLE);

    module->setResolution(12);

    // Disable hardware averaging for raw audio sampling.
    module->setAveraging(0);

    module->setConversionSpeed(
        ADC_CONVERSION_SPEED::VERY_HIGH_SPEED
    );

    module->setSamplingSpeed(
        ADC_SAMPLING_SPEED::VERY_HIGH_SPEED
    );


    // ========================================================
    // Start DMA
    // ========================================================

    // AnalogBufferDMA configures the DMA channel and enables
    // ADC DMA requests.

    capture->init(
        adc,
        static_cast<int8_t>(selectedADC)
    );

    // Select the ADC pin before starting its timer.
    if (!module->startSingleRead(static_cast<uint8_t>(pin))) {
        module->stopTimer();
        module->stopContinuous();
        module->disableDMA();

        capture->_dmachannel_adc.disable();

        AnalogBufferDMA::_activeObjectPerADC[selectedADC] = nullptr;

        return false;
    }


    // Register the instance before the timer starts.
    slot.owner = &dma;
    slot.module = module;
    slot.capture = capture;

    dma.pin_ = pin;
    dma.adcIndex_ = selectedADC;
    dma.initialized_ = true;

    dma.Reset();

    // Each ADC module has its own timer.
    module->startTimer(dma.sampleRateHz_);

    return true;
}


// ============================================================
// End
// ============================================================

void DMABackend::End(DMA& dma) {
    if (!dma.initialized_)
        return;

    const unsigned index = dma.adcIndex_;

    if (index >= ADCCount)
        return;

    Slot& slot = slots[index];

    if (slot.owner == &dma) {
        // Stop new ADC conversions first.
        slot.module->stopTimer();
        slot.module->stopContinuous();

        // Stop ADC DMA requests and its DMA channel.
        slot.module->disableDMA();
        slot.capture->_dmachannel_adc.disable();

        AnalogBufferDMA::_activeObjectPerADC[index] = nullptr;

        slot.owner = nullptr;
        slot.module = nullptr;
        slot.capture = nullptr;
    }

    dma.pin_ = -1;
    dma.adcIndex_ = 0xFFFFFFFFu;
    dma.initialized_ = false;

    dma.Reset();
}


// ============================================================
// Public operations
// ============================================================

void DMABackend::Drain(DMA&) {
    DrainAll();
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

    DrainAll();

    if (dma.stored_ < n)
        return false;

    const size_t start =
        (dma.writePos_ + dma.ring_.size() - n) %
        dma.ring_.size();

    for (size_t i = 0; i < n; i++)
        dst[i] = dma.ring_[(start + i) % dma.ring_.size()];

    return true;
}

size_t DMABackend::Available(DMA& dma) {
    if (!dma.initialized_)
        return 0;

    DrainAll();

    return dma.stored_;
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

#endif // IS_TYPE(DMA_PLATFORM, TEENSY)