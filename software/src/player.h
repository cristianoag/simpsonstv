// Plays one AVI file: SD reader and audio tasks on core 0, drawing on the caller.
#pragma once
#include <stdint.h>

#include <string>

namespace tv {

struct PlayerStats {
  uint32_t shown, dropped, errors;
};

bool playerBegin();
// Returns nullptr when playback started, otherwise a message for the user.
const char* playerOpen(const std::string& path);
void playerStop();
void playerPause(bool pause);
bool playerPaused();
void playerVolume(unsigned level);  // 0..10
// Draws the frame that is due, above `clipBottom` only. False once the video ended.
bool playerTick(int clipBottom);
void playerRedraw(int clipBottom);
PlayerStats playerStats();

}  // namespace tv
