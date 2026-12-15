#pragma once

#include "decoder.hpp"
#include "events.hpp"
#include <stdint.h>
#include <vector>

// baud: the UART speed in bits per second (decoder_config_t.frequency)
std::vector<event_t> uart_decode(const std::vector<uint8_t> &rx, const uart_config_t &uart_config, uint32_t baud, const capture_config_t &capture);