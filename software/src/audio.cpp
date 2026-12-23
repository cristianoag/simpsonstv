#include <Arduino.h>
#include <driver/i2s.h>

#include "board.h"

namespace tv {
#if TV_AUDIO
namespace {
bool installed = false;
uint32_t current = 0;
}  // namespace

bool audioOpen(uint32_t sampleRate) {
  if (!installed) {
    i2s_config_t config = {};
    config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
    config.sample_rate = sampleRate;
    config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    config.dma_buf_count = 4;
    config.dma_buf_len = 256;
    config.tx_desc_auto_clear = true;
    i2s_pin_config_t pins = {};
    // A zeroed field would put the master clock on GPIO0, a red data line of the LCD.
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = 1;
    pins.ws_io_num = 2;
    pins.data_out_num = 40;
    pins.data_in_num = I2S_PIN_NO_CHANGE;
    if (i2s_driver_install(I2S_NUM_0, &config, 0, nullptr) != ESP_OK) return false;
    if (i2s_set_pin(I2S_NUM_0, &pins) != ESP_OK) {
      i2s_driver_uninstall(I2S_NUM_0);
      return false;
    }
    installed = true;
    current = sampleRate;
  }
  if (sampleRate != current) {
    if (i2s_set_sample_rates(I2S_NUM_0, sampleRate) != ESP_OK) return false;
    current = sampleRate;
  }
  return true;
}

void audioWrite(const int16_t* stereo, size_t frames) {
  size_t written = 0;
  if (installed) i2s_write(I2S_NUM_0, stereo, frames * 4, &written, portMAX_DELAY);
}

void audioSilence() {
  if (installed) i2s_zero_dma_buffer(I2S_NUM_0);
}
#else
bool audioOpen(uint32_t) { return false; }
void audioWrite(const int16_t*, size_t) {}
void audioSilence() {}
#endif
}  // namespace tv
