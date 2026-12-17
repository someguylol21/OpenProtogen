#include "Bluetooth.hpp"
#include "Face/Content.hpp"
#include "Globals/Globals.hpp"
#include "Hardware/BoopSensor/BoopSensor.hpp"
#include "Hardware/Display/Display.hpp"
#include "Hardware/Microphone/Microphone.hpp"
#include "Hardware/Fan/Fan.hpp"
#include "Helper.hpp"
#include "NimBLEService.h"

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

namespace Bluetooth {
    bool connected = false;
    constexpr const char *serviceUuid = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
    constexpr const char *charRxUuid = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
    constexpr const char *charTxUuid = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";
    NimBLECharacteristic *rxCharacteristic;
    NimBLECharacteristic *txCharacteristic;
    std::string cmdBuff;

    void ServerCallbacks::onConnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo) {
        Serial.println("BLE client connected");
        Bluetooth::connected = true;
        NimBLEDevice::stopAdvertising();
    }
    void ServerCallbacks::onDisconnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo, int reason) {
        Serial.println("BLE client disconnected");
        NimBLEDevice::startAdvertising();
        Bluetooth::connected = false;
    }
    void WriteCallback::onWrite(NimBLECharacteristic *pCharacteristic, NimBLEConnInfo &connInfo) {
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

#if !IS_TYPE(FAN_TYPE, NONE)
        case CommandID::CMD_FAN_DUTY: {

            Fan::current.SetSpeed(Helper::ToInt(payload));

            break;
        }
#else
        case CommandID::CMD_FAN_DUTY: {
            output = "WARNING: Command Failed, FAN_TYPE is NONE";
            break;
        }
#endif
#if !IS_TYPE(MICROPHONE_TYPE, NONE)
        case CommandID::CMD_MIN_MIC: {
            Microphone::minMic = Helper::ToInt(payload);
            output = "min_mic = " + payload;
            break;
        }
#else
        case CommandID::CMD_MIN_MIC: {
            output = "WARNING: Command Failed, MICROPHONE_TYPE is NONE";
            break;
        }
#endif

#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
        case CommandID::CMD_DISABLE_BOOPING: {
            int val = Helper::ToInt(payload);
            if (val == 2)
                BoopSensor::enabled = !BoopSensor::enabled;
            else
                BoopSensor::enabled = !val;
            if (!BoopSensor::enabled)
                output = "Booping Disabled!";
            else
                output = "Booping Enabled!";
            break;
        }
#else
        case CommandID::CMD_DISABLE_BOOPING: {
            output = "WARNING: Command Failed, BOOPSENSOR_TYPE is NONE";
            break;
        }
#endif

        case CommandID::CMD_SET_FACE_LERP_COL: {
            int args[4] = {0, 0, 0, 0};
            sscanf(payload.c_str(), "%d %d %d %d", &args[0], &args[1], &args[2], &args[3]);
            bool secondaryCol = args[0];
            RGB888 *targetColChange;
            if (secondaryCol)
                targetColChange = &Globals::Face::lerpCol2;
            else
                targetColChange = &Globals::Face::lerpCol1;
            targetColChange->r = args[1];
            targetColChange->g = args[2];
            targetColChange->b = args[3];
            break;
        }

#if !IS_TYPE(MICROPHONE_TYPE, NONE)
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
            output = "WARNING: Command Failed, MICROPHONE_TYPE is NONE";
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