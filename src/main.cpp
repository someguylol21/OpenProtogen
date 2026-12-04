#include "Arduino.h"
#include "Assets/Bitmaps.h"
#include "Assets/Faces.h"
#include "Assets/Yaris.h"
#include "Config/Config.hpp"
#include "Face/Face.hpp"
#include "Face/VariableMouth.hpp"
#include "Globals/Globals.hpp"
#include "Hardware/Display/Display.hpp"
#include "Hardware/Display/Hub75.hpp"
#include "Hardware/Microphone/Microphone.hpp"
#include "Helper.hpp"
#include "NimBLELocalValueAttribute.h"
#include "Task.hpp"
#include <Adafruit_SSD1306.h>
#include <NimBLEDevice.h>

enum class CommandID {
    CMD_BRIGHTNESS,
    CMD_FAN_DUTY,
    CMD_DISABLE_BOOPING,
    CMD_FACE_CUSTOM,
    CMD_FACE_EXPR,
    CMD_FACE_TEXT,
    CMD_MIN_MIC,
    CMD_MIC_DISABLE,
    CMD_MIC_LOUD_OFFSET,
    CMD_SET_FACE_LERP_COL,
    CMD_COUNT
};
enum class CustomFaces { // to add custom faces also add them to Segments::customFacesArray
    YARIS_FACE,
    BOYKISSER_WEED_FACE,
    MR_PENIS_FACE,
    STEAM_HAPPY_FACE,
    CUSTOM_FACE_COUNT
};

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

    static const Frame blushFrame(Bitmaps::blush, 1000, Bitmaps::blushSize, Bitmaps::blushOffset);
    static const Frame noseFrame(Bitmaps::nose, 1000, Bitmaps::noseSize, Bitmaps::noseOffset);
    static const Frame nose2Frame(Bitmaps::nose2, 1000, Bitmaps::nose2Size, Bitmaps::nose2Offset);

    static const uint32_t *yarisFrames[] = {yaris0, yaris1, yaris2, yaris3, yaris4, yaris5, yaris6, yaris7, yaris8, yaris9, yaris10, yaris11, yaris12, yaris13, nullptr};
    static const Frame weedFrame(weed, 1000, Vector2Int(32, 32), Vector2Int(16, 0), FrameDataType::INT32_COLORED, FrameDrawMode::DUPLICATE);
    static const Frame mrPenisFrame(mr_penis, 1000, Vector2Int(64, 32), Vector2Int(0, 0), FrameDataType::INT32_COLORED, FrameDrawMode::DUPLICATE);
    static const Frame steamHappyFrame(steamhappy, 1000, Vector2Int(30, 32), Vector2Int(17, 0), FrameDataType::INT32_COLORED, FrameDrawMode::FLIP);

    std::vector<Frame> GenerateFrames(const uint32_t **frames, FrameDrawMode mode, FrameDataType type, float frameTime, Vector2Int pos, Vector2Int size) {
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
    AnimatedSegment yarisFace("Yaris Anim", Frames::GenerateFrames(Frames::yarisFrames, FrameDrawMode::DUPLICATE, FrameDataType::INT32_COLORED, 31.74603174603175f, Vector2Int(14, 0), Vector2Int(36, 32)));
    StaticSegment boykisserWeedFace("Boykisser Weed", Frames::weedFrame);
    StaticSegment mrPenisCatFace("Mr. Penis", Frames::mrPenisFrame);
    StaticSegment steamHappyFace("SteamHappy :3", Frames::steamHappyFrame);
    VariableMouthSegment mouth("VarMouth");
    AnimatedSegment badassEyeSegment("Eye", {Frames::badassEyeFrame0, Frames::badassEyeFrame1, Frames::badassEyeFrame2, Frames::badassEyeFrame3, Frames::badassEyeFrame4, Frames::badassEyeFrame3, Frames::badassEyeFrame2, Frames::badassEyeFrame1});
    AnimatedSegment normalEyeSegment("Eye Happy", {Frames::normalEyeFrame0, Frames::normalEyeFrame1, Frames::normalEyeFrame2, Frames::normalEyeFrame1});
    AnimatedSegment *currentEyes = &normalEyeSegment;

    Segment *faces[] = {nullptr, &Segments::yarisFace, &Segments::boykisserWeedFace, &Segments::mrPenisCatFace, &Segments::steamHappyFace};
    std::string faceTextOverride = "";
    Segment *faceOverride = nullptr;
}

void DisplayTask(void *) {
    TickType_t lastWake = xTaskGetTickCount();
#ifdef DEBUG_MODE
    int64_t lastFrameTime = esp_timer_get_time();
    int64_t frameTimeTotal = 0;
    uint8_t frameCount = 0;
    uint16_t currentFPS = 0;
#endif
    if (!Display::current.Init()) {
        Serial.println("Display init failed");
        Serial.flush();
        abort();
    }
    while (true) {
#if OLED_TYPE != 0
        xSemaphoreTake(Display::previewMutex, portMAX_DELAY);
        memset(Display::facePreview, 0, sizeof(Display::facePreview));
#endif
        Display::current.PreDraw();

        if (Segments::faceOverride != nullptr) {
            const Frame &frame = Segments::faceOverride->Update();
            Display::current.DrawFrame(frame);
        } else if (Segments::faceTextOverride != "") {
            Display::current.gfxObject->setCursor(0, 5);
            Display::current.gfxObject->print(Segments::faceTextOverride.c_str());
        } else {
#if MICROPHONE_TYPE != 0
            Segments::mouth.micOn = Microphone::enabled;
            Segments::mouth.loudness = Microphone::current.GetLoudness();
#else
            Segments::mouth.micOn = false;
#endif
            // Copies so we can modify pos
            Frame nose = Frames::nose2Frame;
            Frame mouth = Segments::mouth.Update();
            Frame eyes = Segments::currentEyes->Update();
#if BOOPSENSOR_TYPE != 0 // I'm so sorry but I used AI for this, idfk how to do recoils
            constexpr float boopSpeed = 1.0f;
            constexpr float boopLength = 4.0f;

            Frame blush = Frames::blushFrame;
            static bool wasBooped = false;
            static bool boopAnimating = false;
            static int boopDir = 1;
            static uint32_t boopAnimStart = millis();
            static float boopOffset = 0;
            static float boopVelocity = 0;
            static float boopTarget = 0;
            bool booped = Globals::BoopSensor::booped;

            if (booped != wasBooped) {
                boopDir = booped ? 1 : -1;
                boopTarget = boopDir * boopLength;
                boopAnimating = true;
                wasBooped = booped;
            }
            if (boopAnimating) {
                uint32_t now = millis();
                float dt = (now - boopAnimStart) / 1000.0f;
                boopAnimStart = now;

                if (dt > 0.05f)
                    dt = 0.05f;

                float omega = 12.0f * boopSpeed;

                float acceleration =
                    (boopTarget - boopOffset) * omega * omega -
                    1.5f * omega * boopVelocity;

                boopVelocity += acceleration * dt;
                boopOffset += boopVelocity * dt;

                if (boopTarget == boopDir * boopLength &&
                    boopDir * boopOffset >= boopLength) {
                    boopTarget = 0;
                } else if (fabsf(boopTarget - boopOffset) < 0.02f &&
                           fabsf(boopVelocity) < 0.1f) {
                    boopOffset = boopTarget;
                    boopVelocity = 0;
                    boopAnimating = false;
                }
            }

            int offset = (int)roundf(boopOffset);

            blush.pos.x += offset;
            nose.pos.x += offset;
            mouth.pos.x += offset;
            eyes.pos.x += offset;

            if (booped)
                Display::current.DrawFrame(blush);
#endif
            Display::current.DrawFrame(nose);
            Display::current.DrawFrame(mouth);
            Display::current.DrawFrame(eyes);
        }

#ifdef DEBUG_MODE
        Display::current.gfxObject->setCursor(0, 5);
        Display::current.gfxObject->print(std::to_string(currentFPS).c_str());
#endif

        Display::current.PostDraw();
#if OLED_TYPE != 0
        xSemaphoreGive(Display::previewMutex);
#endif

#ifdef DEBUG_MODE
        int64_t now = esp_timer_get_time();
        frameTimeTotal += now - lastFrameTime;
        lastFrameTime = now;
        if (++frameCount >= 5) {
            currentFPS = 5000000 / frameTimeTotal;

            frameTimeTotal = 0;
            frameCount = 0;
        }
#endif

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(1000 / Config::Display::fps));
    }
}
void GeneralTask(void *) {
    TickType_t lastWake = xTaskGetTickCount();
    while (true) {
#ifdef USE_FAN
        ledcWrite(0, (255 - Globals::Fan::speed.load()));
#endif
        Globals::Face::lerpOffset += 4;
#if BOOPSENSOR_TYPE != 0
        Globals::BoopSensor::booped = (Globals::BoopSensor::enabled && digitalRead(Config::BoopSensor::pin) == HIGH) ? true : false;
#endif

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(1000 / Globals::General::fps));
    }
}

// Unsure whenever NimBLE is supported on other platforms, please open an issue if this doesn't work
#ifdef USE_BLUETOOTH
namespace Bluetooth {
    bool connected = false;
    const std::string serviceUuid = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
    const std::string charRxUuid = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
    const std::string charTxUuid = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";
    NimBLECharacteristic *rxCharacteristic;
    NimBLECharacteristic *txCharacteristic;
    std::string cmdBuff;
    std::string ProcessCmd(std::string &cmdBuff) {
        std::string output{};
        Helper::Trim(Bluetooth::cmdBuff);
        size_t spaceIndex = Bluetooth::cmdBuff.find(' ');
        int cmd;
        std::string payload;

        if (spaceIndex == std::string::npos) {
            cmd = Helper::ToInt(Bluetooth::cmdBuff);
            payload = "";
        } else {
            cmd = Helper::ToInt(Bluetooth::cmdBuff.substr(0, spaceIndex));
            payload = Bluetooth::cmdBuff.substr(spaceIndex + 1);
        }

        switch ((CommandID)cmd) {

        case CommandID::CMD_BRIGHTNESS: {
            if (payload.length() > 0) {
                uint8_t val = Helper::ToInt(payload);
                Display::current.SetBrightness(val);
            } else {
                output = "CMD_BRIGHTNESS requires a value!";
            }
            break;
        }

#ifdef USE_FAN
        case CommandID::CMD_FAN_DUTY: {

            Globals::Fan::speed = Helper::ToInt(payload);

            break;
        }
        case CommandID::CMD_MIN_MIC: {
            Microphone::minMic = Helper::ToInt(payload);
            output = "min_mic = " + payload;
            break;
        }
#else
        case CommandID::CMD_FAN_DUTY: {
            output = "WARNING: Command Failed, USE_FAN is not defined";
            break;
        }

        case CommandID::CMD_MIN_MIC: {
            output = "WARNING: Command Failed, USE_FAN is not defined";
            break;
        }
#endif

#if BOOPSENSOR_TYPE != 0
        case CommandID::CMD_DISABLE_BOOPING: {
            int val = Helper::ToInt(payload);
            if (val == 2)
                Globals::BoopSensor::enabled = !Globals::BoopSensor::enabled;
            else
                Globals::BoopSensor::enabled = !val;
            if (!Globals::BoopSensor::enabled)
                output = "Booping Disabled!";
            else
                output = "Booping Enabled!";
            break;
        }
#else
        case CommandID::CMD_DISABLE_BOOPING: {
            output = "WARNING: Command Failed, USE_BOOP_SENSOR is not defined";
            break;
        }
#endif

        case CommandID::CMD_SET_FACE_LERP_COL: {
            int args[4] = {0, 0, 0, 0};
            sscanf(payload.c_str(), "%d %d %d %d", &args[0], &args[1], &args[2], &args[3]);
            bool secondaryCol = args[0];
            RGB *targetColChange;
            if (secondaryCol)
                targetColChange = &Globals::Face::lerpCol2;
            else
                targetColChange = &Globals::Face::lerpCol1;
            targetColChange->r = args[1];
            targetColChange->g = args[2];
            targetColChange->b = args[3];
            break;
        }

#if MICROPHONE_TYPE != 0
        case CommandID::CMD_MIC_DISABLE: {
            int val = Helper::ToInt(payload);
            if (val == 2)
                Microphone::enabled = !Microphone::enabled;
            else
                Microphone::enabled = !val;
            if (!Microphone::enabled)
                output = "Mic Disabled!";
            else
                output = "Mic Enabled!";
            break;
        }
#else
        case CommandID::CMD_MIC_DISABLE: {
            output = "WARNING: Command Failed, USE_MIC is not defined";
            break;
        }
#endif

        case CommandID::CMD_FACE_TEXT: {
            Segments::faceTextOverride = payload;
            Segments::faceOverride = nullptr;
            break;
        }

        case CommandID::CMD_FACE_CUSTOM: {
            int i = Helper::ToInt(payload);
            Segment *targetFace = (i >= 0 && i < (int)CustomFaces::CUSTOM_FACE_COUNT) ? Segments::faces[i] : nullptr;
            Segments::faceTextOverride = "";
            Segments::faceOverride = targetFace;
            break;
        }

        case CommandID::CMD_FACE_EXPR: {
            Segments::faceTextOverride = "";
            Segments::faceOverride = nullptr;
            int v = Helper::ToInt(payload);
            switch (v) {
            case 0: {
                Segments::currentEyes = &Segments::normalEyeSegment;
                break;
            }
            case 1: {
                Segments::currentEyes = &Segments::badassEyeSegment;
                break;
            }
            default: {
                break;
            }
            }
            // output = "cur face expr: " + std::string(currentFaceExpr);
            break;
        }

        default: {
            output = "Unknown Command";
            break;
        }
        }
        return output;
    }
    class ServerCallbacks : public NimBLEServerCallbacks {
        void onConnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo) override {
            Serial.println("BLE client connected");
            Bluetooth::connected = true;
            NimBLEDevice::stopAdvertising();
        }

        void onDisconnect(NimBLEServer *pServer,
                          NimBLEConnInfo &connInfo,
                          int reason) override {
            Serial.println("BLE client disconnected");
            NimBLEDevice::startAdvertising();
            Bluetooth::connected = false;
        }
    };
    class WriteCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            auto value = pCharacteristic->getValue();
            Serial.print("Recv: ");
            Serial.println(value);
            Bluetooth::cmdBuff += std::string(value.c_str(), value.length());
            if (Bluetooth::cmdBuff.find(";") != std::string::npos) {
                Bluetooth::cmdBuff.replace(Bluetooth::cmdBuff.find(";"), 1, "");
                std::string output = ProcessCmd(Bluetooth::cmdBuff);
                if (!output.empty()) {
                    Bluetooth::txCharacteristic->setValue(output);
                    Bluetooth::txCharacteristic->notify();
                }
                Bluetooth::cmdBuff = "";
            }
        }
    };
    void SetupBLE(std::string deviceName) {
        NimBLEDevice::init(deviceName);
        NimBLEDevice::setMTU(517);
        NimBLEServer *pServer = NimBLEDevice::createServer();
        pServer->setCallbacks(new ServerCallbacks());
        NimBLEService *pService = pServer->createService(Bluetooth::serviceUuid);
        Bluetooth::rxCharacteristic = pService->createCharacteristic(Bluetooth::charRxUuid, NIMBLE_PROPERTY::WRITE);
        Bluetooth::rxCharacteristic->setCallbacks(new WriteCallback());
        Bluetooth::txCharacteristic = pService->createCharacteristic(Bluetooth::charTxUuid, NIMBLE_PROPERTY::NOTIFY);
        NimBLEAdvertising *pAdvertising = NimBLEDevice::getAdvertising();
        pServer->start();
        pAdvertising->setName(deviceName);
        pAdvertising->addServiceUUID(Bluetooth::serviceUuid);
        pAdvertising->start();
    }
}
// NOLINTBEGIN
#if 0 // experimental
namespace bluetooth_butbetter {
    bool connected = false;

#define BLE_CHAR_GEN(name, callback)       \
    name = pService->createCharacteristic( \
        name##UUID,                        \
        NIMBLE_PROPERTY::READ |            \
            NIMBLE_PROPERTY::WRITE |       \
            NIMBLE_PROPERTY::WRITE_NR |    \
            NIMBLE_PROPERTY::NOTIFY);      \
    static callback name##Callbacks;       \
    name->setCallbacks(&name##Callbacks);

    const char *SERVICE_UUID = "eaef979b-fbb8-45f6-95d1-63bccd9e4f57";
    const char *brightnessCharUUID = "97bd3274-0280-401c-af43-29c34b5e9dc9";        // 0-255
    const char *fanSpeedCharUUID = "ada90cf3-fcd1-40dc-a16b-be6cd98a83a4";          // 0-255
    const char *boopingEnabledCharUUID = "71acc24e-d9ca-44bb-be50-0b7f5341b9bf";    // false, true
    const char *currentFaceCharUUID = "7c0970c9-f50e-4e3f-9d99-763da60a5fce";       // 0-default, 1 and up-customFaces
    const char *currentExpressionCharUUID = "4b03052a-c2c8-462a-b1da-21179bfd7f10"; // 0-badass, 1-happy
    const char *faceTextCharUUID = "7e9b1347-5950-4d7f-8947-409d64d1e19d";
    const char *minMicCharUUID = "8f369d5c-a126-4be7-90b9-5766de5d7783";
    const char *micEnabledCharUUID = "a0becf13-6eb0-4b22-a47d-d748c7878f53";
    const char *lerpCol1CharUUID = "b4fd717c-8ca1-462d-92ca-59243e16f109";
    const char *lerpCol2CharUUID = "b720d209-d349-46ad-9f00-a5b15a334b20";

    NimBLECharacteristic *brightnessChar;
    NimBLECharacteristic *fanSpeedChar;
    NimBLECharacteristic *boopingEnabledChar;
    NimBLECharacteristic *currentFaceChar;
    NimBLECharacteristic *currentExpressionChar;
    NimBLECharacteristic *faceTextChar;
    NimBLECharacteristic *minMicChar;
    NimBLECharacteristic *micEnabledChar;
    NimBLECharacteristic *lerpCol1Char;
    NimBLECharacteristic *lerpCol2Char;
    static bool readByte(NimBLECharacteristic *pCharacteristic, uint8_t &out) {
        auto value = pCharacteristic->getValue();

        if (value.size() != sizeof(uint8_t))
            return false;

        out = value[0];
        return true;
    }

    static void setByteAndNotify(NimBLECharacteristic *pCharacteristic, uint8_t value) {
        pCharacteristic->setValue(value);
        pCharacteristic->notify();
    }

    class BrightnessCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            uint8_t value;

            if (!readByte(pCharacteristic, value)) {
                setByteAndNotify(pCharacteristic, Display::current.GetBrightness());
                return;
            }
            Display::current.SetBrightness(value);
        }
    };

#ifdef USE_FAN
    class FanSpeedCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            uint8_t value;

            if (!readByte(pCharacteristic, value)) {
                setByteAndNotify(pCharacteristic, Globals::Fan::duty.load());
                return;
            }

            Globals::Fan::duty = value;
        }
    };
#endif

#if BOOPSENSOR_TYPE != 0
    class BoopingCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            uint8_t value;

            if (!readByte(pCharacteristic, value)) {
                setByteAndNotify(pCharacteristic, Globals::BoopSensor::enabled.load());
                return;
            }

            if (value > 1) {
                value = 1;
                setByteAndNotify(pCharacteristic, value);
            }

            Globals::BoopSensor::enabled = value != 0;
        }
    };
#endif

    class CurrentFaceCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            uint8_t value;

            if (!readByte(pCharacteristic, value) ||
                value > (int)CustomFaces::CUSTOM_FACE_COUNT) {

                value = 0;
                setByteAndNotify(pCharacteristic, value);
            }

            if (value == 0) {
                Segments::faceOverride = nullptr;
            } else {
                Segments::faceOverride = Segments::faces[value - 1];
            }

            Segments::faceTextOverride = "";
        }
    };

    class CurrentExpressionCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            uint8_t value;

            if (!readByte(pCharacteristic, value) || value > 1) {
                value = 0;
                setByteAndNotify(pCharacteristic, value);
            }

            if (value == 0) {
                Segments::currentEyes = &Segments::badassEyeSegment;
            } else {
                Segments::currentEyes = &Segments::normalEyeSegment;
            }
        }
    };

    class FaceTextCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            auto value = pCharacteristic->getValue();

            Segments::faceTextOverride.assign(
                reinterpret_cast<const char *>(value.data()),
                value.size());

            Segments::faceOverride = nullptr;
        }
    };

#if MICROPHONE_TYPE != 0
    class MinMicCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            auto value = pCharacteristic->getValue();

            if (value.size() != sizeof(uint16_t)) {
                pCharacteristic->setValue(Microphone::min_mic);
                pCharacteristic->notify();
                return;
            }

            uint16_t minMic =
                static_cast<uint16_t>(value[0]) |
                (static_cast<uint16_t>(value[1]) << 8);

            Microphone::min_mic = minMic;
        }
    };

    class MicEnabledCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            uint8_t value;

            if (!readByte(pCharacteristic, value)) {
                setByteAndNotify(pCharacteristic, Microphone::enabled);
                return;
            }

            if (value > 1) {
                value = 1;
                setByteAndNotify(pCharacteristic, value);
            }

            Microphone::enabled = value != 0;
        }
    };
#endif

    template <bool Secondary>
    class LerpColorCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            RGB &color = Secondary
                             ? Globals::Face::lerpCol2
                             : Globals::Face::lerpCol1;

            auto value = pCharacteristic->getValue();

            if (value.size() != 3) {
                const uint8_t data[] = {color.r, color.g, color.b};

                pCharacteristic->setValue(data, sizeof(data));
                pCharacteristic->notify();
                return;
            }

            color.r = value[0];
            color.g = value[1];
            color.b = value[2];
        }
    };
    using LerpCol1Callback = LerpColorCallback<false>;
    using LerpCol2Callback = LerpColorCallback<true>;

    class ServerCallbacks : public NimBLEServerCallbacks {
        void onConnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo) override {
            Serial.println("BLE client connected");

            connected = true;
            NimBLEDevice::stopAdvertising();
        }

        void onDisconnect(
            NimBLEServer *pServer,
            NimBLEConnInfo &connInfo,
            int reason) override {
            Serial.println("BLE client disconnected");

            connected = pServer->getConnectedCount() > 0;

            NimBLEDevice::startAdvertising();
        }
    };

    void SetupBLE(std::string deviceName) {
        NimBLEDevice::init(deviceName);
        NimBLEDevice::setMTU(517);

        NimBLEServer *pServer = NimBLEDevice::createServer();
        pServer->setCallbacks(new ServerCallbacks());

        NimBLEService *pService = pServer->createService(SERVICE_UUID);

        BLE_CHAR_GEN(brightnessChar, BrightnessCallback)

#ifdef USE_FAN
        BLE_CHAR_GEN(fanSpeedChar, FanSpeedCallback)
#endif

#if BOOPSENSOR_TYPE != 0
        BLE_CHAR_GEN(boopingEnabledChar, BoopingCallback)
#endif

        BLE_CHAR_GEN(currentFaceChar, CurrentFaceCallback)
        BLE_CHAR_GEN(currentExpressionChar, CurrentExpressionCallback)
        BLE_CHAR_GEN(faceTextChar, FaceTextCallback)

#if MICROPHONE_TYPE != 0
        BLE_CHAR_GEN(minMicChar, MinMicCallback)
        BLE_CHAR_GEN(micEnabledChar, MicEnabledCallback)
#endif

        BLE_CHAR_GEN(lerpCol1Char, LerpCol1Callback)
        BLE_CHAR_GEN(lerpCol2Char, LerpCol2Callback)

        // Initialize characteristic values.

        brightnessChar->setValue(Display::current.GetBrightness());

#ifdef USE_FAN
        fanSpeedChar->setValue(Globals::Fan::duty.load());
#endif

#if BOOPSENSOR_TYPE != 0
        boopingEnabledChar->setValue(
            static_cast<uint8_t>(Globals::BoopSensor::enabled.load()));
#endif

        currentFaceChar->setValue(static_cast<uint8_t>(0));
        currentExpressionChar->setValue(static_cast<uint8_t>(0));

        faceTextChar->setValue(Segments::faceTextOverride);

#if MICROPHONE_TYPE != 0
        minMicChar->setValue(Microphone::min_mic);

        micEnabledChar->setValue(
            static_cast<uint8_t>(Microphone::enabled));
#endif

        const uint8_t col1[] = {
            Globals::Face::lerpCol1.r,
            Globals::Face::lerpCol1.g,
            Globals::Face::lerpCol1.b};

        const uint8_t col2[] = {
            Globals::Face::lerpCol2.r,
            Globals::Face::lerpCol2.g,
            Globals::Face::lerpCol2.b};

        lerpCol1Char->setValue(col1, sizeof(col1));
        lerpCol2Char->setValue(col2, sizeof(col2));

        // Register the GATT service before advertising.

        pServer->start();

        NimBLEAdvertising *pAdvertising = NimBLEDevice::getAdvertising();

        pAdvertising->setName(deviceName);
        pAdvertising->addServiceUUID(SERVICE_UUID);
        pAdvertising->start();
    }
}
#endif
// NOLINTEND
#endif

#if MICROPHONE_TYPE != 0
void MicTask(void *) {
    TickType_t lastWake = xTaskGetTickCount();
    while (true) {
        Microphone::current.Update();
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(16));
    }
}
#endif

#ifdef DEBUG_MODE
void DebugTask(void *) {
    TickType_t lastWake = xTaskGetTickCount();
    while (true) {
        Serial.printf("MIC    : %d\r\n", Microphone::current.GetLoudness());

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(350));
    }
}
#endif

#if OLED_TYPE != 0
void OledTask(void *) {
    TickType_t lastWake = xTaskGetTickCount();
    if (!Display::oled.Init()) {
        Serial.println("Oled init failed, but we won't abort because it ain't critical");
        vTaskDelete(nullptr);
    }
    while (true) {
        Display::oled.PreDraw();

        xSemaphoreTake(Display::previewMutex, portMAX_DELAY);
        Display::oled.gfxObject->drawBitmap(0, 31, (const uint8_t *)Display::facePreview, 128, 32, WHITE);
        xSemaphoreGive(Display::previewMutex);

        static const unsigned char PROGMEM imageBluetoothBits[] = {0x01, 0x00, 0x02, 0x80, 0x02, 0x40, 0x22, 0x20, 0x12, 0x20, 0x0a, 0x40, 0x06, 0x80, 0x03, 0x00, 0x06, 0x80, 0x0a, 0x40, 0x12, 0x20, 0x22, 0x20, 0x02, 0x40, 0x02, 0x80, 0x01, 0x00, 0x00, 0x00};
        static const unsigned char PROGMEM imageBluetoothNotConnectedBits[] = {0x02, 0x00, 0x83, 0x00, 0x42, 0x80, 0x22, 0x40, 0x12, 0x20, 0x08, 0x20, 0x04, 0x40, 0x02, 0x00, 0x05, 0x00, 0x0a, 0x80, 0x12, 0x40, 0x22, 0x20, 0x02, 0x50, 0x02, 0x88, 0x01, 0x04, 0x00, 0x00};

        Display::oled.gfxObject->setTextColor(WHITE);

        if (!Segments::faceTextOverride.empty()) {
            Display::oled.gfxObject->setCursor(0, 0);
            Display::oled.gfxObject->println("Text Override Mode");
            Display::oled.gfxObject->printf("BP:%d MIC:%d\n", Globals::BoopSensor::booped.load(), Microphone::current.GetLoudness());
            Display::oled.gfxObject->setCursor(0, 20);
            Display::oled.gfxObject->println(Segments::faceTextOverride.c_str());
        } else if (Segments::faceOverride != nullptr) {
            Display::oled.gfxObject->setCursor(0, 0);
            Display::oled.gfxObject->println("Face Override Mode");
            Display::oled.gfxObject->printf("BP:%d MIC:%d\n", Globals::BoopSensor::booped.load(), Microphone::current.GetLoudness());
            Display::oled.gfxObject->setCursor(0, 20);
            Display::oled.gfxObject->println(("Face:" + Segments::faceOverride->GetName()).c_str());
        } else {
            Display::oled.gfxObject->setCursor(0, 0);
            Display::oled.gfxObject->println("Regular Face Mode");
            Display::oled.gfxObject->printf("BP:%d MIC:%d\n", Globals::BoopSensor::booped.load(), Microphone::current.GetLoudness());
        }
#ifdef USE_BLUETOOTH
        if (!Bluetooth::connected)
            Display::oled.gfxObject->drawBitmap(114, 0, imageBluetoothNotConnectedBits, 14, 16, WHITE);
        else
            Display::oled.gfxObject->drawBitmap(114, 0, imageBluetoothBits, 14, 16, WHITE);
#endif

        Display::oled.PostDraw();

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(1000 / Config::Oled::fps));
    }
}
#endif

void setup() {
    Serial.begin(115200);
    Serial.println("i hate you putty");
#if OLED_TYPE != 0
    Display::previewMutex = xSemaphoreCreateMutex();
#endif

#ifdef DEBUG_MODE
    CreateThread("debug", DebugTask, 1);
#endif

#if BOOPSENSOR_TYPE != 0
    pinMode(Config::BoopSensor::pin, INPUT);
#endif

#ifdef USE_FAN
    ledcSetup(0, Config::Fan::freq, Config::Fan::res);
    ledcAttachPin(Config::Fan::pin, 0);
#endif

#if MICROPHONE_TYPE != 0
    //if (Microphone::current.Init()) {
    //    CreateThread("mic", MicTask, 2, 0);
    //} else {
        Microphone::enabled = false;
   // }
#endif

#ifdef USE_BLUETOOTH
#ifdef PROTOGEN_NAME
    Bluetooth::SetupBLE("OpenProtogen-" PROTOGEN_NAME);
#else
#error "PROTOGEN_NAME not defined! Please give him a name."
#endif
#endif

    CreateThread("display", DisplayTask, 5, 0);
#if OLED_TYPE != 0
    CreateThread("oled", OledTask, 1, 0);
#endif

    CreateThread("general", GeneralTask, 1, 0);

    vTaskDelete(nullptr); // stops the zero delay void loop() {} that i fucking hate
}

void loop() {}