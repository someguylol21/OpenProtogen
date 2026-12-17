#include "Arduino.h"
#include "Bluetooth/Bluetooth.hpp"
#include "Config/Config.hpp"
#include "Face/Content.hpp"
#include "Face/Face.hpp"
#include "Globals/Globals.hpp"
#include "Hardware/BoopSensor/BoopSensor.hpp"
#include "Hardware/BoopSensor/TTP223.hpp"
#include "Hardware/Display/Display.hpp"
#include "Hardware/Fan/Fan.hpp"
#include "Hardware/Microphone/Microphone.hpp"
#include "Task.hpp"
#include <Adafruit_SSD1306.h>

void DisplayTask(void *) {
    TickType_t lastWake = xTaskGetTickCount();
#ifdef DEBUG_MODE
    int64_t lastFrameTime = esp_timer_get_time();
    int64_t frameTimeTotal = 0;
    uint8_t frameCount = 0;
    uint16_t currentFPS = 0;
#endif
    Display::current.drawToPreview = true;
    if (!Display::current.Init()) {
        Serial.printf("Display init failed: %s\r\n", Display::current.LastMessage().c_str());
        Serial.flush();
        abort();
    }
    while (true) {
#if !IS_TYPE(OLED_TYPE, NONE)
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
#if !IS_TYPE(MICROPHONE_TYPE, NONE)
            Segments::mouth.micOn = Microphone::enabled;
            Segments::mouth.loudness = Microphone::current.GetLoudness();
            Segments::mouth.centroid = Microphone::current.GetCentroid();
#else
            Segments::mouth.micOn = false;
#endif
            // Copies, Update returns const ref
            Frame nose = Frames::nose2Frame;
            Frame mouth = Segments::mouth.Update();
            Frame eyes = Segments::currentEyes->Update();
#if !IS_TYPE(BOOPSENSOR_TYPE, NONE) // I'm sorry but I used AI for this, I don't know how to do this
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
            bool booped = BoopSensor::current.IsBooped();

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
#if !IS_TYPE(OLED_TYPE, NONE)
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
        Globals::Face::lerpOffset += 4;

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(1000 / Globals::General::fps));
    }
}

#if !IS_TYPE(MICROPHONE_TYPE, NONE)
void MicTask(void *) {
    TickType_t lastWake = xTaskGetTickCount();
    while (true) {
        Microphone::current.Update();
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(16));
    }
}
#endif

#if !IS_TYPE(OLED_TYPE, NONE)
void OledTask(void *) {
    TickType_t lastWake = xTaskGetTickCount();
    if (!Display::oled.Init()) {
        Serial.printf("Oled init failed, won't abort() because it's not critical. Message: %s\r\n", Display::oled.LastMessage().c_str());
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

        Display::oled.gfxObject->setCursor(0, 0);
        if (!Segments::faceTextOverride.empty()) {
            Display::oled.gfxObject->print("Custom Text Mode");
        } else if (Segments::faceOverride != nullptr) {
            Display::oled.gfxObject->print("Face: ");
            Display::oled.gfxObject->print(Segments::faceOverride->GetName());
        } else {
            Display::oled.gfxObject->print("Face: Regular");
        }
        Display::oled.gfxObject->setCursor(0, 8);
#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
        Display::oled.gfxObject->printf("Booped:%d ", BoopSensor::current.IsBooped());
#endif
#if !IS_TYPE(MICROPHONE_TYPE, NONE)
        Display::oled.gfxObject->printf("Mic:%04d", Microphone::current.GetLoudness());
#endif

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

#ifdef DEBUG_MODE
void DebugTask(void *) {
    TickType_t lastWake = xTaskGetTickCount();
    while (true) {
#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
        // Serial.printf("Booped:%d\r\n", BoopSensor::current.IsBooped());
        static bool wasBooped = false;
        bool booped = BoopSensor::current.IsBooped();
        if (booped != wasBooped) {
            Serial.printf("%d", BoopSensor::current.IsBooped());
            wasBooped = booped;
        }
#endif
#if !IS_TYPE(MICROPHONE_TYPE, NONE)
        // Serial.printf("Microphone:%d\r\n", Microphone::current.GetLoudness());
#endif

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(2));
    }
}
#endif

void setup() {
    Serial.begin(115200);
    Serial.println("i hate you putty");
#if !IS_TYPE(OLED_TYPE, NONE)
    Display::previewMutex = xSemaphoreCreateMutex();
#endif

#ifdef DEBUG_MODE
    CreateThread("debug", DebugTask, 1);
#endif

#if !IS_TYPE(FAN_TYPE, NONE)
    Fan::current.Init();
#endif
#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
    BoopSensor::current.Init();
#endif

#if !IS_TYPE(MICROPHONE_TYPE, NONE)
    if (Microphone::current.Init()) {
        CreateThread("mic", MicTask, 2, 0);
    } else {
        Serial.println("Microphone.Init() failed!");
        Microphone::enabled = false;
    }
#endif

#ifdef USE_BLUETOOTH
#ifdef PROTOGEN_NAME
    Bluetooth::SetupBLE("OpenProtogen-" PROTOGEN_NAME);
#else
#error "PROTOGEN_NAME not defined! Please give him a name. (src/Config/Config.hpp)"
#endif
#endif

    CreateThread("display", DisplayTask, 5, 0);
#if !IS_TYPE(OLED_TYPE, NONE)
    CreateThread("oled", OledTask, 1, 0);
#endif

    CreateThread("general", GeneralTask, 1, 0);

    vTaskDelete(nullptr); // stops the zero delay void loop() {} that i fucking hate
}

void loop() {}