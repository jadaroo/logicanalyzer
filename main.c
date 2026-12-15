#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/vreg.h"
#include "read_program.pio.h"

#define FIRST_CHANNEL 0
#define SAMPLES_PER_WORD 4
#define MAX_SAMPLES 200000
#define BUFFER_SIZE (MAX_SAMPLES / SAMPLES_PER_WORD)
#define F_SYS 200000000
#define FIRST_PIN 7
#define NUM_PINS 8
#define MAX_CLKDIV 65535
#define CONFIG_LINE_SIZE 100

uint32_t sample_buffer[BUFFER_SIZE];
uint32_t sample_rate;
uint32_t num_samples;

static void read_line(char *buffer, uint32_t size){
  uint32_t idx = 0;
  bool too_long = false;
  for(;;){
    int c = getchar_timeout_us(100000);
    if(c == PICO_ERROR_TIMEOUT){
      continue;
    }

    if(c == '\n'){
      if(too_long){
        idx = 0;
        too_long = false;
        continue;
      }
      buffer[idx] = '\0';
      return;
    }

    if(idx < size - 1){
      buffer[idx++] = (char)c;
    } else{
      too_long = true;
    }
  }
}

void wait_for_config(void){
  char buffer[CONFIG_LINE_SIZE];
  for(;;){
    read_line(buffer, sizeof(buffer));

    if(strncmp(buffer, "FREQ ", 5) != 0){
      continue;
    }
    char *end_ptr;
    unsigned long rate = strtoul(buffer + 5, &end_ptr, 10);
    if(end_ptr == buffer + 5 || strncmp(end_ptr, " SAMPLES ", 9) != 0){
      continue;
    }
    char *samples_start = end_ptr + 9;
    unsigned long samples = strtoul(samples_start, &end_ptr, 10);
    if(end_ptr == samples_start){
      continue;
    }

    if(rate == 0 || rate > F_SYS || F_SYS / rate > MAX_CLKDIV){
      continue;
    }
    if(samples == 0 || samples > MAX_SAMPLES){
      continue;
    }

    sample_rate = rate;
    num_samples = samples;
    return;
  }
}

void send_data(void){
  uint8_t *bytes = (uint8_t *)sample_buffer;
  for(uint32_t i = 0; i < num_samples; i++){
    putchar_raw(bytes[i]);
  }

  stdio_flush();
}

int main(void){
  vreg_set_voltage(VREG_VOLTAGE_1_15);
  set_sys_clock_hz(F_SYS, true);

  stdio_init_all();

  PIO pio;
  uint sm;
  uint offset;

  bool success = pio_claim_free_sm_and_add_program_for_gpio_range(&read_program, &pio, &sm, &offset, FIRST_PIN, NUM_PINS, true);
  hard_assert(success);

  for(uint8_t i = FIRST_PIN; i < FIRST_PIN + NUM_PINS; i++){
    gpio_disable_pulls(i);
  }

  read_program_init(pio, sm, offset, FIRST_PIN);

  dma_channel_claim(FIRST_CHANNEL);

  dma_channel_config c = dma_channel_get_default_config(FIRST_CHANNEL);
  channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
  channel_config_set_read_increment(&c, false);
  channel_config_set_write_increment(&c, true);

  channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false));

  for(;;){
    wait_for_config();

    uint32_t num_words = (num_samples + SAMPLES_PER_WORD - 1) / SAMPLES_PER_WORD;
    uint32_t clkdiv = F_SYS / sample_rate;

    pio_sm_set_clkdiv(pio, sm, clkdiv);
    pio_sm_clkdiv_restart(pio, sm);
    pio_sm_clear_fifos(pio, sm);
    pio_sm_restart(pio, sm);
    pio_sm_set_enabled(pio, sm, true);

    dma_channel_configure(FIRST_CHANNEL,
    &c,
    sample_buffer,
    &pio->rxf[sm],
    num_words,
    true);

    dma_channel_wait_for_finish_blocking(FIRST_CHANNEL);

    send_data();

    pio_sm_set_enabled(pio, sm, false);
  }
}
