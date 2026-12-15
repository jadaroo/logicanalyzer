#include "i2c_decoder.hpp"

#include "events.hpp"
#include <stdint.h>
#include <vector>

std::vector<event_t> i2c_decode(const std::vector<uint8_t> &scl, const std::vector<uint8_t> &sda, uint32_t samples){
  std::vector<event_t> events;

  decoding_state state = decoding_state::IDLE;
  uint8_t byte = 0;
  uint8_t bits_read = 0;

  for(uint32_t i = 1; i < samples; i++){
    bool scl_high = scl[i - 1] && scl[i];

    if(scl_high && sda[i - 1] && !sda[i]){
      byte = 0;
      bits_read = 0;
      events.push_back({START, i, 0});
      state = decoding_state::ADDRESS_READ;
      continue;
    }

    if(scl_high && !sda[i - 1] && sda[i]){
      byte = 0;
      bits_read = 0;
      events.push_back({STOP, i, 1});
      state = decoding_state::IDLE;
      continue;
    }

    if(!(!scl[i - 1] && scl[i])){
      continue;
    }

    switch(state){
      case decoding_state::ADDRESS_READ:
        byte = (byte << 1) | sda[i];
        bits_read++;

        if(bits_read == 8){
          events.push_back({ADDRESS, i, (uint8_t)(byte >> 1)});
          if(byte & 1u){
            events.push_back({READ, i, 1});
          } else{
            events.push_back({WRITE, i, 0});
          }
          byte = 0;
          bits_read = 0;
          state = decoding_state::ACK;
        }
        break;

      case decoding_state::ACK:
        if(sda[i]){
          events.push_back({NACK, i, 1});
        } else{
          events.push_back({ACK, i, 0});
        }
        state = decoding_state::DATA_READ;
        break;

      case decoding_state::DATA_READ:
        byte = (byte << 1) | sda[i];
        bits_read++;

        if(bits_read == 8){
          events.push_back({DATA, i, byte});
          byte = 0;
          bits_read = 0;
          state = decoding_state::ACK;
        }
        break;

      default:
        break;
    }
  }

  if(events.empty()){
    std::cout << "No data was captured.\n";
  }

  return events;
}
