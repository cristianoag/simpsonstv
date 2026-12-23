#include <Arduino.h>
#include <Wire.h>
#include <databus/Arduino_SWSPI.h>

#include "board.h"

namespace {
Arduino_SWSPI bus(GFX_NOT_DEFINED, 39, 48, 47, GFX_NOT_DEFINED);
Arduino_ESP32RGBPanel panel(18, 17, 16, 21, 11, 12, 13, 14, 0, 8, 20, 3, 46, 9, 10,
                            4, 5, 6, 7, 15, 1, 10, 8, 50, 1, 10, 8, 20,
                            0, 8000000L, false, 0, 0, 0);
Arduino_RGB_Display screen(480, 480, &panel, 0, false, &bus, GFX_NOT_DEFINED,
                           st7701_type9_init_operations, sizeof(st7701_type9_init_operations));

TwoWire touchWire(1);
uint8_t touchAddress = 0;
bool fingerDown = false;

bool readRegister(uint16_t reg, uint8_t* data, size_t size) {
  touchWire.beginTransmission(touchAddress);
  touchWire.write(reg >> 8);
  touchWire.write(reg & 255);
  if (touchWire.endTransmission(false) != 0) return false;
  if (touchWire.requestFrom(touchAddress, static_cast<uint8_t>(size)) != static_cast<int>(size))
    return false;
  for (size_t i = 0; i < size; ++i) data[i] = touchWire.read();
  return true;
}

void clearTouchStatus() {
  touchWire.beginTransmission(touchAddress);
  touchWire.write(0x81);
  touchWire.write(0x4e);
  touchWire.write(0);
  touchWire.endTransmission();
}
}  // namespace

namespace tv {

bool displayBegin() {
  pinMode(38, OUTPUT);
  digitalWrite(38, LOW);
  if (!screen.begin()) return false;
  screen.setTextWrap(false);
  screen.fillScreen(0);
  screen.flush(true);
  digitalWrite(38, HIGH);
  return true;
}

Arduino_GFX& gfx() { return screen; }
void displayRotate(unsigned quarterTurns) { screen.setRotation(quarterTurns & 3); }
void displayFlush() { screen.flush(true); }

bool touchBegin() {
  if (!touchWire.begin(19, 45, 400000)) return false;
  touchWire.setTimeOut(30);
  for (uint8_t candidate : {0x5d, 0x14}) {
    touchAddress = candidate;
    uint8_t id[4];
    if (readRegister(0x8140, id, sizeof(id))) {
      Serial.printf("Touch: GT911 at 0x%02x\n", touchAddress);
      return true;
    }
  }
  touchAddress = 0;
  Serial.println("Touch: GT911 not found");
  return false;
}

bool touchTap(int& x, int& y, unsigned quarterTurns) {
  static uint32_t polled = 0;
  if (!touchAddress || millis() - polled < 15) return false;
  polled = millis();
  uint8_t status = 0;
  if (!readRegister(0x814e, &status, 1) || !(status & 0x80)) return false;
  const unsigned count = status & 0x0f;
  uint8_t data[6] = {};
  const bool down = count && count <= 5 && readRegister(0x814f, data, sizeof(data));
  clearTouchStatus();
  const bool tapped = down && !fingerDown;
  fingerDown = down;
  if (!tapped) return false;
  const int px = constrain(data[1] | (data[2] << 8), 0, ScreenSize - 1);
  const int py = constrain(data[3] | (data[4] << 8), 0, ScreenSize - 1);
  constexpr int last = ScreenSize - 1;
  // Inverse of Arduino_GFX's rotation.
  switch (quarterTurns & 3) {
    case 1: x = py; y = last - px; break;
    case 2: x = last - px; y = last - py; break;
    case 3: x = last - py; y = px; break;
    default: x = px; y = py;
  }
  return true;
}

}  // namespace tv
