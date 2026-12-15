#include "uart_decoder.hpp"
#include "decoder.hpp"
#include "events.hpp"
#include <stdint.h>
#include <vector>

static uint32_t middle_of_bit(uint32_t start, uint32_t bit, double samples_per_bit){
  return start + (uint32_t)((1.5 + bit) * samples_per_bit);
}

static bool parity_ok(parity_t parity, uint32_t ones, uint8_t parity_bit){
  if(parity == ODD){
    return (ones + parity_bit) % 2 == 1;
  } else if(parity == EVEN){
    return (ones + parity_bit) % 2 == 0;
  } else if(parity == MARK){
    return parity_bit == 1;
  } else if(parity == SPACE){
    return parity_bit == 0;
  }
  return true;
}

std::vector<event_t> uart_decode(const std::vector<uint8_t> &rx_raw, const uart_config_t &uart_config, uint32_t baud, const capture_config_t &capture){
  std::vector<event_t> events;

  std::vector<uint8_t> rx = rx_raw;
  if(uart_config.polarity == 0){
    for(uint8_t &sample : rx){
      sample = !sample;
    }
  }

  double samples_per_bit = (double)capture.sample_rate / baud;

  uint32_t start = 0;
  uint32_t bit = 0;
  uint32_t data = 0;
  uint32_t ones = 0;
  uint8_t stop = 0;

  uint32_t first_stop_bit = uart_config.data_bits;
  if(uart_config.parity != NONE){
    first_stop_bit++;
  }

  decoding_state state = decoding_state::IDLE;
  for(uint32_t i = 1; i < rx.size(); i++){
    switch(state){
      case decoding_state::IDLE: {
        if(!(rx[i - 1] && !rx[i])){
          break;
        }

        uint32_t start_middle = i + (uint32_t)(0.5 * samples_per_bit);
        if(start_middle >= rx.size()){
          return events;
        }
        if(rx[start_middle]){
          break;
        }

        start = i;
        bit = 0;
        data = 0;
        ones = 0;
        stop = 0;
        events.push_back({START, i, 0});
        state = decoding_state::DATA_READ;
        break;
      }

      case decoding_state::DATA_READ: {
        uint32_t mid = middle_of_bit(start, bit, samples_per_bit);
        if(mid >= rx.size()){
          std::cout << "Capture ended in the middle of a UART frame.\n";
          return events;
        }

        i = mid;
        uint8_t value = rx[i];
        ones += value;
        if(uart_config.msb){
          data = (data << 1) | value;
        } else{
          data |= (uint32_t)value << bit;
        }
        bit++;

        if(bit == uart_config.data_bits){
          events.push_back({DATA, i, data});
          if(uart_config.parity == NONE){
            state = decoding_state::STOP;
          } else{
            state = decoding_state::PARITY;
          }
        }
        break;
      }

      case decoding_state::PARITY: {
        uint32_t mid = middle_of_bit(start, uart_config.data_bits, samples_per_bit);
        if(mid >= rx.size()){
          std::cout << "Capture ended in the middle of a UART frame.\n";
          return events;
        }

        i = mid;
        events.push_back({PARITY, i, rx[i]});
        if(!parity_ok(uart_config.parity, ones, rx[i])){
          std::cout << "Parity error at " << calculate_timestamp(i, capture) << " ns\n";
        }
        state = decoding_state::STOP;
        break;
      }

      case decoding_state::STOP: {
        uint32_t mid = middle_of_bit(start, first_stop_bit + stop, samples_per_bit);
        if(mid >= rx.size()){
          std::cout << "Capture ended in the middle of a UART frame.\n";
          return events;
        }

        i = mid;
        events.push_back({STOP, i, rx[i]});
        if(!rx[i]){
          std::cout << "Framing error, stop bit is 0, at " << calculate_timestamp(i, capture) << " ns\n";
        }
        stop++;

        if(stop == uart_config.stop_bits){
          state = decoding_state::IDLE;
        }
        break;
      }

      default:
        break;
    }
  }

  return events;
}
