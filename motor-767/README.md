# 767 motor control board

NUCLEO-F767ZI (`MB1137`, `STM32F767ZIT6`) firmware for two StepperOnline
`iSV57T-180S` integrated servos: Reel 1 Motor (feed, left) and Reel 2 Motor
(take-up, right). The panel tells it what to do over a
3.3 V UART; this board steps the drive and sends telemetry back. The
firmware is STM32 HAL, in the shape STM32CubeIDE 1.18 expects (`.ioc`,
`.project`, `.cproject`, `Core/`, vendored HAL, CMSIS, and the CubeMX
FreeRTOS middleware). Peripheral setup is `HAL_UART_*`, `HAL_TIM_PWM_*`,
`HAL_TIM_Encoder_*`, `HAL_GPIO_*` and `HAL_GetTick()`. It is not
bare-metal register code. FreeRTOS is the CubeMX CMSIS-RTOS V2 port.
`TIM6` is the HAL time base so SysTick can belong to the kernel.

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

Common-anode, 5 V opto inputs. `PF8`, `PF13`, `PF14`, `PF9`, `PE3`
and `PE4` are 5 V tolerant (DS11532 Table 11). Each drive has **no
enable input**: it is enabled whenever its supply is on, so the
firmware never drives an enable pin. It boots with both reels stopped
(TIM13 and TIM14 off, the PUL and DIR pins open-drain, high-Z, no step
pulses). TIM1 is initialised for lamp testing. `PE9`, `PE11`, `PE13`
and `PE14` boot push-pull low.

| Signal | MCU | Nucleo | Zio J1 | Drive | GPIO |
|---|---|---|---|---|---|
| Reel 1 PUL- | PF8 `TIM13_CH1` AF9 | CN9 pin 24 | — | PUL- | AF open-drain, no pull |
| Reel 1 DIR- | PF13 | CN10 pin 2 | J1-15 | DIR- | output open-drain, no pull |
| Reel 1 ALM+ | PF14 | CN10 pin 8 | — | ALM+, drive plug pin 5, purple | input, pull-up, high = alarm |
| Reel 1 ALM- | GND | CN10 pin 5 | — | ALM-, drive plug pin 6, black. Not the star-ground landing. | ground |
| Reel 2 PUL- | PF9 `TIM14_CH1` | CN9 pin 28 | — | PUL- | AF open-drain, no pull |
| Reel 2 DIR- | PE3 | CN9 pin 22 | — | DIR- | output open-drain, no pull |
| Reel 2 ALM+ | PE4 | CN9 pin 16 | — | ALM+, drive plug pin 5, purple | input, pull-up, high = alarm |
| Reel 2 ALM- | GND | CN9 pin 12 | — | ALM-, drive plug pin 6, black. Not the star-ground landing. | ground |
| +5 V | — | — | — | Both reels' PUL+ and DIR+ on External +5V WAGO, not `CN8-9`. Reel 1 `W018`/`W019`. Reel 2 `W027`/`W028`, red wires. Joanne confirmed Reel 2 at 3:09 PM PT on Jan 1, 2027. Reel 2 steps correctly. | common anode |
| GND | GND | CN7 pin 8 | — | FITTED Jan 1, 2027, 2:37-2:42 PM PT. Star GND WAGO to NUCLEO-F767ZI `CN7-8`. `PINOUT.md` lists `CN7-8` as GND. This replaces the old `J12-2` route on the abandoned carrier. JC-25-5 5 V `-V` and 24 V PSU `-V` go to Star GND WAGO. The 24 V tie was confirmed at 2:48 PM PT as the CAN1 common reference. The 40 V PSU `-V` is still untied. | |

The open-drain pins only sink; External +5V WAGO pulls the opto LED.
Do not enable the internal pull-ups on PUL or DIR, and do not switch
those pins to push-pull. Closed check: `PF8`, `PF13`, `PF9`, and `PE3`
are open-drain with `GPIO_NOPULL`. `motor-767.ioc` lines 175-176,
182-183, 193-194, and 200-201. `MX_GPIO_Init` in `Core/Src/main.c`.
`HAL_TIM_PWM_MspInit` in `Core/Src/stm32f7xx_hal_msp.c` leaves `PF8`
and `PF9` released. `Core/Src/motor_hw.c` keeps `GPIO_NOPULL`.

**Wire move, same session as the flash.** Reel 1 Motor `PUL-` moves
from `CN10-4` (`PE9`) to `CN9-24` (`PF8`). Firmware on this branch
steps Reel 1 only on `CN9-24`. Do the wire move and the flash in the
same session. Keep both the 40 V reel supply and the 24 V tension
supply **off** during the flash. Reel 1 will not step until the wire
is on `CN9-24`. After the move, `CN10-4` / `PE9` is the planned
lamp-driver-revB1 `LAMP1` output. Firmware configures it for
`lamp test 1`. The lamp wires stay PLANNED until Joanne solders them.

Joanne confirmed on Jan 1, 2027 at 2:37-2:42 PM PT that the
single-point star ground is fitted and the machine works normally.
FITTED: JC-25-5 5 V `-V` to Star GND WAGO; Star GND WAGO to
NUCLEO-F767ZI `CN7-8` GND. `PINOUT.md` lists `CN7-8` as GND. That tie
replaces the old `J12-2` route on the abandoned carrier. Chart `W009`
still names F767 Motherboard `J12-2`.

Joanne confirmed at 2:48 PM PT on Jan 1, 2027 that the 24 V PSU `-V`
is wired to Star GND WAGO. That tie is FITTED. It is the CAN1 common
reference between the GL60 II and the `SN65HVD230`. The earlier
2:43 PM PT note that this tie was not fitted is superseded. The star
now has 5 V `-V`, 24 V `-V`, and the `CN7-8` Nucleo GND.

The 40 V PSU `-V` is not tied to the star for now. The lamp driver's
signal grounds will tie it later. Do not add a second tie. Motor
power returns go straight to their own PSU: reel drive Power 2 GND
to the 40 V `-V`, and tension motor XT30 pin 2 to the 24 V `-V`.

Before that fit, Joanne metered at 2:30 PM PT: no continuity and no
voltage difference between the JC-25-5 0 V (`-V`) and Nucleo GND.
That earlier open ground is superseded by the fitted star ground.
`CN10-5` remains the
inner-row GND on UM1974 Table 19 and is the live Reel 1 `ALM-` landing.
`CN10-9` is `PC2`, not ground. `CN10-5` and `CN9-12` are not the
star-ground landing.

Joanne confirmed at 3:09 PM PT on Jan 1, 2027 that Reel 2 Motor Ctrl 1
`PUL+` and Ctrl 3 `DIR+` are wired to the External +5V WAGO with red
wires, same as Reel 1 (`W018`/`W019` for Reel 1, `W027`/`W028` for
Reel 2). The WAGO is fed by the JC-25-5 `+V` (`W004`). Reel 2 steps
correctly. That closes the `PUL+`/`DIR+` 5 V source check.

Open check: alarm verification.

Outboard Zio `J1`–`J4` screw-terminal headers are not populated (owner
decision Dec 28, 2026). ALM wires land on the Nucleo pins directly.

The `iSV57T-180S` alarm output is a sinking open-collector. Reel 1:
**plug pin 5 (`ALM+`) goes to CN10 pin 8** (`PF14`, pull-up, high =
alarm) and **plug pin 6 (`ALM-`) goes to CN10 pin 5** (GND). Reel 2:
**plug pin 5 (`ALM+`) goes to CN9 pin 16** (`PE4`) and **plug pin 6
(`ALM-`) goes to CN9 pin 12** (GND). Drive-end cable colors for this
build: pin 5 `ALM+` = purple, pin 6 `ALM-` = black. The firmware
treats **high as fault**. The `ALM+` label on `PF14` in `motor-767.ioc` is
correct.

**Jan 1 2027 bench status.** Wiring matches the iSV57T manual: sinking, pin 5 purple `ALM+` to the input, pin 6 black `ALM-` to Nucleo GND. `ALM-` must be the Nucleo GND, not the Star GND WAGO. Done on Jan 1: jumper `CN10-8` to `CN10-5` with the ALM wires off reads `alm1=0` and clears LD3, so the Reel 1 input is good; cable continuity was checked and fixed. Current reading for both reels, wired per the manual: both inputs read about 2.8-3 V (`alm=1`) with the drives powered and no drive fault LED, so the alarm is not yet verified working. Reversed wires read `alm1=0` / `alm2=0` even with the 40 V off, so reversed wiring is blind. The older note that Reel 2 alarms either way it is wired is superseded. Next check: read the drive alarm-output setting, Pr4.10 per the review, to confirm in the iSV57T manual or tuning software. Only if a higher pull-up voltage is still needed, change firmware first to set `PF14` and `PE4` to `GPIO_NOPULL` before any external pull-up above 3.3 V (AN4899). Do not use `alm invert` to clear a stuck-high input: invert would make that input look healthy. Until verified, bench work runs with `alm 1 off` / `alm 2 off`; before real film, the alarm must be verified and `REEL_ALARMS_LINKED` set to 1.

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
Do not use `PA6`/`PA7`. Gate Counter Encoder `+5V` and `PUL+`/`DIR+`
come from External +5V WAGO, fed by the 5 V PSU `JCPOWER JC-25-5`.
The Encoder Adapter Board pull-ups go to 5 V; their exact feed point
is not recorded (`W044`). Never join external +5 V to `CN8-9`.
Nucleo USB on before the external 5 V; external 5 V off before
unplugging USB. Encoder `0V` is on Star GND WAGO.

| Encoder | A | B | Z |
|---|---|---|---|
| ENC1 Gate Counter, `TIM3` | PB4 `TIM3_CH1` AF2, CN7-19 | PB5 `TIM3_CH2` AF2, CN7-13 | PD14 `EXTI14`, CN7-16 |
| ENC2 Dancer 1, `TIM4` | PD12 `TIM4_CH1` AF2, CN10-21 | PD13 `TIM4_CH2` AF2, CN10-19 | PD11 `EXTI11`, CN10-23 |
| ENC3 Dancer 2, `TIM8` | PC6 `TIM8_CH1` AF3, CN7-1 | PC7 `TIM8_CH2` AF3, CN7-11 | PB15 `EXTI15`, CN7-3 |

`A-` / `B-` / `Z-` stay heat-shrunk. CALT code `L5` in
`GHS38-06G2500BML5` is a 5 V line driver. Why one revolution counted
3,300 without the 10 kΩ pull-ups is not confirmed. These pins are 5 V
tolerant. ENC1 Z is rising-edge with no internal pull; the Encoder
Adapter Board has the 10 kΩ pull-ups to 5 V; the pull-up feed point is not recorded. ENC2 and ENC3
are removed, and firmware holds `PD12`, `PD13`, `PD11`, `PC6`, `PC7`
and `PB15` with internal pulldowns so those inputs do not float.
`PD11`, `PD14` and `PB15` share `EXTI15_10`.

On-board only:

| Function | Pin | Level |
|---|---|---|
| B1 blue button | PC13 | pressed = high. Clears each reel latch whose alarm input currently reads OK. A reel still in alarm stays latched. With no latch, B1 ramp-stops a running shaft and holds until STOP or PAUSE. |
| LD1 green | PB0 | Fast blink while the panel link is alive, slow blink while waiting for a `PANEL_STATE`. Active high. |
| LD2 blue | PB7 | On while Reel 2 alarm is latched. This replaces the earlier "stepping" use of LD2. |
| LD3 red | PB14 | On while Reel 1 alarm is latched |
| ST-LINK VCP | PD8 TX, PD9 RX (`USART3`, AF7) | 115200 8N1 |

The console prints one status line about four times a second.
Type `help` for the encoder and CAN1 bench commands.

```
LINK PLAY     dir=FWD hz= 6000 rpm= 90.00 frame=12 tension=1 lamp=0 alm=0 fault=0 drop=0 err=0 wind=AA alm1=0 alm2=0 lat1=0 lat2=0 acfg=1N2N
WAIT STOP     dir=FWD hz=    0 rpm=  0.00 frame=0 tension=0 lamp=0 alm=0 fault=0 drop=0 err=0 wind=AA alm1=0 alm2=0 lat1=0 lat2=0 acfg=1N2N
```

`wind` is feed then take-up (`AA`, `AB`, `BA`, `BB`). `alm1` and `alm2` are the raw pin levels (1 = pin high). `lat1` and `lat2` are the latched faults. `alm` and `fault` are 1 when either reel is latched. `acfg` is the alarm config, for example `1N2N`: `N` normal (high = alarm), `I` invert (low = alarm), `X` off.

`REEL_ALARMS_LINKED` in `motion/panel_motor.h` defaults to 0, so a reel alarm stops and latches only that reel. Set it to 1 before real film runs, so one drive fault stops both reels.

Console `alm` prints the config. `alm 2 invert` treats a low Reel 2 pin as alarm. `alm 2 off` ignores Reel 2. The setting is RAM only and returns to both on, normal, at reboot.

`invert` can hide a broken alarm wire. The input has a pull-up, so an unplugged wire reads high. In `normal` that is an alarm. In `invert` it reads as healthy. Find out why the pin is high before using `invert` with film. For the bench, `alm 2 off` is the honest way to ignore a stuck input.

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
stops TIM13, drives DIR, waits at least 1 ms (the drive only needs 5 µs)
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
5. With `REEL_ALARMS_LINKED` at 0, `PF14` stops and latches only Reel 1
   (LD3) and `PE4` stops and latches only Reel 2 (LD2). The other reel
   keeps running. B1 clears each latch whose input now reads OK. Set
   `REEL_ALARMS_LINKED` to 1 before real film runs.
6. B1 while the shaft is moving (or a step is queued) is a local
   ramp-stop. It holds through later PLAY frames until the panel sends
   STOP or PAUSE, so the next run is a new request.
7. A STEP that arrives while the shaft is moving ramp-stops first (the
   panel sends STOP before STEP) and then runs the exact pulse count.
   A duplicate `seq` does nothing.

The frame counter is the signed TIM13 pulse count divided by 250
(host tests use the software account of the same pulses). Telemetry
`fps_x100` is `(step_hz × 100) / 250` (0 when still). `panel_rx` is the
count of good `PANEL_STATE` frames, modulo 256, and it is in every
telemetry frame. STEP, COUNTER_RESET, and a bad CRC do not advance it.
While the panel still hears telemetry but `panel_rx` stops changing for
1 s, it treats the panel-to-motor wire as broken, shows LINK LOST, and
latches STOP. TIM13 runs at `step_hz`. A STEP stays on until the update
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
| `Core/Src/motor_hw.c` | TIM13 and TIM14 pulse output, STEP budget, the open-drain pins, LEDs, the 4 Hz log. |
| `Core/Src/lamp_hw.c` | TIM1 lamp-test PWM, boot-low lamp pins, 2 s cutoff. |
| `Core/Src/encoder_quad.c` | TIM3/TIM4/TIM8 32-bit unwrap, Z-index count, `EXTI15_10`. |
| `Core/Src/console.c` | USART3 bench commands for the three encoders and CAN1. |
| `Core/Src/can_bench.c` | HAL CAN1 start, filter, TX/RX. Boot never transmits. |
| `motion/cubemars_mit.c` | CubeMars MIT pack/unpack. Host-tested. No HAL. |
| `motion/can_cli_parse.c` | CAN CLI ID and hex-byte parsing. Host-tested. No HAL. |
| `Core/Src/main.c` | Clock (HSE bypass, 216 MHz, overdrive), then starts FreeRTOS. |
| `Core/Src/app_freertos.c` | Motion, console, and the reserved tension / camera tasks. |
| `Core/Src/freertos.c` | Stack-overflow hook: cut STEP/DIR, then wait for the IWDG. |
| `Core/Src/stm32f7xx_hal_timebase_tim.c` | TIM6 1 ms HAL tick. |
| `Core/Src/stm32f7xx_hal_msp.c` | USART3, UART4, CAN1, TIM3, TIM4 and TIM8 clocks and pins. |
| `Middlewares/Third_Party/FreeRTOS/` | CubeMX FreeRTOS V10.2.1, CMSIS-RTOS V2, heap 4, GCC Cortex-M7 r0p1. |
| `test/` | Host build of `motion/` (`make test`). |

## FreeRTOS tasks

| Task | Priority | Period | Role |
|---|---|---|---|
| MotionTask | realtime (48) | 1 ms | Panel drain, encoder unwrap, `panel_motor_tick_alarms`, TIM13 and TIM14 apply, lamp-test poll, telemetry, IWDG refresh. |
| CameraTriggerTask | high (40) | 1 ms | Reserved. Does not trigger a camera. |
| TensionTask | above normal (32) | 5 ms | Reserved. Closed-loop tension is not implemented. The simulated 1 s taut delay stays in `panel_motor_tick`. |
| ConsoleTask | normal (24) | 1 ms | USART3 commands, CAN drain, 4 Hz `LINK` line. USART3 TX is interrupt-driven, so a long `enc` or `help` reply does not delay MotionTask. |
| defaultTask | low (8) | 100 ms | CubeMX idle task. |

TIM13 `CH1` on `PF8` makes Reel 1 step pulses. TIM14 `CH1` on `PF9` makes Reel 2
step pulses at the same commanded rate. Both timers are APB1, 108 MHz.
`motor_pwm_1mhz_timing` sets PSC so each still ticks at 1 MHz, so the
commanded step rate is unchanged from the old TIM1 216 MHz path.
TIM1 runs the bench lamp test on `PE9`/`PE11`/`PE13`/`PE14`.
TIM3, TIM4 and TIM8 still count the
encoders. Only ENC1, the Gate Counter Encoder, is still fitted. ENC2 and
ENC3 support stays in the firmware so the existing `enc` lines keep the
same names and fields.

Regenerating from `motor-767.ioc` in STM32CubeMX 6.13 needs the FreeRTOS
CMSIS-RTOS V2 middleware and TIM6 as the time base, both already stored
in the `.ioc`. Keep the 216 MHz HSE clock, CAN1 timing, and the
open-drain PUL/DIR setup in the `USER CODE` sections: a fresh CubeMX
generate rewrites those init functions.

A-wind turns a reel counterclockwise from the front during forward
motion. B-wind turns it clockwise. Reverse flips both. Default is A/A.
`REEL1_DIR_CCW_LEVEL` and `REEL2_DIR_CCW_LEVEL` in `Core/Inc/reel_config.h`
are the DIR levels that produce counterclockwise. Both default to
`GPIO_PIN_RESET`. Jan 1 2027 bench: both reel motors are mounted
shaft-facing opposite the reel face via the belt, so the CCW level is
inverted; verified by Joanne. These levels do not change the frame
counter. If both reels run backwards, flip both levels together. Wind changes are accepted only while stopped.
Reel 2 runs at the same commanded step rate as Reel 1. Diameter
compensation is not in this build.

Console: `wind` prints the current pair. `wind A B` sets feed A and
take-up B while stopped, and answers `wind refused: transport moving`
otherwise. UART4 accepts `LINK_WIND` (`0x13`) and replies `LINK_WIND_ACK`.
The U575 panel ignores those frames.

## Still open

Reel diameter compensation and the dancer loop, the framing motor, a
real dancer arm (this build only simulates the 1 s tension delay), the
preview lamp output, what framing −500..+500 means in steps, and a real
LIMIT input. Both reel motors currently run at the same commanded step
rate.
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
| `can pulse [id] <nm> <ms>` | Stage 4 pulse. Rejects `|nm| > 0.15` or `ms` outside `1..200`. Always sends zero torque after, retries that frame, then Exit Motor Mode if needed. Prints the GL60 II MIT position before and after. ENC3 is no longer fitted, so this command does not use `enc 3`. |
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
quickly. LD3 on means Reel 1 is latched. LD2 on means Reel 2 is latched.
Press B1 to clear each latch whose alarm input now reads OK. B1 also
stops a reel that is still running.

## Bench test after this FreeRTOS build

Do not flash until Jo says so. Keep both the 40 V reel supply and the 24 V tension supply off while flashing.

The Reel 1 `PUL-` wire move and this flash happen in the same session.
Keep 40 V and 24 V off during the flash. Move Reel 1 `PUL-` from
`CN10-4` to `CN9-24` before applying motor power. Reel 1 will not step
until that wire is on `CN9-24`.

1. Build `make -C motor-767` and flash only when asked.
2. Open COM3 at 115200 8N1. Confirm the boot line, `WAIT STOP`, and the
   4 Hz `LINK`/`WAIT` line.
3. Type `help`, `enc`, and `enc 1`. ENC1 is the Gate Counter Encoder.
   `enc 2` and `enc 3` still print; those encoders are no longer fitted.
4. While the shaft is stopped, type `enc` and confirm the 4 Hz line
   keeps coming. The reply must not freeze LD1.
5. With the 40 V reel supply and the 24 V tension supply still off, send panel STOP / PLAY frames or use the panel.
   PLAY must not start pulses until tension is taut and the lamp is off.
6. With the 40 V reel supply and the 24 V tension supply on and the film clear, PLAY at 6 fps and 24 fps, then STOP.
   Confirm direction and ramp. LD2 is Reel 2's latched alarm, not stepping.
7. Trip Reel 1 (`PF14`). LD3 must light and TIM13 must stop. With
   `REEL_ALARMS_LINKED` at 0, TIM14 may keep running. Trip Reel 2 (`PE4`).
   LD2 must light and TIM14 must stop. B1 clears a latch only after that
   reel's input reads OK, and B1 stops any reel that is still running.
8. Unplug the panel UART. The shaft must ramp-stop within 1 s and stay
   stopped after the link returns until STOP, then a new PLAY.
9. After the Reel 1 wire is on `CN9-24` and one lamp is soldered, with
   motors stopped, type `lamp test 1` (or 2, 3, 4). The firmware sends
   20 µs pulses at 500 Hz for 2 seconds, then prints `pulses=` and turns
   the output off. `lamp stop` cuts it sooner. This reports pulses sent.
   It does not confirm the lamp lit. Do not run a lamp test while a reel
   or tension motor is moving.

## Rollback

1. Keep the last known-good image: PR #14 commit `024ca260`, or the
   23 Dec flash `3cdedfee` if that is the image still on the board.
2. Flash that `.bin` / `.elf` with STM32CubeProgrammer or the ST-LINK
   drag-and-drop, with the 40 V reel supply and the 24 V tension supply off.
3. Confirm `WAIT STOP` on COM3 and that PLAY still needs tension and
   lamp-off.
4. Rolling back to a TIM1 / `CN10-4` image also needs the Reel 1 `PUL-`
   wire back on `CN10-4`. This branch does not change
   `common/link_protocol.h`.
