# OpenProtogen: Open Source Protogen Firmware

## Introduction

OpenProtogen is a PlatformIO project designed to be used on protogen fursuits with the ESP32 WROOM microcontroller with dual hub75 64x32 panels. Can easily be adapted to work on other microcontrollers and displays.

## Setup

- Read [src/Config/Config.md](src/Config/Config.md)

- Optionally change bitmaps, add new faces, change the font and more inside of src/Assets

## How to help

Have you added a cool feature, optimization, face, segment, bitmap, or simply want me to add support for something in this project? If yes, then please open a PR (Pull Request) or an Issue.

## TODOs

- Implement DrawPixelImpl and DrawFrame in DisplayDriver_Ssd1306

- Fix Teensy and Pi Pico (ledc and the hub75 libraries are esp32 only)

- Use face names directly instead of enum class CustomFaces

- Finish BLE implementation instead of relying on BLE Nordic UART/Serial (Will release controller app as soon as I get this working)

- SPI OLED support (right now its I2C only)

- More documentation

## Notes

**This codebase contains AI generated code**, however the only AI generated code is:

- DMA

- Face/VariableMouth.hpp

- boop_to_click_linux.py (experimental/debug)

- Hardware/Microphone/Serial.hpp (used for testing, I have never done any Serial reading work on the Arduino framework)

- Display::previewMutex, facePreview

- #if !IS_TYPE(BOOPSENSOR_TYPE, NONE) block inside of DisplayTask

- Bug/Crash Fixing (for ex. Forgetting to unallocate hub75 after Init fails, reading and writing out of bounds)

The rest is hand written (by someone who's 14 years old).

## Star History

<a href="https://www.star-history.com/?repos=someguylol21%2Fopenprotogen&type=date&legend=top-left">
 <picture>
   <source media="(prefers-color-scheme: dark)" srcset="https://api.star-history.com/chart?repos=someguylol21/openprotogen&type=date&theme=dark&legend=top-left" />
   <source media="(prefers-color-scheme: light)" srcset="https://api.star-history.com/chart?repos=someguylol21/openprotogen&type=date&legend=top-left" />
   <img alt="Star History Chart" src="https://api.star-history.com/chart?repos=someguylol21/openprotogen&type=date&legend=top-left" />
 </picture>
</a>
