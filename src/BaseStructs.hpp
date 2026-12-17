#pragma once
#include "Config/Config.hpp"
#include "Globals/Globals.hpp"
#include "Hardware/BoopSensor/BoopSensor.hpp"
#include <stdint.h>

template <typename T>
struct Vector2Num {
    T x, y;

    Vector2Num(T X, T Y) : x(X), y(Y) {}
    Vector2Num() : x(0), y(0) {}

    Vector2Num operator+(const Vector2Num &other) const {
        return Vector2Num(x + other.x, y + other.y);
    }

    Vector2Num operator-(const Vector2Num &other) const {
        return Vector2Num(x - other.x, y - other.y);
    }

    Vector2Num operator*(long scalar) const {
        return Vector2Num(x * scalar, y * scalar);
    }

    Vector2Num operator*(const Vector2Num &other) const {
        return Vector2Num(x * other.x, y * other.y);
    }
};

#define Vec2_int16 Vector2Num<int16_t> // NOLINT
                                       // I violated my naming convention in every single way

inline uint8_t Lerp8(uint8_t a, uint8_t b, uint8_t t) {
    return a + (int32_t(b) - int32_t(a)) * t / 255;
}

struct HSV {
    uint8_t h;
    uint8_t s;
    uint8_t v;
    HSV(uint8_t h, uint8_t s, uint8_t v) : h(h), s(s), v(v) {}
    HSV() : h(0), s(0), v(0) {}
};

struct RGB565 {
    uint8_t r : 5;
    uint8_t g : 6;
    uint8_t b : 5;
    RGB565(uint8_t _r, uint8_t _g, uint8_t _b) : r(_r), g(_g), b(_b) {}
    RGB565() : r(0), g(0), b(0) {}
    bool IsBlack() {
        return r == 0 && g == 0 && b == 0;
    }
    // TODO: Implement functions from
};

struct RGB888 {
    uint8_t r, g, b;

    RGB888(uint8_t _r, uint8_t _g, uint8_t _b) : r(_r), g(_g), b(_b) {}
    RGB888() : r(0), g(0), b(0) {}
    bool IsBlack() const {
        return r == 0 && g == 0 && b == 0;
    }
    static inline RGB888 Lerp(RGB888 a, RGB888 b, uint8_t curTime) {
        uint8_t t = (curTime <= 127) ? curTime : 255 - curTime;
        RGB888 out;
        out.r = Lerp8(a.r, b.r, t * 2);
        out.g = Lerp8(a.g, b.g, t * 2);
        out.b = Lerp8(a.b, b.b, t * 2);
        return out;
    }
    static inline RGB888 HueToRgb(uint8_t h) {
        RGB888 color;

        uint8_t region = h / 43; // 6 regions (0-5)
        uint8_t remainder = (h - region * 43) * 6;

        uint8_t q = 255 - remainder;
        uint8_t t = remainder;

        switch (region) {
        case 0:
            color.r = 255;
            color.g = t;
            color.b = 0;
            break;
        case 1:
            color.r = q;
            color.g = 255;
            color.b = 0;
            break;
        case 2:
            color.r = 0;
            color.g = 255;
            color.b = t;
            break;
        case 3:
            color.r = 0;
            color.g = q;
            color.b = 255;
            break;
        case 4:
            color.r = t;
            color.g = 0;
            color.b = 255;
            break;
        default: // case 5
            color.r = 255;
            color.g = 0;
            color.b = q;
            break;
        }

        return color;
    }
    static inline RGB888 FromHsv(HSV hsv) {
        RGB888 rgb;
        unsigned char region, p, q, t;
        unsigned int h, s, v, remainder;

        if (hsv.s == 0) {
            rgb.r = hsv.v;
            rgb.g = hsv.v;
            rgb.b = hsv.v;
            return rgb;
        }

        h = hsv.h;
        s = hsv.s;
        v = hsv.v;

        region = h / 43;
        remainder = (h - (region * 43)) * 6;

        p = (v * (255 - s)) >> 8;
        q = (v * (255 - ((s * remainder) >> 8))) >> 8;
        t = (v * (255 - ((s * (255 - remainder)) >> 8))) >> 8;

        switch (region) {
        case 0:
            rgb.r = v;
            rgb.g = t;
            rgb.b = p;
            break;
        case 1:
            rgb.r = q;
            rgb.g = v;
            rgb.b = p;
            break;
        case 2:
            rgb.r = p;
            rgb.g = v;
            rgb.b = t;
            break;
        case 3:
            rgb.r = p;
            rgb.g = q;
            rgb.b = v;
            break;
        case 4:
            rgb.r = t;
            rgb.g = p;
            rgb.b = v;
            break;
        default:
            rgb.r = v;
            rgb.g = p;
            rgb.b = q;
            break;
        }

        return rgb;
    }

    static inline HSV ToHsv(RGB888 rgb) {
        HSV hsv;
        unsigned char rgbMin, rgbMax;

        rgbMin = rgb.r < rgb.g ? (rgb.r < rgb.b ? rgb.r : rgb.b) : (rgb.g < rgb.b ? rgb.g : rgb.b);
        rgbMax = rgb.r > rgb.g ? (rgb.r > rgb.b ? rgb.r : rgb.b) : (rgb.g > rgb.b ? rgb.g : rgb.b);

        hsv.v = rgbMax;
        if (hsv.v == 0) {
            hsv.h = 0;
            hsv.s = 0;
            return hsv;
        }

        hsv.s = 255 * ((long)(rgbMax - rgbMin)) / hsv.v;
        if (hsv.s == 0) {
            hsv.h = 0;
            return hsv;
        }

        if (rgbMax == rgb.r)
            hsv.h = 0 + 43 * (rgb.g - rgb.b) / (rgbMax - rgbMin);
        else if (rgbMax == rgb.g)
            hsv.h = 85 + 43 * (rgb.b - rgb.r) / (rgbMax - rgbMin);
        else
            hsv.h = 171 + 43 * (rgb.r - rgb.g) / (rgbMax - rgbMin);

        return hsv;
    }
    static inline RGB888 FaceColor(Vec2_int16 pos) {
        RGB888 col;
#if !IS_TYPE(BOOPSENSOR_TYPE, NONE)
        col = BoopSensor::current.IsBooped() ? RGB888::HueToRgb(pos.x * 8 + Globals::Face::lerpOffset)
                                             : RGB888::Lerp(Globals::Face::lerpCol1, Globals::Face::lerpCol2, (pos.x * 20 + Globals::Face::lerpOffset));
#else
        col = RGB888::Lerp(Globals::Face::lerpCol1, Globals::Face::lerpCol2, (pos.x * 20 + Globals::Face::lerpOffset));
#endif
        return col;
    }
};

struct RGBA8888 : RGB888 {
    uint8_t a;
    RGBA8888() : RGB888(), a(255) {}
    RGBA8888(uint8_t _r, uint8_t _g, uint8_t _b, uint8_t _a = 255)
        : RGB888(_r, _g, _b), a(_a) {}
    bool IsInvisible() const {
        return a == 0;
    }
};