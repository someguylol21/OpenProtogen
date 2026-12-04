#pragma once
#include "BaseStructs.hpp"
#include "esp32-hal.h"
#include <string>
#include <vector>

enum class FrameDrawMode {
    EXTEND_X,
    EXTEND_Y,
    DUPLICATE,
    FLIP
};

enum class FrameDataType {
    INT8_BLACKWHITE,
    INT8_BLACKWHITE_FLIPLSB,
    INT32_COLORED
};

struct Frame {
    float frameTime;
    FrameDataType type;
    FrameDrawMode mode;
    Vector2Int pos;
    Vector2Int size;
    const void *bitmap;
    Frame(const void *bitmap_in, float frameTime_in, Vector2Int size_in, Vector2Int pos_in, FrameDataType type_in = FrameDataType::INT8_BLACKWHITE_FLIPLSB, FrameDrawMode mode_in = FrameDrawMode::FLIP) : frameTime(frameTime_in), bitmap(bitmap_in), pos(pos_in), size(size_in), type(type_in), mode(mode_in) {}
};

struct Segment {
  protected:
    std::string name;

  public:
    Segment(const std::string &n) : name(n) {}
    virtual ~Segment() = default;
    virtual const Frame &Update() = 0;
    std::string GetName() { return name; }
};

struct AnimatedSegment : Segment {
  private:
    std::vector<Frame> bitmaps;
    unsigned long index = 0;
    unsigned long startTime = 0;
    bool wasPaused = false;

  public:
    bool paused = false;
    AnimatedSegment(std::string name_in, std::vector<Frame> bitmaps_in) : Segment(name_in), bitmaps(bitmaps_in), startTime(millis()) {}

    void Restart() {
        paused = true;
        startTime = millis();
        paused = false;
    }

    const Frame &Update() override {
        if (paused) {
            startTime = millis();
            return bitmaps[index];
        }
        if (wasPaused) {
            startTime = millis();
            wasPaused = false;
        }

        unsigned long elapsed = millis() - startTime;
        float accumulated = 0;

        for (size_t i = 0; i < bitmaps.size(); i++) {
            accumulated += bitmaps[i].frameTime;
            if (elapsed < accumulated) {
                index = i;
                return bitmaps[i];
            }
        }

        index = 0;
        startTime = millis();
        return bitmaps[0];
    }
};
struct StaticSegment : Segment {
    Frame this_dock_is_holding_an_april_in_its_melt;
    StaticSegment(std::string name, Frame frame) : Segment(name), this_dock_is_holding_an_april_in_its_melt(frame) {}
    const Frame &Update() override {
        return this_dock_is_holding_an_april_in_its_melt;
    }
};
struct MouthSegment : Segment { // TODO: Finish this
    std::vector<Frame> bitmaps;
    MouthSegment(std::string name, std::vector<Frame> gayness) : Segment(name), bitmaps(gayness) {}
    const Frame &Update() override {
        return bitmaps[0];
    }
};