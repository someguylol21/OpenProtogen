#include "Face/Content.hpp"
#include "Assets/Bitmaps.h"
#include "Assets/Faces.h"
#include "Assets/Yaris.h"
#include "Globals/Globals.hpp"

namespace Frames {
    static const Frame staticMouthFrame(Bitmaps::normalMouth0, 0, Bitmaps::normalMouth0Size, Bitmaps::normalMouth0Offset);

    static const Frame badassEyeFrame0(Bitmaps::badassEye0, Globals::Face::eyeOpenTime, Bitmaps::badassEyeSize, Bitmaps::badassEyeOffset);
    static const Frame badassEyeFrame1(Bitmaps::badassEye1, Globals::Face::eyeBetweenTime, Bitmaps::badassEyeSize, Bitmaps::badassEyeOffset);
    static const Frame badassEyeFrame2(Bitmaps::badassEye2, Globals::Face::eyeBetweenTime, Bitmaps::badassEyeSize, Bitmaps::badassEyeOffset);
    static const Frame badassEyeFrame3(Bitmaps::badassEye3, Globals::Face::eyeBetweenTime, Bitmaps::badassEyeSize, Bitmaps::badassEyeOffset);
    static const Frame badassEyeFrame4(Bitmaps::badassEye4, Globals::Face::eyeCloseTime, Bitmaps::badassEyeSize, Bitmaps::badassEyeOffset);

    static const Frame normalEyeFrame0(Bitmaps::happyEye0, Globals::Face::eyeOpenTime, Bitmaps::happyEye0Size, Bitmaps::happyEye0Offset);
    static const Frame normalEyeFrame1(Bitmaps::happyEye1, Globals::Face::eyeBetweenTime, Bitmaps::happyEye1Size, Bitmaps::happyEye1Offset);
    static const Frame normalEyeFrame2(Bitmaps::happyEye2, Globals::Face::eyeCloseTime, Bitmaps::happyEye2Size, Bitmaps::happyEye2Offset);

    const Frame blushFrame(Bitmaps::blush, 1000, Bitmaps::blushSize, Bitmaps::blushOffset);
    static const Frame noseFrame(Bitmaps::nose, 1000, Bitmaps::noseSize, Bitmaps::noseOffset);
    const Frame nose2Frame(Bitmaps::nose2, 1000, Bitmaps::nose2Size, Bitmaps::nose2Offset);

    static const uint32_t *yarisFrames[] = {yaris0, yaris1, yaris2, yaris3, yaris4, yaris5, yaris6, yaris7, yaris8, yaris9, yaris10, yaris11, yaris12, yaris13, nullptr};
    static const Frame weedFrame(weed, 1000, Vec2_int16(32, 32), Vec2_int16(16, 0), FrameDataType::INT32_COLORED, FrameDrawMode::DUPLICATE);
    static const Frame mrPenisFrame(mr_penis, 1000, Vec2_int16(64, 32), Vec2_int16(0, 0), FrameDataType::INT32_COLORED, FrameDrawMode::DUPLICATE);
    static const Frame steamHappyFrame(steamhappy, 1000, Vec2_int16(30, 32), Vec2_int16(17, 0), FrameDataType::INT32_COLORED, FrameDrawMode::FLIP);
}

namespace Segments {
    static AnimatedSegment yarisFace("Yaris", Frames::GenerateFrames(Frames::yarisFrames, FrameDrawMode::DUPLICATE, FrameDataType::INT32_COLORED, 31.74603174603175f, Vec2_int16(14, 0), Vec2_int16(36, 32)));
    static StaticSegment boykisserWeedFace("BoykisserWeed", Frames::weedFrame);
    static StaticSegment mrPenisCatFace("MrPenis", Frames::mrPenisFrame);
    static StaticSegment steamHappyFace("SteamHappy", Frames::steamHappyFrame);
    VariableMouthSegment mouth("VarMouth");
    AnimatedSegment badassEyeSegment("BadassEye", {Frames::badassEyeFrame0, Frames::badassEyeFrame1, Frames::badassEyeFrame2, Frames::badassEyeFrame3, Frames::badassEyeFrame4, Frames::badassEyeFrame3, Frames::badassEyeFrame2, Frames::badassEyeFrame1});
    AnimatedSegment normalEyeSegment("NormalEye", {Frames::normalEyeFrame0, Frames::normalEyeFrame1, Frames::normalEyeFrame2, Frames::normalEyeFrame1});
    AnimatedSegment *currentEyes = &normalEyeSegment;

    Segment *faces[] = {&Segments::yarisFace, &Segments::boykisserWeedFace, &Segments::mrPenisCatFace, &Segments::steamHappyFace};
    static_assert((sizeof(Segments::faces) / sizeof(Segments::faces[0])) == static_cast<size_t>(CustomFaces::CUSTOM_FACE_COUNT), "CUSTOM_FACE_COUNT doesnt match Segments::faces size!");
    std::string faceTextOverride = "";
    Segment *faceOverride = nullptr;
}
