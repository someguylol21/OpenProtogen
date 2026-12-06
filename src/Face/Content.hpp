#pragma once
#include "Face/Face.hpp"
#include "Face/VariableMouth.hpp"
#include <string>
#include <vector>

namespace Frames {
    extern const Frame nose2Frame;
    extern const Frame blushFrame;

    inline std::vector<Frame> GenerateFrames(const uint32_t **frames, FrameDrawMode mode, FrameDataType type, float frameTime, Vector2Int pos, Vector2Int size) {
        std::vector<Frame> out;
        unsigned long i = 0;
        while (true) {
            if (frames[i] == nullptr)
                break;
            out.push_back(Frame(frames[i], frameTime, size, pos, type, mode));
            i++;
        }
        return out;
    }
}

namespace Segments {
    extern VariableMouthSegment mouth;
    extern AnimatedSegment badassEyeSegment;
    extern AnimatedSegment normalEyeSegment;
    extern AnimatedSegment *currentEyes;
    extern Segment *faces[];
    extern std::string faceTextOverride;
    extern Segment *faceOverride;
}
