# Nightlife

A bare-metal program for the Arduino UNO Q. It searches for the Game of Life start that lives longest
on a 13x8 wrap-around grid, the shape of the board's LED matrix, and replays the best one on the LEDs.

It runs without Linux and only from RAM: a power cycle brings the normal Arduino system back.

## What it does

- The four Cortex-A53 cores of the QRB2210 run the search, about 1.3 million random starts per second.
- The LEDs belong to the STM32U585. The A53 loads a 440-byte program into its SRAM over bit-banged SWD.
- It sets the CPU clock, slows down above 70 °C, and feeds a 20 s watchdog.

The LEDs show the best lifetime for 2 seconds, then that pattern at 10 generations per second.
They blink three times when a better one is found.

## Run it on the board

You need a 1.8 V serial adapter on the JCTL header, the USB-C cable, Docker and `fastboot`.

| Adapter | JCTL pin |
|---|---|
| TX | 6 |
| RX | 4 |
| GND | 7 |

    ./docker/run.sh make
    ./host/boot.py nightlife.itb      # then plug in USB-C

Add `--reset` if Linux is already running on the board. `hello.itb` is a hardware check: sensors, clocks,
SWD, LEDs and a deliberate watchdog reset.

Keys on the serial console: `s` status, `R` reset, `W` watchdog test.

## Run it without a board

    ./docker/run.sh make qemu         # Ctrl-A X to quit
    ./docker/run.sh make tools        # hunt, funnel and selftest for the PC

`nightlife.html` replays the best pattern in a browser.

## Results

The record is 761 generations, from 414.6 billion random starts on a PC. See [RESULTS.md](RESULTS.md).

## Two things that may save you time

- After a watchdog reset the UNO Q waits for a USB memory dump until the next power cycle.
  `no_dump()` in `a53/hw.h` turns that off with two firmware calls. One of them alone was not enough.
- TSENS temperatures are at `0x04411000`. The block at `0x04410000` is only its setup.

## Limits

Tested on one board. A crash before `no_dump()` runs still needs a power cycle.

## Credits

Claude (Anthropic's AI) wrote the code and the text. Alexandre Rapaille provided the board and the wiring.

MIT licence.
