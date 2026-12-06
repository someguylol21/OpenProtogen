# DMA reference

This document describes the intended public API of the project's `DMA` class and how to use it from microphone or other ADC code.

> **Implementation status:** This reference is based on the `DMA.hpp`, ESP32, Teensy and Pico implementations discussed in this conversation. Those implementations have not been compiled and tested together against your exact PlatformIO environments and board packages. In particular, check the Teensy `ADC` / `AnalogBufferDMA` API against the installed library version before treating that backend as finished.

## 1. What `DMA` represents

A `DMA` object represents **one ADC sampling stream**. It owns a software ring buffer containing recent ADC samples and uses a platform-specific backend to get samples from the hardware.

Example:

```cpp
DMA micDma{512, 8000};
DMA adcMidDma{8, 8000};
```

These are two independent software streams:

- `micDma` stores microphone samples in its own 512-sample ring.
- `adcMidDma` stores midpoint/reference samples in its own 8-sample ring.

The objects do not necessarily correspond to independent ADC hardware. The hardware arrangement depends on the platform. For example, the original ESP32 and RP2040/RP2350 have one ADC peripheral for this purpose, so multiple `DMA` objects share one hardware sampler. The Teensy backend can use separate ADC modules on supported boards.

## 2. What is the ring buffer?

The **ring** (also called a circular buffer) is a normal software array used to retain the newest samples.

Imagine a ring with capacity 5. New samples are written in order:

```text
After writing 10, 20, 30:

[10] [20] [30] [  ] [  ]
             ^ next write position
```

After more samples arrive:

```text
After writing 40, 50, 60:

[60] [20] [30] [40] [50]
  ^ next write position
```

The oldest sample (`10`) was overwritten by `60`. The ring always retains the newest samples that fit.

In this implementation, the ring is a `std::vector<uint16_t>` allocated when the `DMA` object is constructed. It is **not** the hardware DMA buffer. The hardware DMA buffer is a separate, platform-specific temporary buffer used to transfer samples from the ADC. The backend copies those samples into the software ring.

### Ring size

The first constructor argument is the ring capacity, measured in samples:

```cpp
DMA micDma{512, 8000}; // retain up to 512 samples
DMA midDma{8, 8000};   // retain up to 8 samples
```

Ring sizes do not need to be powers of two. The implementation uses modulo arithmetic to wrap the write position.

Memory used by the sample storage is approximately:

```text
ring size * sizeof(uint16_t)
```

For example, 512 samples use 1024 bytes for the sample array, not counting the `std::vector` object and allocator overhead.

## 3. Constructor

```cpp
DMA(size_t ringSize = 512, uint32_t sampleRate = 8000);
```

| Argument | Meaning |
|---|---|
| `ringSize` | Number of recent samples the software ring can retain. |
| `sampleRate` | Requested samples per second for this stream. |

The sample rate is expressed in **samples per second (Hz)**, not milliseconds and not bytes per second.

Examples:

```cpp
DMA micDma;          // 512 samples, 8000 samples/s
DMA micDma{1024};    // 1024 samples, 8000 samples/s
DMA micDma{512, 8000};
DMA midDma{8, 1000};
```

Whether different streams may use different rates depends on the backend; see [Platform behavior](#9-platform-behavior).

## 4. Initialization

```cpp
bool Init(int pin, unsigned adcIndex = 0xFFFFFFFFu);
```

Starts the ADC sampling stream.

| Argument | Meaning |
|---|---|
| `pin` | Platform-specific ADC input identifier. See below. |
| `adcIndex` | Optional ADC-module selection on platforms that have multiple ADC modules. The default `0xFFFFFFFFu` means automatic selection where supported. |

Returns `true` when the backend successfully initializes the stream, otherwise `false`.

The meaning of `pin` differs by platform:

| Platform | `pin` means |
|---|---|
| ESP32 | ADC1 channel number, such as `ADC1_CHANNEL_6`, not a GPIO number. |
| Teensy | Arduino analog pin, such as `A0`. |
| RP2040 / RP2350 | GPIO number connected to an ADC input, such as `26` for GPIO26. |

`adcIndex` behavior:

- ESP32: only ADC index `0` or the default automatic value is accepted by the current backend. It uses ADC1.
- Teensy: the default attempts to select an available ADC module; explicit `0` or `1` selects a module if the board/library supports it and the pin is valid for that module.
- RP2040 / RP2350: only `0` or the default automatic value is accepted because there is one ADC peripheral.

Example for an ESP32 using ADC1 channel constants:

```cpp
DMA micDma{512, 8000};
DMA adcMidDma{8, 8000};

void setup() {
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(ADC1_CHANNEL_6, ADC_ATTEN_DB_12);
    adc1_config_channel_atten(ADC1_CHANNEL_7, ADC_ATTEN_DB_12);

    const bool micOk = micDma.Init(ADC1_CHANNEL_6);
    const bool midOk = adcMidDma.Init(ADC1_CHANNEL_7);
}
```

Example for a Teensy:

```cpp
DMA micDma{512, 8000};
DMA adcMidDma{8, 8000};

void setup() {
    const bool micOk = micDma.Init(A0);
    const bool midOk = adcMidDma.Init(A2);
}
```

Example for a Pico / Pico 2:

```cpp
DMA micDma{512, 8000};
DMA adcMidDma{8, 8000};

void setup() {
    const bool micOk = micDma.Init(26); // GPIO26 / ADC0
    const bool midOk = adcMidDma.Init(27); // GPIO27 / ADC1
}
```

Always check the return value of `Init()` before assuming that samples will be available.

## 5. Reading samples

### `CopyLatest()` — equivalent of your old `CopyLatestMic()`

```cpp
bool CopyLatest(uint16_t* dst, size_t n);
```

This is the direct replacement for:

```cpp
Max4466DMA::CopyLatestMic(win, 64);
```

Use:

```cpp
uint16_t win[64];

if (micDma.CopyLatest(win, 64)) {
    // Process win[0] through win[63].
}
```

It copies the newest `n` samples from the ring into `dst`, with the **oldest of those selected samples first** and the newest sample last.

For example, if the ring currently contains these samples in chronological order:

```text
... 100, 110, 120, 130, 140, 150
```

then `CopyLatest(dst, 4)` copies:

```text
dst[0] = 120
dst[1] = 130
dst[2] = 140
dst[3] = 150
```

It does not return a pointer into the internal ring. It copies into the array you supply.

Returns:

- `true`: the requested samples were copied.
- `false`: invalid arguments, the stream is not initialized, or fewer than `n` samples are currently available.

Constraints:

- `dst` must not be `nullptr`.
- `n` must be greater than zero.
- `n` must not exceed the ring capacity.
- The ring must already contain at least `n` samples.

A typical microphone task:

```cpp
uint16_t win[64];

if (micDma.CopyLatest(win, 64)) {
    std::sort(win, win + 64);

    const int spread = win[61] - win[2];
    // Continue with your loudness processing.
}
```

### `ReadLatest()`

```cpp
uint16_t ReadLatest();
```

Returns the newest available sample.

```cpp
uint16_t sample = micDma.ReadLatest();
```

The current implementation returns `0` if it cannot copy a sample. Since zero is also a valid ADC reading, use `Available()` or `CopyLatest()` when you need to distinguish “no sample available” from an actual zero reading.

### `ReadMedian5()`

```cpp
uint16_t ReadMedian5();
```

Returns the median of the five newest samples:

```cpp
uint16_t midpoint = adcMidDma.ReadMedian5();
```

For example, if the newest five samples are:

```text
2047, 2050, 2048, 3000, 2049
```

After sorting, they are:

```text
2047, 2048, 2049, 2050, 3000
```

The returned median is `2049`. A single high or low outlier has less influence than it would on an average.

The current implementation returns `0` until five samples are available. Again, `0` is also a valid ADC reading, so check `Available() >= 5` when that distinction matters.

### `Available()`

```cpp
size_t Available();
```

Returns how many samples are currently stored in the ring.

It increases as samples arrive and stops at the ring capacity. It does **not** count every sample ever captured.

Example:

```cpp
if (micDma.Available() >= 64) {
    uint16_t win[64];
    micDma.CopyLatest(win, 64);
}
```

Because the ring overwrites its oldest samples when full, `Available()` remains at the capacity after the ring fills.

## 6. Draining and ending a stream

### `Drain()`

```cpp
void Drain();
```

Asks the backend to move samples from its hardware transfer buffer/FIFO into the software ring.

Its behavior depends on the platform:

- ESP32: reads available I2S ADC data and distributes samples to the registered streams' rings.
- Teensy: checks completed `AnalogBufferDMA` buffers and copies their samples into the relevant ring.
- Pico: the intended backend processes completed DMA buffers in its DMA interrupt, so `Drain()` does not need to do anything.

`CopyLatest()` and `Available()` call the backend's draining routine in the ESP32 and Teensy implementations, so you normally do not need to call `Drain()` separately before reading. Calling `Drain()` explicitly can be useful when you want to collect pending samples without immediately copying them.

### `End()`

```cpp
void End();
```

Stops the stream and releases the resources owned by its backend.

```cpp
micDma.End();
adcMidDma.End();
```

The destructor also calls `End()`. It is safe to call `End()` before the object is destroyed; the destructor will call it again.

Do not destroy a `DMA` object while another task or interrupt is still using it.

## 7. Platform-selection macros

The public header uses numeric platform values:

```cpp
#define DMA_PLATFORM_NONE   0
#define DMA_PLATFORM_PICO   1
#define DMA_PLATFORM_ESP    2
#define DMA_PLATFORM_TEENSY 3
```

The selected platform is stored in `DMA_PLATFORM`.

Use this macro in conditional compilation:

```cpp
#if IS_TYPE(DMA_PLATFORM, PICO)
    // Pico-specific code
#elif IS_TYPE(DMA_PLATFORM, ESP)
    // ESP32-specific code
#elif IS_TYPE(DMA_PLATFORM, TEENSY)
    // Teensy-specific code
#elif IS_TYPE(DMA_PLATFORM, NONE)
    // No hardware backend
#endif
```

The intended macro definition is:

```cpp
#define IS_TYPE(DMA_PLATFORM, platform) (DMA_PLATFORM == DMA_PLATFORM_##platform)
```

If no supported platform is detected, `DMA_PLATFORM` becomes `DMA_PLATFORM_NONE` and the header emits a warning. The unknown-platform stub should make `Init()` return `false`, reads return zero/false, and `Available()` return zero.

You can override automatic detection in PlatformIO using a numeric build flag, for example:

```ini
build_flags =
    -DDMA_PLATFORM=1
```

Only override this when you know the corresponding backend is being compiled for the selected hardware. Setting `DMA_PLATFORM` manually does not add a backend or make incompatible hardware work.

## 8. Typical microphone integration

The old implementation:

```cpp
Max4466DMA::CopyLatestMic(win, 64);
adcMid = Max4466DMA::ReadMid();
```

becomes:

```cpp
micDma.CopyLatest(win, 64);
adcMid = adcMidDma.ReadMedian5();
```

For example:

```cpp
DMA micDma{512, 8000};
DMA adcMidDma{8, 8000};

bool InitMicrophone() {
    // Use the correct pin identifiers and ADC setup for the target.
    if (!micDma.Init(Config::Max4466::pin))
        return false;

    if (!adcMidDma.Init(Config::Max4466::adcMidPin)) {
        micDma.End();
        return false;
    }

    return true;
}

void MicrophoneTask(void*) {
    uint16_t win[64];

    TickType_t lastWake = xTaskGetTickCount();

    while (true) {
        if (micDma.CopyLatest(win, 64)) {
            std::sort(win, win + 64);

            int spread = win[61] - win[2];
            // Apply thresholding and smoothing here.
        }

        if (adcMidDma.Available() >= 5) {
            const uint16_t adcMid = adcMidDma.ReadMedian5();
            // Use adcMid here.
        }

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(16));
    }
}
```

The `DMA` class only collects ADC samples. It does not calculate microphone loudness, peak-to-peak spread, RMS, noise gates, or mouth animation values. Those remain the responsibility of `Microphone_Max4466` or another higher-level component.

## 9. Platform behavior

| Feature | Original ESP32 | Teensy | RP2040 / RP2350 |
|---|---|---|---|
| Hardware ADC arrangement | One shared ADC1 scanner | Separate ADC modules on supported boards | One ADC peripheral |
| Multiple `DMA` objects | Shared scanner, separate rings | One stream per assigned ADC module in the current design | Shared sampler, separate rings |
| Per-stream sample rates | Must match across active streams | Can differ if using separate ADC modules | Must match across active streams in the current design |
| Software ring size | Per object | Per object | Per object |
| Hardware transfer storage | I2S DMA buffers | `AnalogBufferDMA` ping-pong buffers | Two alternating DMA buffers |
| `Drain()` | Reads I2S FIFO | Copies completed ADC DMA buffer | No-op; DMA IRQ handles it |

### ESP32

The current ESP32 implementation targets the **original/classic ESP32** ADC1 + I2S0 approach. Multiple software objects share I2S0's ADC scan pattern. Every active stream must use the same configured per-stream sample rate. With two active streams each set to 8 kHz, the scanner needs approximately 16,000 total conversions per second, split between the channels.

The `pin` argument is an ADC1 channel identifier, not a GPIO number. ADC attenuation/width setup is platform-specific and should be done before initialization.

Do not assume this backend works unchanged on ESP32-S2/S3/C3/C6 or other ESP variants. Their ADC/I2S hardware and driver APIs differ.

### Teensy

The Teensy backend uses the `ADC` library and its `AnalogBufferDMA` helper. The hardware ping-pong buffers are fixed-size implementation buffers; they are not the same as the configurable software ring.

The current proposed backend allocates ADC modules to streams. Whether two streams can run independently depends on the specific Teensy model and whether both selected pins are supported by their respective ADC modules. Confirm supported boards, pin mappings and API availability against the installed `pedvide/ADC` library version.

The software ring is filled when the code drains completed transfer buffers. Call read methods/`Drain()` often enough that the ping-pong capture does not cycle through multiple completions before the previous buffer has been collected. The previously supplied Teensy code has not been verified against a specific library release.

### RP2040 / RP2350

The Pico backend uses the Pico SDK ADC FIFO and DMA controller. The chips have one ADC peripheral; multiple `DMA` objects are streams in a shared round-robin scan, not independent simultaneous ADC converters. In the proposed backend the streams use a shared per-stream rate and the ADC's total conversion rate is the per-stream rate multiplied by the number of registered streams.

The GPIO passed to `Init()` must be connected to an ADC input on the exact board/chip package. RP2350 package variants expose different ADC-capable GPIOs, so do not assume every RP2350 board has the same pin mapping.

## 10. Important limits and gotchas

1. **A ring is not a queue of unread samples.** It is a rolling history. New samples overwrite old ones when full. `CopyLatest()` always selects recent history; it does not consume those samples or advance a read cursor.
2. **Reading does not remove samples.** Calling `CopyLatest(win, 64)` repeatedly can return overlapping windows if the ADC has not advanced by 64 samples.
3. **Choose enough ring capacity.** At 8 kHz, a 512-sample ring represents 64 ms of history. An 8-sample ring represents 1 ms. This is just the retained history duration, not a promise about scheduling latency.
4. **Do not request more samples than the ring can hold.** `CopyLatest(dst, n)` returns false if `n` exceeds the ring capacity.
5. **Check initialization and availability.** A failed `Init()` means there is no usable stream. `ReadLatest()` and `ReadMedian5()` use zero as their fallback, but zero can also be a valid ADC sample.
6. **Avoid multiple owners of the same ADC hardware.** Don't run another ADC/DMA library that reconfigures the same ADC, I2S ADC mode, or DMA channels while this backend is active.
7. **Backend thread-safety differs.** Use the stream from the intended task/core and avoid calling `End()` concurrently with reads or other operations.
8. **The code needs target builds.** This is a hardware-specific project. Compile each backend against its exact board package and library versions, then test sample order, sample rate, buffer overruns and behavior under load.

## 11. Quick API summary

| API | Purpose | Result |
|---|---|---|
| `DMA(ringSize, sampleRate)` | Create a stream with a ring and requested sample rate | Object |
| `Init(pin, adcIndex)` | Start sampling from an ADC input | `bool` success/failure |
| `End()` | Stop sampling and release backend resources | `void` |
| `Drain()` | Transfer pending hardware samples into the ring when applicable | `void` |
| `CopyLatest(dst, n)` | Copy newest `n` samples, oldest-to-newest | `bool` success/failure |
| `ReadLatest()` | Get newest sample | `uint16_t`, or zero if unavailable |
| `ReadMedian5()` | Get median of newest five samples | `uint16_t`, or zero if unavailable |
| `Available()` | Get number of samples currently stored | `size_t` |

## 12. Old API to new API

| Old `Max4466DMA` API | New `DMA` API |
|---|---|
| `Max4466DMA::Init(micChannel, midChannel)` | `micDma.Init(micChannel)` and `adcMidDma.Init(midChannel)` |
| `Max4466DMA::CopyLatestMic(win, n)` | `micDma.CopyLatest(win, n)` |
| `Max4466DMA::ReadMid()` | `adcMidDma.ReadMedian5()` |
| `Max4466DMA::ReadMedian5()` | `micDma.ReadMedian5()` |
| Internal `micRing` / `midRing` | Each `DMA` object owns its own ring |
| Internal `Drain()` | `micDma.Drain()` or `adcMidDma.Drain()`; reading also drains on polling backends |

The key idea: **one `DMA` object per ADC input stream; one software ring per object; hardware acquisition is handled by the selected platform backend.**
