# Pico Logic Analyzer

An 8-channel logic analyzer built on the **Raspberry Pi Pico W**, with a **C++17 host tool** that
captures digital signals, saves them as **VCD** files for GTKWave, and decodes **I2C, SPI and UART**
traffic.

I built it from scratch as a learning project, to understand how these serial protocols work at
the bit level and how to do high-speed data capture on a microcontroller.

## Features

- **8 input channels** (GPIO 7–14), sampled in parallel
- **High-speed capture with no CPU involvement**: a PIO state machine reads all 8 pins every
  cycle, and DMA moves the samples straight into RAM
- **Up to 200,000 samples** per capture, with the sample rate set automatically from the
  protocol speed you enter
- **Protocol decoders** written from scratch:
  - **I2C**: start/stop, address, read/write, ACK/NACK, data
  - **SPI**: all 4 modes (CPOL/CPHA), MSB or LSB first, 4–32-bit words, MOSI and MISO
  - **UART**: 5–9 data bits, none/odd/even/mark/space parity, 1 or 2 stop bits, MSB or LSB first,
    normal or inverted polarity
- **Several decoders at once**, for example I2C and UART on different pins, with checks that no pin
  is used twice
- **VCD export**: every capture is saved with a timestamp and can be opened in
  [GTKWave](https://gtkwave.sourceforge.net/)

## How it works

```mermaid
flowchart LR
    S["Signals under test"] -->|"GPIO 7-14"| PIO
    subgraph FW["Pico W firmware (C, Pico SDK)"]
        PIO["PIO state machine<br/>samples 8 pins"] --> DMA["DMA"] --> RAM["Sample buffer"]
    end
    RAM -->|"USB serial"| H
    subgraph HOST["Host tool (C++17)"]
        H["Capture"] --> VCD["VCD file<br/>for GTKWave"]
        H --> D["I2C / SPI / UART<br/>decoders"] --> T["Decoded table<br/>in terminal"]
    end
```

1. The host tool asks which protocols to decode, which pins they use, and their settings.
2. It works out the sample rate it needs (the fastest protocol's speed × an oversampling factor)
   and sends `FREQ <rate> SAMPLES <n>` to the Pico over USB serial.
3. The firmware overclocks the RP2040 to 200 MHz and sets the PIO clock divider to match the
   requested rate. The PIO program (`in pins, 8`) packs 4 samples into each 32-bit word, and DMA
   copies them into RAM until the buffer is full.
4. The raw samples go back to the host, which writes a VCD file, splits the data into channels
   and runs each decoder. Decoded events are printed as a table with timestamps in nanoseconds.

## Project structure

```
.
├── main.c                 # Pico firmware: clock setup, PIO + DMA capture, USB serial
├── include/
│   ├── read_program.pio   # PIO program that samples 8 pins
│   └── protocols.h        # Protocol IDs shared by firmware and host
├── host/                  # PC-side tool (C++17)
│   ├── src/main.cpp       # Capture flow and decoder dispatch
│   ├── src/main_config.cpp# Interactive setup, serial link, VCD export
│   └── src/{i2c,spi,uart}/# Protocol decoders
└── captures/              # Example VCD captures
```

## Building

### Firmware (Pico W)

Requires the [Pico SDK](https://github.com/raspberrypi/pico-sdk) with `PICO_SDK_PATH` set.

```sh
cmake -S . -B build
cmake --build build
```

Hold BOOTSEL while plugging in the Pico, then copy `build/logicanalyzer.uf2` onto the drive that
appears.

### Host tool (Linux)

```sh
cd host
cmake -S . -B build
cmake --build build
```

## Usage

1. Connect the signals you want to measure to **GPIO 7–14**, and connect the grounds together.
2. Run the tool from `host/build` so captures are saved to `captures/`, and give it the Pico's
   serial port. Without an argument it uses `/dev/pico`.
   ```sh
   cd host/build
   ./logicanalyzer_host /dev/ttyACM0          # Linux
   ./logicanalyzer_host /dev/cu.usbmodem101   # macOS (find it with: ls /dev/cu.usbmodem*)
   ```
3. Follow the prompts: pick a protocol (`I2C`, `SPI` or `UART`), choose its pins and settings, add
   more decoders or type `DONE`, then enter the number of samples.

To capture without decoding, type `RAW` at the first prompt and enter a sample rate that divides
200 MHz evenly, such as `200M`, `100M` or `10M`. The capture is only saved as a VCD file.

## Example capture

A 10 MHz square wave captured in `RAW` mode at 200 MHz, viewed in GTKWave. It rises at 550 ns,
falls at 600 ns and rises again at 650 ns: 50 ns high and 50 ns low, so a 100 ns period, which is
exactly 10 MHz (20 samples per period).

![10 MHz signal captured at 200 MHz in GTKWave](docs/pwm_10mhz_capture.png)

## What I learned

- Writing a **PIO** program and chaining it to **DMA** for fast capture with no CPU involvement
- How **I2C, SPI and UART** look at the bit level, and turning raw samples into decoded frames
  with state machines
- Talking to a device over a **serial port** from C++ on Linux (`termios`)
- The **VCD** file format used by digital waveform viewers

## Possible improvements

- Triggering (start capturing on an edge or pattern) instead of capturing right away
- Command-line arguments as an alternative to the interactive prompts
- Finding the Pico's serial port automatically
