#include "Config/Config.hpp"
#include "NimBLECharacteristic.h"
#include "NimBLEDevice.h"
#include "NimBLELocalValueAttribute.h"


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

// Unsure whenever NimBLE is supported on other platforms, please open an issue if this doesn't work
#ifdef USE_BLUETOOTH
namespace Bluetooth {
    extern bool connected;
    class ServerCallbacks : public NimBLEServerCallbacks {
        void onConnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo) override;

        void onDisconnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo, int reason) override;
    };
    class WriteCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override;
    };
    std::string ProcessCmd(std::string &cmdBuff);
    void SetupBLE(std::string deviceName);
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

#if !IS_TYPE(FAN_TYPE, NONE)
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

#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
    class BoopingCallback : public NimBLECharacteristicCallbacks {
        void onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) override {
            uint8_t value;

            if (!readByte(pCharacteristic, value)) {
                setByteAndNotify(pCharacteristic, BoopSensor::enabled.load());
                return;
            }

            if (value > 1) {
                value = 1;
                setByteAndNotify(pCharacteristic, value);
            }

            BoopSensor::enabled = value != 0;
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

#if !IS_TYPE(MICROPHONE_TYPE, NONE)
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

#if !IS_TYPE(FAN_TYPE, NONE)
        BLE_CHAR_GEN(fanSpeedChar, FanSpeedCallback)
#endif

#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
        BLE_CHAR_GEN(boopingEnabledChar, BoopingCallback)
#endif

        BLE_CHAR_GEN(currentFaceChar, CurrentFaceCallback)
        BLE_CHAR_GEN(currentExpressionChar, CurrentExpressionCallback)
        BLE_CHAR_GEN(faceTextChar, FaceTextCallback)

#if !IS_TYPE(MICROPHONE_TYPE, NONE)
        BLE_CHAR_GEN(minMicChar, MinMicCallback)
        BLE_CHAR_GEN(micEnabledChar, MicEnabledCallback)
#endif

        BLE_CHAR_GEN(lerpCol1Char, LerpCol1Callback)
        BLE_CHAR_GEN(lerpCol2Char, LerpCol2Callback)

        // Initialize characteristic values.

        brightnessChar->setValue(Display::current.GetBrightness());

#if !IS_TYPE(FAN_TYPE, NONE)
        fanSpeedChar->setValue(Fan::current.GetSpeed());
#endif

#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
        boopingEnabledChar->setValue(
            static_cast<uint8_t>(BoopSensor::enabled.load()));
#endif

        currentFaceChar->setValue(static_cast<uint8_t>(0));
        currentExpressionChar->setValue(static_cast<uint8_t>(0));

        faceTextChar->setValue(Segments::faceTextOverride);

#if !IS_TYPE(MICROPHONE_TYPE, NONE)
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