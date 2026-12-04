#pragma once
#include "Face.hpp"
#include <math.h>
#include <string.h>

// Procedural wavy triangle-edge mouth, ported from disp-libs/audio-sampling/mic.py.
// Feed update(raw_loud) the raw mic deviation (Globals::Mic::mic_out); it runs the
// auto-ranging + noise gate + attack/release envelopes and rasterizes the wave
// into a 1-bit frame that DrawFrame renders like any other segment (FLIP mode,
// so the rainbow/lerp coloring and mirroring come for free).
namespace MouthCfg {
    // geometry (logical half-panel coords, y 0..31)
    constexpr int topLimit = 16;     // no mouth pixel above this row
    constexpr int middleGap = 0;     // logical px unlit at the seam
    constexpr float maxOpenness = 4; // wave amplitude limit, px
    constexpr float maxThickness = 8;
    constexpr float thickGain = 0.5;    // extra thickness at full loudness
    constexpr float thickOnOpen = 0.5; // extra thickness per px of openness
    constexpr float phaseSpeed = 6.0;   // max sweep, wave-cycles per second
    constexpr float idlePhase = 0.9;    // phase (0..1) the wave settles to when
                                         // not talking - tune for the resting pose
    constexpr float idleEase = 3.0;     // how fast it settles there (per second)
    constexpr float widthMin = 22, widthMax = 44;
    constexpr float zigAtFullWidth = 1.0, zigAtMinWidth = 6.0;

    // envelopes, "per 60fps frame" (rate-corrected in env_step)
    constexpr float attack = 0.7, release = 0.15;
    constexpr float widthAttack = 0.9, widthRelease = 0.35;

    // auto-range / noise gate (input scale = mic_out, ADC counts).
    // GATE_SPAN needs one on-device tune: print mic_out in silence and while
    // talking, set this between the two typical spans
    constexpr float floorRise = 0.003, floorFall = 0.30;
    constexpr float ceilRise = 0.30, ceilFall = 0.003;
    constexpr float gateSpan = 60;
}

// one attack/release auto-ranging normalizer (port of mic.py AutoRange)
struct AutoRange {
    float floor_ = 0, ceil_ = MouthCfg::gateSpan;

    static float EnvStep(float cur, float target, float k_rise, float k_fall, float dt) {
        float k = (target > cur) ? k_rise : k_fall;
        float a = 1.0f - powf(1.0f - k, dt * 60.0f); // same decay/s as at 60fps
        return cur + (target - cur) * a;
    }

    float operator()(float v, float dt) {
        floor_ = EnvStep(floor_, v, MouthCfg::floorRise, MouthCfg::floorFall, dt);
        ceil_ = EnvStep(ceil_, v, MouthCfg::ceilRise, MouthCfg::ceilFall, dt);
        float span = ceil_ - floor_;
        if (span < MouthCfg::gateSpan)
            return 0;
        float n = (v - floor_) / span;
        return n < 0 ? 0 : (n > 1 ? 1 : n);
    }
};

struct VariableMouthSegment : Segment {
  private:
    static constexpr int rows = 32 - MouthCfg::topLimit;
    static constexpr int stride = 8; // bytes per row, 64 px max
    uint8_t bitmap[rows * stride];
    Frame frame;

    float env_loud = 0, env_wloud = 0;
    float env_cent = 0.5f, env_wcent = 0.5f;
    AutoRange norm_loud, norm_cent;
    float phase = 0;
    float last_cent = 0;

    static float EnvStep(float cur, float target, float k_rise, float k_fall, float dt) {
        return AutoRange::EnvStep(cur, target, k_rise, k_fall, dt);
    }

    static float TriangleWave(float t) { // period 1, output -1..1
        t -= floorf(t);
        return 4.0f * fabsf(t - 0.5f) - 1.0f;
    }

  public:
    uint16_t loudness = 0;
    bool micOn = true;
    

    VariableMouthSegment(std::string name_in)
        : Segment(name_in),
          frame(bitmap, 0, Vector2Int(64, rows), Vector2Int(0, MouthCfg::topLimit),
                FrameDataType::INT8_BLACKWHITE_FLIPLSB, FrameDrawMode::FLIP) {}

    // raw_loud / raw_cent: audiofx::analyze() features (loudness, centroid Hz)
    const Frame& Update(float raw_loud, float raw_cent) {
        using namespace MouthCfg;
        
        static unsigned long lastFrametime = 0;
        unsigned long now = millis();
        float frametime = (now - lastFrametime) / 1000.0f;
        lastFrametime = now;
        last_cent = raw_cent;

            float loud = micOn ? norm_loud(raw_loud, frametime) : 0.0f;
        float cent = norm_cent(raw_cent, frametime);
        env_loud = EnvStep(env_loud, loud, attack, release, frametime);
        env_cent = EnvStep(env_cent, cent, attack, release, frametime);
        env_wloud = EnvStep(env_wloud, loud, widthAttack, widthRelease, frametime);
        env_wcent = EnvStep(env_wcent, cent, widthAttack, widthRelease, frametime);

        float openness = 1 + env_loud * 7;
        if (openness > maxOpenness)
            openness = maxOpenness;
        float baseY = 27 - env_cent * 2; // small pitch ride, stays near bottom
        // loudness widens; pitch up -> narrower, pitch down -> wider
        float width = widthMin + env_wloud * 16 + (1 - env_wcent) * 6;
        if (width > widthMax)
            width = widthMax;
        float thickness = 1 + env_loud * thickGain + openness * thickOnOpen;
        if (thickness > maxThickness)
            thickness = maxThickness;
        // narrower mouth -> more zigzags
        float wf = (width - widthMin) / (widthMax - widthMin);
        float zigzags = zigAtMinWidth - wf * (zigAtMinWidth - zigAtFullWidth);
        if (micOn && env_loud > 0.05f) {
            phase += env_loud * phaseSpeed * frametime;
            phase -= floorf(phase);
        } else {
            // not talking: settle to the configured resting pose, taking the
            // shortest way around the cycle instead of freezing at random
            float d = idlePhase - phase;
            d -= roundf(d); // wrap to -0.5..0.5
            float k = idleEase * frametime;
            phase += d * (k > 1 ? 1 : k);
            phase -= floorf(phase);
        }

        // keep the wave's swing on the panel (thickness clips at the bottom
        // edge instead of shoving the mouth upward)
        if (baseY > 31 - openness)
            baseY = 31 - openness;

        // rasterize, anchored at the seam (logical x=63) so width shrinks
        // from the outer ends toward the panel middle
        memset(bitmap, 0, sizeof(bitmap));
        int xStart = 64 - (int)lroundf(width);
        if (xStart < 0)
            xStart = 0;
        float span = (64 - xStart > 0) ? (64 - xStart) : 1;
        float halfThick = thickness / 2;
        for (int x = xStart; x < 64 - middleGap; x++) {
            float t = (63 - x) * zigzags / span + phase;
            float center = baseY + TriangleWave(t) * openness;
            int y0 = (int)lroundf(center - halfThick);
            int y1 = (int)lroundf(center + halfThick);
            if (y0 < topLimit)
                y0 = topLimit;
            if (y1 > 31)
                y1 = 31;
            for (int y = y0; y <= y1; y++) {
                int row = y - topLimit;
                bitmap[row * stride + x / 8] |= 0x80 >> (x % 8); // MSB-first
            }
        }
        return frame;
    }
    const Frame& Update() override { return Update(loudness, last_cent); }
};
