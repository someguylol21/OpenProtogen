#pragma once
#include "BaseStructs.hpp"
#include "esp32-hal.h"
#include <vector>

enum class FrameDrawMode {
    REGULAR,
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
    Vec2_int16 pos;
    Vec2_int16 size;
    const void *bitmap;
    Frame(const void *_bitmap,
          float _frameTime,
          Vec2_int16 _size,
          Vec2_int16 _pos,
          FrameDataType _type = FrameDataType::INT8_BLACKWHITE_FLIPLSB,
          FrameDrawMode _mode = FrameDrawMode::FLIP)
        : frameTime(_frameTime),
          bitmap(_bitmap),
          pos(_pos),
          size(_size),
          type(_type),
          mode(_mode) {}
};

struct Segment {
  protected:
    const char* name;

  public:
    Segment(const char* _name) : name(_name) {}
    virtual ~Segment() = default;
    virtual const Frame &Update() = 0;
    const char* GetName() { return name; }
};

struct AnimatedSegment : Segment {
  private:
    std::vector<Frame> bitmaps;
    unsigned long index = 0;
    unsigned long startTime = 0;
    bool wasPaused = false;

  public:
    bool paused = false;
    AnimatedSegment(const char* _name, std::vector<Frame> _bitmaps) : Segment(_name), bitmaps(_bitmaps), startTime(millis()) {}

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
    Frame frame;
    StaticSegment(const char* _name, Frame _frame) : Segment(_name), frame(_frame) {}
    const Frame &Update() override {
        return frame;
    }
};