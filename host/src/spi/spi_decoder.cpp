#include "spi_decoder.hpp"
#include "decoder/decoder.hpp"
#include "events.hpp"
#include <stdint.h>
#include <vector>

static uint32_t add_bit(uint32_t word, uint8_t bit, uint32_t bits_read, uint32_t msb){
  if(msb){
    return (word << 1) | bit;
  }
  return word | ((uint32_t)bit << bits_read);
}

void spi_decode(const std::vector<uint8_t> &cs, const std::vector<uint8_t> &scl,
              const std::vector<uint8_t> &mosi, const std::vector<uint8_t> &miso,
              const spi_config_t &config, uint32_t samples,
              std::vector<event_t> &mosi_events, std::vector<event_t> &miso_events,
              const capture_config_t &capture){

  bool sample_on_rising = false;
  if(config.mode == MODE_0 || config.mode == MODE_3){
    sample_on_rising = true;
  }

  bool active = false;
  uint32_t bits_read = 0;
  uint32_t mosi_word = 0;
  uint32_t miso_word = 0;

  for(uint32_t i = 1; i < samples; i++){
    if(cs[i - 1] && !cs[i]){
      active = true;
      bits_read = 0;
      mosi_word = 0;
      miso_word = 0;
      mosi_events.push_back({START, i, 0});
      miso_events.push_back({START, i, 0});
      continue;
    }

    if(active && !cs[i - 1] && cs[i]){
      if(bits_read != 0){
        std::cout << "No complete word at " << calculate_timestamp(i, capture) << " ns, only "
                  << bits_read << " of " << config.word_size << " bits captured.\n";
      }
      active = false;
      bits_read = 0;
      mosi_events.push_back({STOP, i, 1});
      miso_events.push_back({STOP, i, 1});
      continue;
    }

    if(!active){
      continue;
    }

    bool rising = !scl[i - 1] && scl[i];
    bool falling = scl[i - 1] && !scl[i];
    bool sample_edge = falling;
    if(sample_on_rising){
      sample_edge = rising;
    }
    if(!sample_edge){
      continue;
    }

    mosi_word = add_bit(mosi_word, mosi[i], bits_read, config.msb);
    miso_word = add_bit(miso_word, miso[i], bits_read, config.msb);
    bits_read++;

    if(bits_read == config.word_size){
      mosi_events.push_back({DATA, i, mosi_word});
      miso_events.push_back({DATA, i, miso_word});
      bits_read = 0;
      mosi_word = 0;
      miso_word = 0;
    }
  }

  if(active && bits_read != 0){
    std::cout << "Capture ended in the middle of an SPI word, only " << bits_read << " of "
              << config.word_size << " bits captured.\n";
  }

  if(mosi_events.empty() && miso_events.empty()){
    std::cout << "No data was captured, start position wasn't captured, or samples are empty.\n";
  }
}
