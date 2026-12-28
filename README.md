# STM32 Ultrasonic Radar

A hardware-timed ultrasonic distance scanner on the STM32U5A9J-DK (Cortex-M33). The end goal is a servo-mounted HC-SR04 that sweeps an arc and draws a radar-style map on the board's touchscreen, with measured accuracy, filtering, and timing results documented along the way.

**Status:** work in progress. See the [roadmap](#roadmap) for what is done and what is next.

## Goals

- Measure distance with hardware timers (input capture), with no software polling of the echo line
- Verify every signal on a logic analyzer instead of trusting the code
- Quantify accuracy and jitter, before and after filtering
- Restructure into an RTOS design with separate sensing, filtering, and UI tasks
- Add a servo sweep and a touchscreen radar display
- Correct for the speed of sound using temperature

## Hardware

| Part | Notes |
|---|---|
| STM32U5A9J-DK | Cortex-M33, runs at **1.8 V logic** |
| HC-SR04 ultrasonic sensor(s) | 5 V sensor, needs level handling (see below) |
| SM-S2309S servo | Planned, needs its own 5 V supply |
| BC547 NPN transistor | Trigger level shifting |
| Resistors | 10 kOhm and 4.7 kOhm (echo divider), others for the trigger circuit |
| Logic analyzer | Used to verify trigger, echo, and timing |

## Wiring

The board runs its GPIO at 1.8 V, while the HC-SR04 needs 5 V and outputs a 5 V echo. Both signal lines need conditioning.

**Echo (sensor to MCU): resistor divider**

```
HC-SR04 ECHO --[ 10 kOhm ]--+-- MCU echo pin
                            |
                        [ 4.7 kOhm ]
                            |
                           GND
```

Output is about 5 V x 4.7 / 14.7 = 1.6 V, which stays under the 1.8 V supply.

**Trigger (MCU to sensor): BC547 inverter**

```
5V -- [ ~4.7 kOhm ] --+-- HC-SR04 TRIG
                      |
              BC547 collector
              BC547 emitter -- GND
MCU pin -- [ ~1 kOhm ] -- BC547 base
```

The MCU pin idles high and pulses low for about 10 us, which the sensor sees as a 10 us high pulse.

**Pin assignments** (fill in as you finalize them)

| Signal | MCU pin | Header pin | Timer |
|---|---|---|---|
| Sensor 1 trigger | PA4 | TBD | TIM3 |
| Sensor 1 echo | PE4 | TBD | TIM3 |
| Sensor 1 trigger | PD12 | TBD | TIM2 |
| Sensor 1 echo | PB3 | TBD | TIM2 |
| Debug UART (ST-LINK VCP) | PA9 / PA10 | on-board | USART1 |

## Build and run

1. Install STM32CubeIDE and STM32CubeMX (they are separate installs in recent versions).
2. Clone this repo and import it into CubeIDE (**File > Open Projects from File System**).
3. Open the `.ioc` file in CubeMX to inspect the peripheral configuration.
4. Build and flash over the ST-LINK USB port (CN5).
5. View output on the ST-LINK virtual COM port at 115200 baud, 8N1:
   ```
   ls /dev/cu.usbmodem*
   screen /dev/cu.usbmodemXXXX 115200
   ```

Printf over SWO is not used because SWO trace needs a hardware change on this board; UART is used instead.

## How the measurement works

1. A GPIO produces a trigger pulse of about 10 us.
2. The echo pin is connected to a timer channel in input capture mode, with the timer ticking at 1 MHz.
3. The capture interrupt records the rising edge, flips the capture polarity, then records the falling edge. The difference is the echo width in microseconds.
4. Distance = echo time x speed of sound / 2.

## Results

Results will be added as they are measured.

### Trigger and echo timing

_Annotated logic analyzer capture: TODO_

### Accuracy vs. tape measure

| True distance (cm) | Mean reading (cm) | Error (cm) | Std. dev. (cm) |
|---|---|---|---|
| 10 | TBD | TBD | TBD |
| 50 | TBD | TBD | TBD |
| 100 | TBD | TBD | TBD |
| 200 | TBD | TBD | TBD |

### Filtering (before / after)

_TBD_

### Timing and resource usage

| Metric | Value |
|---|---|
| Update rate | TBD |
| Measurement jitter | TBD |
| CPU load | TBD |
| Flash / RAM usage | TBD |

## Roadmap

- [x] Toolchain: timer-interrupt LED blink, verified on a logic analyzer
- [x] UART printf over the ST-LINK virtual COM port
- [x] Single HC-SR04 with hardware input capture
- [ ] Annotated capture and accuracy table
- [ ] Median filter and outlier rejection, with before/after numbers
- [ ] Second sensor with staggered triggering (and a crosstalk demonstration)
- [ ] RTOS restructure (sensing, filtering, UI tasks)
- [ ] Servo sweep with angle/distance data
- [ ] Touchscreen radar display
- [ ] Temperature compensation of the speed of sound

## Lessons learned

_Notes on bugs hit and how they were debugged (for example: float printf disabled by default in newlib-nano, logic analyzer sample rate too low for a 10 us pulse, 1.8 V logic levels on this board)._

## Documents

- STM32U5A9J-DK user manual: UM2967
- STM32U5 reference manual: RM0456