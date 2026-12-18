# 767 motor control board

First hardware test for the film-transport motor board: a NUCLEO-F767ZI
(`MB1137`, `STM32F767ZIT6`) driving one StepperOnline `iSV57T-180S`
integrated servo. The firmware is STM32 HAL, generated in the shape
STM32CubeIDE 1.18 expects (`.ioc`, `.project`, `.cproject`, `Core/`,
vendored HAL and CMSIS). It is not bare-metal register code.

This build is the bench cycle only ("motor blinky"). It does not speak
the panel link yet. The ramp, direction and fault rules live in
`motion/`, with no STM32 types, so the next change can include
`../common/link_protocol.h` and command the same struct.

## Open and build in STM32CubeIDE 1.18

1. Install STM32CubeIDE **1.18.0** (it brings the ARM GCC toolchain).
2. **File → Import → General → Existing Projects into Workspace**.
3. Select the directory `motor-767/STM32CubeIDE` (the one that contains
   `.project`). The project name is `motor-767`.
4. **Project → Build Project**. Debug is `-Og`, Release is `-Os`.
   The linker script is `STM32CubeIDE/STM32F767ZITX_FLASH.ld`.
5. Debug with the ST-LINK launch `motor-767.launch` (SWD, stop at
   `main`). Serial output is the ST-LINK virtual COM port,
   **115200 8N1**.

`motor-767.ioc` is linked into the project. Open it to see the pinout.
The C sources are the ones that run. CubeMX code generation would
rewrite `Core/Src/main.c`; `motion/` is outside that path. Keep user
code inside the `USER CODE` marks if you regenerate.

The HAL in `Drivers/` is STM32F7xx HAL **V1.3.4** and CMSIS device
**V1.2.11** (the drivers Cube firmware package F7 V1.17.4 ships).

Command-line check, same sources, `arm-none-eabi-gcc`:

```sh
make -C motor-767          # build/motor-767.elf / .bin / .hex
make -C motor-767 test     # host tests of the cycle and the PWM math
```

## Wiring

Common-anode, 5 V opto inputs. `PE9`, `PF13` and `PF14` are 5 V
tolerant (DS11532 Table 11). The drive has **no enable input**: it is
enabled whenever its supply is on, so the firmware never drives an
enable pin. It boots with the motor stopped.

| Signal | MCU | Nucleo | Zio J1 | Drive | GPIO |
|---|---|---|---|---|---|
| PUL- | PE9 `TIM1_CH1` | CN10 pin 4 | J1-13 | PUL- | AF open-drain, no pull |
| DIR- | PF13 | CN10 pin 2 | J1-15 | DIR- | output open-drain, no pull |
| ALM+ | PF14 | CN10 pin 8 | J1-18 | ALM+ | input, pull-up |
| +5 V | — | — | — | PUL+ and DIR+ tied to the drive +5 V | common anode |
| GND | GND | CN10 pin 9 or CN11 | — | ALM- and the signal ground | |

Join the Nucleo ground to the drive signal ground. The open-drain pins
only sink; the drive's +5 V pulls the opto LED. Do not enable the
internal pull-ups on PUL or DIR, and do not switch those pins to
push-pull.

`ALM` is open-collector, closed (low) when the drive is healthy and
open when it is in fault. With `ALM-` at ground and the pin pulled up,
**high means fault**.

On-board only:

| Function | Pin | Level |
|---|---|---|
| B1 blue button, start/stop | PC13 | pressed = high, ~30 ms debounce |
| LD1 green heartbeat | PB0 | 1 Hz (500 ms on / 500 ms off), active high |
| LD2 blue running | PB7 | on while the bench cycle is in progress |
| LD3 red fault | PB14 | latched ALM, active high |
| ST-LINK VCP | PD8 TX, PD9 RX (`USART3`, AF7) | 115200 8N1 |

The log line is the phase, direction, step rate, rpm, live ALM and the
latch. It prints on every change and at least every 250 ms:

```
RUN       dir=FWD hz=2000 rpm=30.00 alm=0 fault=0
```

## What it does

Power-up and reset leave the motor **stopped**: TIM1 PWM is not
started, and `PE9` and `PF13` are open-drain released (Hi-Z). LD2 is
off.

**B1** starts a gentle cycle at **30 rpm** (2000 steps/s at 4000
pulses/rev):

1. 1.0 s linear ramp up, forward
2. 3 s forward
3. 1.0 s linear ramp down
4. 1 s pause
5. 1.0 s linear ramp up, reverse
6. 3 s reverse
7. 1.0 s linear ramp down
8. 1 s pause
9. repeat from 1

**B1** again, at any point, is a 1.0 s linear ramp to a stop. The
cycle does not continue. If the shaft is already still (pause or
direction setup), it stops on that press.

Pulses are **TIM1_CH1** hardware PWM, auto-reload and compare preload
on, about 50% duty. The active (sinking) half is at least 10 µs. The
drive's own minimum is 2.5 µs; at 2000 Hz the pulse is 250 µs.
Direction is changed only while pulses are stopped, and pulses stay
off for at least 1 ms afterwards (the pause between directions is a
full second). Forward leaves the DIR opto off (pin released). Reverse
sinks DIR. Swap `DIR_LEVEL_FWD` / `DIR_LEVEL_REV` in
`Core/Src/motor_hw.c` if the shaft runs the wrong way.

**ALM high** cuts the pulses on that same millisecond and latches LD3.
B1 clears the latch only after ALM is low again, and the motor stays
stopped until the *next* B1 press. An ALM that is already high at boot
latches immediately; the cycle will not start.

## DIP switches and rpm

The `iSV57T-180S` pulse-per-revolution DIP (SW1–SW4) selects how many
step pulses make one shaft revolution. This test assumes the factory
**4000 pulses/rev** setting. Leave the switches there.

```
step Hz = RPM × pulses/rev / 60
30 × 4000 / 60 = 2000 Hz
```

`MOTOR_PULSES_PER_REV` and `MOTOR_TARGET_STEP_HZ` in
`motion/motor_cycle.h` are that pair. If the DIP is moved, change
`MOTOR_PULSES_PER_REV` to the new value and set the step rate to
`RPM × pulses/rev / 60` (still an integer here: 30 rpm lands on a
whole number of hertz for the usual DIP positions). The serial rpm
figure is `step_Hz × 60 / pulses_per_rev`, so a wrong constant shows
up as the wrong rpm on the console even though the shaft speed
follows the real DIP.

The drive manual's switch table is the list of which SW1–SW4 pattern
is 4000. This firmware does not read the switches.

## Where the code sits

| Path | Role |
|---|---|
| `motion/motor_cycle.c` | Ramp, pause, reverse, button debounce, ALM latch. No HAL. |
| `motion/motor_pwm.c` | 16-bit PSC/ARR/CCR for ~50% duty and a minimum pulse width. No HAL. |
| `Core/Src/motor_hw.c` | TIM1, the open-drain pins, LEDs, the 250 ms log. |
| `Core/Src/main.c` | Clock (HSE bypass, 216 MHz, overdrive), CubeMX-style init, 1 ms loop. |
| `test/` | Host build of `motion/` (`make test`). |

`main` calls `motor_cycle_tick()` once per millisecond with the raw
button and ALM levels, then `motor_hw_apply()`. A later link task
should call into this same struct (treat `pulses_enabled` as the MOTOR
flag, and a lost link as the B1 stop). It should use a USART other
than USART3: USART3 is the ST-LINK console.

## The panel link (not in this build)

`../common/link_protocol.h` is the contract. Include it, do not copy
it. Bump `LINK_PROTOCOL_VERSION` if the meaning of a field changes.

- 3.3 V UART, 115200 8N1, TX and RX crossed, grounds joined. The
  panel's pins: TX = PC10 (CN8 pin 6), RX = PC11 (CN8 pin 8), GND
  (CN8 pin 11).
- Frame: `0xA5 | type | len | payload | crc8` (CRC-8, polynomial 0x07,
  init 0, over type, len and payload; `link_crc8()`). Little-endian.
  Ignore unknown types and extra payload bytes.

What the panel sends:

| Type | When | Payload |
|---|---|---|
| `0x10` PANEL_STATE | every 200 ms and on every change | version, transport, framing (-500..+500), exposure (0..1000 = 0-100 %), flags (bit 0 tension, bit 1 preview lamp), fps_set (run speed chosen on the panel: 6, 12, 16, 18 or 24) |
| `0x11` STEP | once per step press | seq (counts up; a repeat is a duplicate), frames (+1 / -1) |

What the motor board must send:

| Type | When | Payload |
|---|---|---|
| `0x80` TELEMETRY | about 10 times a second | version, transport (what it is actually doing), flags, frame counter (i32), fps x 100 |

Telemetry flags, shown on the panel as lamps: bit 0 MOTOR, bit 1
PREVIEW, bit 2 TENSION, bit 3 LIMIT. Transport values: 0 stop, 1 pause,
2 play, 3 play reverse, 4 fast forward, 5 fast reverse.

Rules the motor board must keep once the link exists (the panel already
does; this blinky does not, because nothing is talking to it):

1. The film moves only while tension is on and the preview lamp is off.
   Ignore play, fast wind and STEP otherwise.
2. When tension goes off, or the preview lamp goes on, stop the transport.
3. If no PANEL_STATE arrives for 1 s (`LINK_LOSS_MS`), stop the transport.
4. Run PLAY (forward and reverse) at fps_set, or as close below it as the
   film allows, and report the real speed in TELEMETRY fps. fps_set is also
   the speed to write into the video output metadata (to be designed).
5. Set the TENSION flag only once the film is actually taut (the panel shows
   "TENSIONING" until then), and clear it when tension is released.

`../panel/pc/machine-sim.ps1` is a PC stand-in for this board. It shows the
expected behaviour: the frame counter at the chosen fps (8x for fast wind),
tension taking a second to come up, and the rules above.

## Still open

This blinky settles the board (NUCLEO-F767ZI), the first drive
(iSV57T-180S on PE9 / PF13 / PF14), and a bench ramp. USART3 is the
ST-LINK console, so the panel link still needs its own UART. Also
still open: feed and take-up motors, the framing motor, dancer-arm
tension, the preview lamp, frame counting, what framing -500..+500
means in steps, and how a film-break or stall is reported.

## Bench notes

The drive can move as soon as its DC supply is on. Bring the Nucleo up
first, confirm the console says `STOPPED` and LD2 is off, then apply
motor power. LD1 should blink at 1 Hz either way. Press B1 only when
the shaft is free to turn. LD3 on means the drive has reported a fault
and the pulses are cut.
