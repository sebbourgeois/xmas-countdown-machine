// Minimal stand-in for the Arduino core: just enough to compile Adafruit_GFX
// and src/screens.cpp on a PC for tools/preview. Not used by the firmware.
#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#ifndef PROGMEM
#define PROGMEM
#endif

#define DEG_TO_RAD 0.017453292519943295
#define radians(deg) ((deg) * DEG_TO_RAD)

typedef bool boolean;
typedef uint8_t byte;

class __FlashStringHelper;

class String : public std::string {
 public:
  using std::string::string;
};

class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t value) = 0;
  size_t write(const char* text) {
    size_t written = 0;
    while (*text) {
      written += write(static_cast<uint8_t>(*text++));
    }
    return written;
  }
  size_t print(const char* text) { return write(text); }
};
