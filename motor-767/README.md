# 767 motor control board

NUCLEO-F767ZI (`MB1137`, `STM32F767ZIT6`) firmware for one StepperOnline
`iSV57T-180S` integrated servo. The panel tells it what to do over a
3.3 V UART; this board steps the drive and sends telemetry back. The
firmware is STM32 HAL, in the shape STM32CubeIDE 1.18 expects (`.ioc`,
`.project`, `.cproject`, `Core/`, vendored HAL and CMSIS). Peripheral
setup is `HAL_UART_*`, `HAL_TIM_PWM_*`, `HAL_TIM_Encoder_*`, `HAL_GPIO_*`
and `HAL_GetTick()`. It is not bare-metal register code.

`motion/` has no STM32 types. It includes `../../common/link_protocol.h`
directly (the same header the panel builds) and is what
`make -C motor-767 test` runs on the host.

## Open and build in STM32CubeIDE 1.18

1. Install STM32CubeIDE **1.18.0** (it brings the ARM GCC toolchain).
2. **File → Import → General → Existing Projects into Workspace**.
3. Select the directory `motor-767/STM32CubeIDE` (the one that contains
   `.project`). The project name is `motor-767`.
4. **Project → Build Project**. Debug is `-Og`, Release is `-Os`.
   The linker script is `STM32CubeIDE/STM32F767ZITX_FLASH.ld`.
   New sources under `Core/` and `motion/` are picked up by the linked
   folders; they do not need a separate source-list edit.
5. Debug with the ST-LINK launch `motor-767.launch` (SWD, stop at
   `main`). The debug console is the ST-LINK virtual COM port,
   **115200 8N1** (`USART3` on `PD8`/`PD9`).

`motor-767.ioc` is linked into the project. Open it to see the pinout.
The C sources are the ones that run. CubeMX code generation would
rewrite `Core/Src/main.c`; `motion/` is outside that path. Keep user
code inside the `USER CODE` marks if you regenerate.

The HAL in `Drivers/` is STM32F7xx HAL **V1.3.4** and CMSIS device
**V1.2.11** (the drivers Cube firmware package F7 V1.17.4 ships).

Command-line check, same sources, `arm-none-eabi-gcc`:

```sh
make -C motor-767          # build/motor-767.elf / .bin / .hex
make -C motor-767 test     # host tests of the link and the motion
```

## Wiring

Common-anode, 5 V opto inputs. `PE9`, `PF13` and `PF14` are 5 V
tolerant (DS11532 Table 11). The drive has **no enable input**: it is
enabled whenever its supply is on, so the firmware never drives an
enable pin. It boots with the motor stopped (TIM1 off, `PE9` and
`PF13` open-drain, high-Z, no step pulses).

| Signal | MCU | Nucleo | Zio J1 | Drive | GPIO |
|---|---|---|---|---|---|
| PUL- | PE9 `TIM1_CH1` | CN10 pin 4 | J1-13 | PUL- | AF open-drain, no pull |
| DIR- | PF13 | CN10 pin 2 | J1-15 | DIR- | output open-drain, no pull |
| ALM | PF14 | CN10 pin 8 | J1-18 | see below | input, pull-up |
| +5 V | — | — | — | PUL+ and DIR+ tied to the drive +5 V | common anode |
| GND | GND | CN10 pin 5 (inner row) | — | signal ground | |

Join the Nucleo ground to the drive signal ground. The open-drain pins
only sink; the drive's +5 V pulls the opto LED. Do not enable the
internal pull-ups on PUL or DIR, and do not switch those pins to
push-pull.

Signal ground is **CN10 pin 5**, the inner-row GND, not CN10 pin 9.

On the bench the ALM pair at the motor plug is swapped from the first
drawing: **plug pin 6 goes to CN10 pin 8** (`PF14`) and **plug pin 5
goes to CN10 pin 5** (GND). With that wiring the pin is low while the
drive is healthy and high when it latches a fault (open collector,
internal pull-up). The firmware treats **high as fault**.

### Panel link

`UART4`, AF8, 115200 8N1, no flow control, 3.3 V. Three wires to the
panel Nucleo, TX and RX crossed:

| Motor | Nucleo | Connects to the panel |
|---|---|---|
| UART4 TX `PC10` | CN8 pin 6 | CN8 pin 8 (`PC11` RX) |
| UART4 RX `PC11` | CN8 pin 8 | CN8 pin 6 (`PC10` TX) |
| GND | CN8 pin 11 | CN8 pin 11 |

`USART3` stays the ST-LINK console. Do not put the panel on it.

### Quadrature encoders

Three `CALT GHS38-06G2500BML5` encoders, 2500 PPR, 10,000 counts/rev
in 4× quadrature (`TIM_ENCODERMODE_TI12`, filter 4). `JP6` stays ON.
Do not use `PA6`/`PA7`. Three encoders need the external 5 V rail;
USB cannot supply all three.

| Encoder | A | B | Z |
|---|---|---|---|
| ENC1 Gate Counter, `TIM3` | PB4 `TIM3_CH1` AF2, CN7-19 | PB5 `TIM3_CH2` AF2, CN7-13 | PD14 `EXTI14`, CN7-16 |
| ENC2 Dancer 1, `TIM4` | PD12 `TIM4_CH1` AF2, CN10-21 | PD13 `TIM4_CH2` AF2, CN10-19 | PD11 `EXTI11`, CN10-23 |
| ENC3 Dancer 2, `TIM8` | PC6 `TIM8_CH1` AF3, CN7-1 | PC7 `TIM8_CH2` AF3, CN7-11 | PB15 `EXTI15`, CN7-3 |

`A-` / `B-` / `Z-` stay heat-shrunk. The BML5 outputs are push-pull
5 V; these pins are 5 V tolerant. Z inputs are rising-edge, no pull.
`PD11`, `PD14` and `PB15` share `EXTI15_10`.

On-board only:

| Function | Pin | Level |
|---|---|---|
| B1 blue button | PC13 | pressed = high. Clears a latched ALM once `PF14` is low, and ramp-stops a running shaft. The shaft stays stopped until the panel sends STOP (or PAUSE) and then a new run. |
| LD1 green | PB0 | Fast blink while the panel link is alive, slow blink while waiting for a `PANEL_STATE`. Active high. |
| LD2 blue | PB7 | On while the motor is stepping |
| LD3 red | PB14 | On while an ALM fault is latched |
| ST-LINK VCP | PD8 TX, PD9 RX (`USART3`, AF7) | 115200 8N1 |

The console prints one status line about four times a second.
Type `help` for the encoder and CAN1 bench commands.

```
LINK PLAY     dir=FWD hz= 6000 rpm= 90.00 frame=12 tension=1 lamp=0 alm=0 fault=0
WAIT STOP     dir=FWD hz=    0 rpm=  0.00 frame=0 tension=0 lamp=0 alm=0 fault=0
```

`LINK` / `WAIT` is the panel link. `tension` is the simulated taut
flag (not merely the panel's request). `lamp` is the preview lamp.

## What it does

Power-up and reset leave the motor **stopped**. Nothing moves until a
live panel says the film is taut, the preview lamp is off, and there
is no ALM fault.

The panel link is `common/link_protocol.h` version 1. Frames are
`0xA5 | type | len | payload | crc8` (CRC-8, polynomial 0x07, init 0,
over type, len and payload; little-endian; `len` at most 32). Unknown
types and extra payload bytes are ignored. A bad CRC, an illegal
length, or a UART overrun/framing error resynchronises the parser and
rearms `HAL_UART_Receive_IT`, so a noisy plug-in cannot wedge RX.

| Type | Direction | Payload |
|---|---|---|
| `0x10` PANEL_STATE | panel → motor, every 200 ms and on change | version, transport, framing (−500..+500), exposure (0..1000), flags, fps_set |
| `0x11` STEP | panel → motor, once per step press | seq, frames (`int8`, ±1..±100). A repeated seq is a duplicate. |
| `0x12` COUNTER_RESET | panel → motor, when the counter is held for 1 s | seq. The panel sends each reset three times; a repeated seq is ignored. The frame counter becomes 0 at the current position and counting continues from there. |
| `0x80` TELEMETRY | motor → panel, every 100 ms | version, transport, flags, frame (`int32`), fps × 100, `panel_rx` (`u8`) |

`PANEL_STATE` flags: bit 0 tension request, bit 1 preview lamp.
`fps_set` must be 6, 12, 16, 18 or 24; anything else is run as 24.
Telemetry flags: bit 0 MOTOR (stepping), bit 1 PREVIEW, bit 2 TENSION
(taut), bit 3 LIMIT (always 0 until a real end-stop exists). Transport
values: 0 stop, 1 pause, 2 play, 3 play reverse, 4 fast forward,
5 fast reverse. Pause is reported when that is what the panel asked
and the shaft is still; otherwise a still shaft reports stop.

Scaling at 4000 pulses/rev, `PULSES_PER_FRAME` 250 (16 frames/rev):

| Command | Step rate |
|---|---|
| PLAY / PLAY_REV | `fps_set × 250` Hz. 6 fps = 1500 Hz = 22.5 rpm. 24 fps = 6000 Hz = 90 rpm. |
| FAST_FWD / FAST_REV | 4 × that rate (`FAST_WIND_MULTIPLIER`), capped at 24000 Hz (360 rpm). |
| STEP | exactly `\|frames\| × 250` pulses at 1500 Hz, in the requested direction. |

The rate ramps at 6 Hz per millisecond from a 16 Hz floor (the 1 MHz
step clock's slowest 16-bit period). 24 fps play reaches speed in about
one second; fast wind takes four. Reversing always ramps to 0 Hz,
stops TIM1, drives DIR, waits at least 1 ms (the drive only needs 5 µs)
and then ramps up the other way. DIR never changes while pulses are running.

Bench rules (`BENCH_SIM_TENSION` is 1; there is no dancer input yet):

1. The film moves only while tension is taut and the preview lamp is off.
2. When the panel asks for tension, the taut flag comes on after
   **1000 ms** (the same delay as `panel/pc/machine-sim.ps1`). Clearing
   tension drops the flag on that tick and ramp-stops.
3. Preview lamp on ramp-stops immediately and refuses play, fast wind
   and STEP.
4. No valid `PANEL_STATE` for **1000 ms** (`LINK_LOSS_MS`) ramp-stops
   and clears the simulated tension. The stop stays latched, including
   across a reset: when `PANEL_STATE` returns, the old transport does
   not resume. The shaft moves again only after a later frame whose
   transport is STOP (the panel sends that after a link loss; the
   operator then presses play). Turning the preview lamp on, or
   releasing tension, while the panel is asking for play or fast wind
   latches the same way, even if the shaft has not started yet. Lamp
   off or tension back on does not resume that request. The tension
   timer starts again once the link is back.
5. `PF14` high stops TIM1 on that tick (no ramp), latches `fault`, and
   lights LD3. B1 clears the latch only after `PF14` is low again, and
   the motor stays stopped.
6. B1 while the shaft is moving (or a step is queued) is a local
   ramp-stop. It holds through later PLAY frames until the panel sends
   STOP or PAUSE, so the next run is a new request.
7. A STEP that arrives while the shaft is moving ramp-stops first (the
   panel sends STOP before STEP) and then runs the exact pulse count.
   A duplicate `seq` does nothing.

The frame counter is the signed TIM1 pulse count divided by 250
(host tests use the software account of the same pulses). Telemetry
`fps_x100` is `(step_hz × 100) / 250` (0 when still). `panel_rx` is the
count of good `PANEL_STATE` frames, modulo 256, and it is in every
telemetry frame. STEP, COUNTER_RESET, and a bad CRC do not advance it.
While the panel still hears telemetry but `panel_rx` stops changing for
1 s, it treats the panel-to-motor wire as broken, shows LINK LOST, and
latches STOP. TIM1 runs at `step_hz`. A STEP stays on until the update
IRQ has counted `|frames| × 250` pulses; the last period is blanked so
the stop does not leave a short extra pulse.

## DIP switches and rpm

This build assumes the factory **4000 pulses/rev** setting (SW1–SW4).
Leave the switches there. The console rpm figure is
`step_Hz × 60 / pulses_per_rev`.

```
step Hz = fps × 250
rpm     = step_Hz × 60 / 4000
```

`MOTOR_PULSES_PER_REV` in `motion/panel_motor.h` is that DIP value.
The firmware does not read the switches.

## Where the code sits

| Path | Role |
|---|---|
| `motion/link_frame.c` | CRC-8 frames: chunked parse, resync, encode. No HAL. |
| `motion/panel_motor.c` | Link timeout, tension timer, ramps, STEP budget, ALM latch, telemetry fields. No HAL. |
| `motion/motor_pwm.c` | 16-bit PSC/ARR/CCR for ~50% duty and a minimum pulse width. No HAL. |
| `motion/gate_z.c` | Z-index latch and 500-count ringing blanking. No HAL. |
| `Core/Src/panel_link.c` | UART4 ring, `HAL_UART_Receive_IT`, error rearm, telemetry TX. |
| `Core/Src/motor_hw.c` | TIM1 pulse count and STEP budget, the open-drain pins, LEDs, the 4 Hz log. |
| `Core/Src/encoder_quad.c` | TIM3/TIM4/TIM8 32-bit unwrap, Z-index count, `EXTI15_10`. |
| `Core/Src/console.c` | USART3 bench commands for the three encoders and CAN1. |
| `Core/Src/can_bench.c` | HAL CAN1 start, filter, TX/RX. Boot never transmits. |
| `motion/cubemars_mit.c` | CubeMars MIT pack/unpack. Host-tested. No HAL. |
| `motion/can_cli_parse.c` | CAN CLI ID and hex-byte parsing. Host-tested. No HAL. |
| `Core/Src/main.c` | Clock (HSE bypass, 216 MHz, overdrive), 1 ms loop. |
| `Core/Src/app_loop.c` | Shared 1 ms transport service for the main loop and console waits. |
| `Core/Src/stm32f7xx_hal_msp.c` | USART3, UART4, CAN1, TIM3, TIM4 and TIM8 clocks and pins. |
| `test/` | Host build of `motion/` (`make test`). |

Forward leaves the DIR opto off (pin released). Reverse sinks DIR.
Swap `DIR_LEVEL_FWD` / `DIR_LEVEL_REV` in `Core/Src/motor_hw.c` if the
shaft runs the wrong way, and only while pulses are off.

## Still open

Feed and take-up motors, the framing motor, a real dancer arm (this
build only simulates the 1 s tension delay), the preview lamp output,
what framing −500..+500 means in steps, and a real LIMIT input.
`BENCH_SIM_TENSION` in `motion/panel_motor.h` is the switch for the
simulated taut delay.

## Encoder bench commands

USART3, 115200 8N1. These commands do not go out on UART4.

| Command | What it prints |
|---|---|
| `help` | command list |
| `enc` | all three encoders: `ENC1 (gate)`, `ENC2 (dancer1)`, `ENC3 (dancer2)` |
| `enc 1` / `enc 2` / `enc 3` | one encoder: `pos`, `raw_cnt`, `z_count`, `last_z_pos`, `counts_per_rev`, `rpm` |
| `enc stream` or `enc watch` | all three at 8 Hz |
| `enc stream 1` / `2` / `3` | one encoder at 8 Hz |
| `enc stop` | stop the live print. Any key also stops it |
| `enc zero` | set `pos` and `z_count` to 0 on all three |
| `enc zero 1` / `2` / `3` | zero one encoder |
| `can status` | CAN1 HAL state, 1 Mbit/s bitrate, `tx_count`, `rx_count`, `hal_err`, ESR flags, last RX |
| `can scan` | Exit Motor Mode probe of IDs `0x01`..`0x10` |
| `can enable [id]` | Enter Motor Mode, default `0x01` |
| `can disable [id]` | Exit Motor Mode, default `0x01` |
| `can zero [id]` | Zero Position, default `0x01` |
| `can pulse [id] <nm> <ms>` | Stage 4 pulse. Rejects `|nm| > 0.15` or `ms` outside `1..200`. Always sends zero torque after |
| `can raw <id> <b0> .. <b7>` | one raw 8-byte standard frame. Data bytes are hex, with or without `0x`. Not torque-capped; `can pulse` is the 0.15 N·m limit |

`pos` is the unwrapped signed 32-bit count. `raw_cnt` is the 16-bit
timer counter. One full shaft turn is `±10000` counts. The first Z
pulse after boot or `enc zero` only latches `last_z_pos`; the next Z
fills `counts_per_rev`. After a latched Z, further index edges closer
than `GATE_ENC_Z_MIN_COUNTS` (500) are treated as ringing and ignored.
While `enc stream` is running, the 4 Hz motor status line pauses so
the two printers do not mix.

CAN1 uses `PD0` RX (`CN9-25`) and `PD1` TX (`CN9-27`) through an
`SN65HVD230` at 1 Mbit/s. `PCLK1` is 54 MHz, so the HAL timing is
Prescaler 3, BS1 14 TQ, BS2 3 TQ, SJW 1 TQ, sample point 83.33%.
Boot starts CAN1 in Normal mode and never sends an enable or torque
frame. Live GL60 II flash ranges are `P_MAX = ±12.5 rad`,
`V_MAX = ±30 rad/s`, `T_MAX = ±10 N·m`. MIT torque uses
`t_ff = (int)((nm + 10) * 4096 / 20)`. `0 N·m` is `0x800`,
`+0.03 N·m` is `0x806`, `-0.03 N·m` is `0x7F9`.
`can raw` can send any MIT torque frame in that ±10 N·m map. Only
`can pulse` enforces the 0.15 N·m bench cap.

The GL II parameter page has a `CAN Timeout` field. CubeMars GL II
parameter screenshots show `CAN Timeout: 0`. On related CubeMars
drivers, `0` disables the communication-loss timeout. This repo's
live S-Link read recorded `P_MAX` / `V_MAX` / `T_MAX`; it did not
record Joanne's `CAN Timeout` value. Until that field is read, do
not assume a mid-pulse Nucleo reset will drop take-up torque.

## Bench notes

The drive can move as soon as its DC supply is on. Bring the Nucleo up
first, confirm the console says `WAIT` and `STOP` with LD2 off, then
apply motor power. LD1 blinks slowly until the panel link is up, then
quickly. LD3 on means the drive has reported a fault and the pulses
are cut; press B1 only after the ALM pin has gone low.
