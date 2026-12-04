# OpenProtogen: Open Source Protogen Firmware

## Introduction

OpenProtogen is a PlatformIO project designed to be used on protogen fursuits with the ESP32 WROOM microcontroller with dual hub75 64x32 panels. Can easily be adapted to work on other microcontrollers and displays.

## TODOs

- Make the codebase as clean as possible

- Add support for custom sensors, or different kinds of them

- Optimize

- Fix Teensy and Pi Pico (ledc and the hub75 libraries are esp32 only)



## Notes

This codebase contains AI generated code, however the only AI generated code is:

- DMA

- Face/VariableMouth.hpp

- Display::previewMutex, facePreview

The rest is hand written if I remember correctly
