// ESP32-4848S040 screen, touch, SD card and audio.
#pragma once
#include <Arduino_GFX_Library.h>
#include <stdint.h>

#include <string>
#include <vector>

#include "playlist.h"

#ifndef TV_AUDIO
#define TV_AUDIO 1  // Set to 0 for boards that still drive relays from GPIO1/2/40.
#endif

namespace tv {

constexpr int ScreenSize = 480;
// The printed TV shows a 4:3 window in the middle of the square panel.
constexpr int ViewY = 60, ViewHeight = 360;
constexpr const char* CardRoot = "/sdcard";

bool displayBegin();
Arduino_GFX& gfx();
void displayRotate(unsigned quarterTurns);
void displayFlush();

bool touchBegin();
// True once per finger press, in the coordinates of the rotated screen.
bool touchTap(int& x, int& y, unsigned quarterTurns);

void storagePrepare();
bool storageBegin();
bool storageReady();
uint32_t storageKHz();
bool storageList(const std::string& folder, std::vector<Entry>& entries);
bool storageRead(const std::string& path, std::string& text, size_t limit);
bool storageExists(const std::string& path);

bool audioOpen(uint32_t sampleRate);
void audioWrite(const int16_t* stereo, size_t frames);
void audioSilence();

}  // namespace tv
