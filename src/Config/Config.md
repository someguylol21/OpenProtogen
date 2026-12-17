# How to configure your protogen

(This guide was a bit rushed so it might not be the highest quality)

## Boop Sensor

Possible BOOPSENSOR_TYPE values:

- BOOPSENSOR_TYPE_NONE - No Boop Sensor

- BOOPSENSOR_TYPE_TTP223 - Config::TTP223 - should work with similar sensors

  - Config::TTP223::pin sets the pin

## Microphone

Possible MICROPHONE_TYPE values:

- MICROPHONE_TYPE_NONE - No Microphone

- MICROPHONE_TYPE_MAX4466 - should work with similar microphones

  - Config::Max4466::pin sets the pin (ADC Channel on ESP32, regular pin on Pico and Teensy)

- MICROPHONE_TYPE_SERIAL - experimental, watches Serial for ('b')(uint16_t loudness)(uint16_t centroid) packets

MICROPHONE_MIN_DEFAULT sets the default minimum value of the microphone before it registers

## Oled

Possible OLED_TYPE values:

- OLED_TYPE_NONE - No OLED/HUD

- OLED_TYPE_SSD1306 - should work with similar oleds

  - Config::Oled::scl - SCL pin

  - Config::Oled::sda - SDA pin

  - Config::Oled::width - Width

  - Config::Oled::height - Height

  - Config::Oled::address - OLED address

  - Config::Oled::fps - FPS

## Display

Possible DISPLAY_TYPE values:

- DISPLAY_TYPE_NONE - No Display, will fail to compile if this happens

- DISPLAY_TYPE_HUB75 - Config::Hub75

  - Config::Hub75::r1

  - Config::Hub75::b1

  - Config::Hub75::r2

  - Config::Hub75::g2

  - Config::Hub75::b2

  - Config::Hub75::a

  - Config::Hub75::c

  - Config::Hub75::e

  - Config::Hub75::oe

  - Config::Hub75::clk

  - Config::Hub75::g1

  - Config::Hub75::b

  - Config::Hub75::d

  - Config::Hub75::lat

  - Config::Hub75::dispPins (HUB75_I2S_CFG::i2s_pins of all the above pins, I will need to update this to work on Teensy and Pico)

## Fan

Possible FAN_TYPE values:

- FAN_TYPE_NONE - No fan

- FAN_TYPE_PWM - Config::PWM (flipSpeed if speed is backwards)

  - Config::PWM::pin - pin

  - Config::PWM::freq - frequency of PWM

Config::Fan::flipSpeed - flips fan speed

Config::Fan::defaultSpeed - default fan speed (0-255)

Warning: If you are writing your own fan implementation then remember that speed is 0-255 (uint8_t)

## Bluetooth

#define USE_BLUETOOTH for bluetooth

## Protogen Name

#define PROTOGEN_NAME "YourName"
