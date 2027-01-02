# PINOUT.md

Single source of truth for the pinout of both boards in this repo:

- **NUCLEO-F767ZI** (motor controller) — owned by **Grok / Scanner Build Lab**
- **NUCLEO-U575ZI-Q** (front panel) — owned by **Claude**

## Standing rule

Both agents read `PINOUT.md` before assigning any pin, drawing any wiring diagram, or changing a peripheral pinout.

Any change to a pin, jumper, splitter, or power connection on either board updates `PINOUT.md` in the same pull request. A pull request that changes one of those and leaves this file stale is not ready to merge (`REVIEWING.md`).

Connector numbers below were checked against the firmware in this repo and, for the F767, against ST **UM1974 Rev 11** Table 19 (NUCLEO-F746ZG / NUCLEO-F756ZG / NUCLEO-F767ZI). A Zio pin that is not in those sources is marked **`TBD (verify)`**. Nothing in this file is a guessed connector number.

5 V tolerance and alternate functions for the F767 come from ST **DS11532 Rev 9** Table 11 (I/O structure) and Table 13 (alternate-function mapping). `FT` is 5 V tolerant. `TTa` is 3.3 V only.

---

## 1. NUCLEO-F767ZI (Motor Controller — Grok / Scanner Build Lab)

### Board and flashing identity

| Item | Value |
|---|---|
| Board | NUCLEO-F767ZI, MB1137, STM32F767ZIT6 |
| Owner | Grok / Scanner Build Lab |
| ST-LINK serial | `066EFF485753667187252835` |
| Device ID | `0x451` |
| Virtual COM port | `COM3`, 115200 8N1 (`USART3` on `PD8` TX / `PD9` RX) |
| Firmware | STM32 HAL + STM32CubeIDE / CubeMX only. No bare-metal register code. Project: `motor-767/` (`motor-767.ioc`). |

### Physical board constraints

**ST morpho headers `CN11` and `CN12` are unpopulated PCB pads** (no header pins soldered). UM1974 §7.15 ships these as male-header footprints, off by default.

**All bench wiring uses the populated ST Zio female headers `CN7`, `CN8`, `CN9`, and `CN10` only.**

**Outboard Zio `J1`–`J4` screw-terminal headers are not populated** (owner decision Dec 28, 2026). ALM wires land on the Nucleo pins directly: Reel 1 `ALM+` on `CN10-8`, Reel 1 `ALM-` on `CN10-5`, Reel 2 `ALM+` on `CN9-16`, Reel 2 `ALM-` on `CN9-12`. They do not land on `J1-18` or on the Star GND WAGO.

### Jumpers and do-not-use pins

- **`JP6` stays ON.** Ethernet RMII on `PA7` is preserved. UM1974 Table 11: `PA7` is Ethernet “RMII RX Data Valid”, and `JP6` ON is the Ethernet configuration. DS11532 Table 13 calls the same alternate function `ETH_RMII_CRS_DV` (AF11). UM1974 Table 19 footnote 2: with `JP6` ON, `PA7` is also tied to `CN9` pin 15. Encoder 1 does not use `PA7`, `CN7-14`, or `CN9-15`. The Gate Counter Encoder needs **zero jumper changes**.
- **`PA6` (`CN7-12`) and `PA7` (`CN7-14`) are no longer used by Encoder 1.** `PA7` stays with Ethernet while `JP6` is ON.
- **`CN7-10` (`PA5`, D13) is `TTa` — 3.3 V only. Do not use it for 5 V signals.** DS11532 Table 11. Default solder bridges leave the green LED on `PB0` (`SB120` ON, `SB119` OFF), so `PA5` is not the LED, and it is still forbidden for 5 V.
- **`CN10-9` is `PC2` (A7), not ground.** UM1974 Table 19 lists inner-row GND on **`CN10-5`**, and also on `CN10-17`, `CN10-22`, and `CN10-27`. This file lists `CN7-8` as GND. Joanne confirmed on Jan 1, 2027 at 2:37-2:42 PM PT that Star GND WAGO is fitted to NUCLEO-F767ZI `CN7-8`. That tie replaces the old `J12-2` route on the abandoned carrier. Reel 1 Motor `ALM-` (drive plug pin 6) lands on `CN10-5`. `CN10-5` is not the star-ground landing.
- Do not wire the morpho pads.

### Power and splitters (live bench)

SBL-WIR-012 v2.0 is the current wiring chart. Joanne confirmed on Dec 27, 2026 that `PUL+` and `DIR+` are connected to 5 V from the WAGO connectors. Joanne confirmed at 3:09 PM PT on Jan 1, 2027 that Reel 2 Motor Ctrl 1 `PUL+` and Ctrl 3 `DIR+` are wired to the External +5V WAGO with red wires, same as Reel 1, and that Reel 2 steps correctly.

**LIVE 5 V path.** The 5 V PSU is `JCPOWER JC-25-5`. Its `+V` feeds **External +5V WAGO** (`W004`, 18 AWG). That WAGO feeds:

- Reel 1 Motor `PUL+` (`W018`), the `iSV57T-180S` common anode
- Reel 1 Motor `DIR+` (`W019`)
- Reel 2 Motor `PUL+` (`W027`), red wire
- Reel 2 Motor `DIR+` (`W028`), red wire
- Gate Counter Encoder `+5V` (`W033`, red, 150 mA max)

**FITTED star ground.** Joanne confirmed on Jan 1, 2027 at 2:37-2:42 PM PT that the single-point star ground is fitted and the machine works normally.

FITTED:
- JC-25-5 5 V `-V` → Star GND WAGO (`W005`)
- 24 V PSU `-V` → Star GND WAGO. Joanne confirmed this at 2:48 PM PT on Jan 1, 2027. This is the CAN1 common reference between the GL60 II and the `SN65HVD230`. The earlier 2:43 PM PT note that this tie was not fitted is superseded.
- Star GND WAGO → NUCLEO-F767ZI `CN7-8` GND. This file lists `CN7-8` as GND. This replaces the old `J12-2` route on the abandoned carrier. Chart `W009` still names F767 Motherboard `J12-2`.
- Gate Counter Encoder `0V` (`W034`) stays on Star GND WAGO.

The star now has 5 V `-V`, 24 V `-V`, and the `CN7-8` Nucleo GND.

The 40 V PSU `-V` is not tied to the star for now. SBL-WIR-013 plans `CN10-17` GND as lamp-driver-revB1 J3 signal GND, the single tie between the 40 V lamp plane and logic GND. That tie is PLANNED, not fitted. Do not add a second tie.

Motor power returns go straight to their own PSU:
- Reel drive Power 2 GND → 40 V `-V`
- Tension motor XT30 pin 2 → 24 V `-V`

`CN10-5` and `CN9-12` stay the Reel 1 and Reel 2 `ALM-` landings. They are not the star-ground landing.

**Jan 1 2027 ground meter.** Before that fit, Joanne metered the JC-25-5 0 V (`-V`) against Nucleo GND at 2:30 PM PT: no continuity, and no voltage difference with power on. That earlier open ground is superseded by the fitted star ground above.

**Open checks.**
1. Alarm verification. Both alarm inputs still read about 2.8-3 V (`alm=1`) with the drives powered and no drive fault LED. The alarm is not yet verified working.

**Closed check.** Both reels' `PUL+` and `DIR+` are fed from the External +5V WAGO, fed by the JC-25-5 `+V` (`W004`). Reel 1 is `W018`/`W019`. Reel 2 is `W027`/`W028`, red wires, confirmed by Joanne at 3:09 PM PT on Jan 1, 2027. Reel 2 steps correctly. These anodes are not on `CN8-9`.

**Closed check.** `PF8`, `PF13`, `PF9`, and `PE3` are open-drain with `GPIO_NOPULL`. `motor-767/motor-767.ioc` lines 175-176 (`PF8`, `GPIO_MODE_AF_OD`, `GPIO_NOPULL`), 182-183 (`PE3`, `GPIO_MODE_OUTPUT_OD`, `GPIO_NOPULL`), 193-194 (`PF9`, `GPIO_MODE_AF_OD`, `GPIO_NOPULL`), and 200-201 (`PF13`, `GPIO_MODE_OUTPUT_OD`, `GPIO_NOPULL`). `MX_GPIO_Init` in `motor-767/Core/Src/main.c` sets those four pins open-drain with `GPIO_NOPULL`. `HAL_TIM_PWM_MspInit` in `motor-767/Core/Src/stm32f7xx_hal_msp.c` leaves `PF8` and `PF9` as released open-drain GPIO and does not enable a pull-up. `motor-767/Core/Src/motor_hw.c` keeps `GPIO_NOPULL` when those step pins are released or switched to timer open-drain. `PE9` is unconfigured on this branch.

**LIVE Reel 1 ALM path.** The `iSV57T-180S` alarm output is a sinking open-collector into the NUCLEO-F767ZI. Reel 1 Motor control plug pin 5 `ALM+` goes to `CN10-8` (`PF14`, GPIO input, internal pull-up, high = alarm). Plug pin 6 `ALM-` goes to `CN10-5` (GND). Drive-end cable colors for this build: pin 5 `ALM+` = purple, pin 6 `ALM-` = black. The CubeMX label `ALM+` on `PF14` in `motor-767.ioc` is correct. `main.h` names the pin `ALM_Pin` and still mentions stale `J1-18`. Chart `W023` and SBL-WIR-012 v2.0 still show the earlier `ALM+` landing on Star GND WAGO; the live path is `ALM-` on Nucleo GND.

**LIVE Reel 2 ALM path.** Same sinking wiring as Reel 1. Reel 2 Motor control plug pin 5 `ALM+` goes to `CN9-16` (`PE4`, GPIO input, internal pull-up, high = alarm). Plug pin 6 `ALM-` goes to `CN9-12` (GND). `CN9-23` stays the `SN65HVD230` CAN transceiver ground. Drive-end cable colors: pin 5 `ALM+` = purple, pin 6 `ALM-` = black.

**Jan 1 2027 bench status.** Wiring matches the iSV57T manual: sinking, pin 5 purple `ALM+` to the input, pin 6 black `ALM-` to Nucleo GND. `ALM-` must be the Nucleo GND, not the Star GND WAGO. Done on Jan 1: jumper `CN10-8` to `CN10-5` with the ALM wires off reads `alm1=0` and clears LD3, so the Reel 1 input is good; cable continuity was checked and fixed. Current reading for both reels, wired per the manual: both inputs read about 2.8-3 V (`alm=1`) with the drives powered and no drive fault LED, so the alarm is not yet verified working. Reversed wires read `alm1=0` / `alm2=0` even with the 40 V off, so reversed wiring is blind. The older note that Reel 2 alarms either way it is wired is superseded. Next check: read the drive alarm-output setting, Pr4.10 per the review, to confirm in the iSV57T manual or tuning software. Only if a higher pull-up voltage is still needed, change firmware first to set `PF14` and `PE4` to `GPIO_NOPULL` before any external pull-up above 3.3 V (AN4899). Do not use `alm invert` to clear a stuck-high input: invert would make that input look healthy. Until verified, bench work runs with `alm 1 off` / `alm 2 off`; before real film, the alarm must be verified and `REEL_ALARMS_LINKED` set to 1.

**CANCELLED.** External +5V WAGO to F767 Motherboard `J12-1` (`W008`) is cancelled. That carrier route is abandoned. Do not treat `J12-1` as a live feed.

`CN8-9` (`+5V`) is not a source in this chart. The chart does not say `CN8-9` is free for reuse. What, if anything, is still connected to `CN8-9` is **not recorded**.

**Never connect external +5 V to `CN8-9`.** `CN8-9` is an output from the Nucleo when the board is USB-powered. Feeding it from another 5 V supply back-powers the USB rail.

**Power order.** Nucleo USB on before the external 5 V. External 5 V off before unplugging USB. The encoder outputs and the opto anodes are 5 V. `FT` pins tolerate 5 V only while the MCU has VDD.

Chart note on `W004`: SBL-WIR-003 shows a 2 A fuse; that fuse is not fitted on record. The 5 V PSU current rating is not stated on SBL-WIR-012 v2.0.

### Gate Counter Encoder adapter (reported Dec 27, 2026)

Joanne reported that the Gate Counter Encoder (ENC1, `CALT GHS38-06G2500BML5`) connects through an **Encoder Adapter Board** (breadboard). That board has three **10 kΩ** pull-up resistors to 5 V, one each on A, B, and Z. The pull-ups are required. Without them, one revolution gave **3,300** counts and **15** Z counts instead of **10,000** counts.

Gate Counter Encoder `+5V` comes from External +5V WAGO (`W033`). The three 10 kΩ pull-ups go to 5 V on the Encoder Adapter Board (`W037`, `W040`, `W043`). The exact 5 V feed point for those pull-ups is **not recorded** (`W044`). Breadboard positions are **not recorded**. Do not invent a `CN` pin or a breadboard hole for them. Reference chart: **SBL-WIR-012 v2.0**.

Why the counts were wrong without the pull-ups is **not confirmed**. CALT code `L5` is a 5 V line driver. A line driver can still have push-pull outputs, so that part code does not by itself explain the missing counts. Bench check still open: the breadboard contacts.

ENC2 and ENC3 have been physically removed. Their former Zio pins stay listed below so a later restore does not invent a new assignment. Firmware may still print `enc 2` and `enc 3`; those inputs are no longer wired.

Grounds in use:

| Point | In use for | Status |
|---|---|---|
| Star GND WAGO | JC-25-5 5 V `-V` (`W005`), 24 V PSU `-V`, Gate Counter Encoder `0V` (`W034`), and NUCLEO-F767ZI `CN7-8`. 5 V and `CN7-8` fitted Jan 1, 2027, 2:37-2:42 PM PT. 24 V `-V` fitted at 2:48 PM PT as the CAN1 common reference. Chart `W009` still names the abandoned `J12-2` route. | FITTED |
| `CN7-8` | GND. Star GND WAGO lands here. Replaces the old `J12-2` route on the abandoned carrier. Former Gate Counter Encoder bench-test ground. | FITTED |
| 24 V PSU `-V` | FITTED to Star GND WAGO at 2:48 PM PT, Jan 1, 2027. CAN1 common reference (GL60 II to `SN65HVD230`). Tension motor XT30 pin 2 returns to this `-V`. | FITTED |
| 40 V PSU `-V` | Not tied to the star for now. Reel drive Power 2 GND returns here. SBL-WIR-013 v1.0 plans the single lamp-plane tie on `CN10-17`. Do not add a second tie. | Not tied |
| `CN10-17` | GND. SBL-WIR-013 v1.0: lamp-driver-revB1 J3 signal GND, the single tie between the 40 V lamp plane and logic GND. UM1974 Table 19: `CN10-17` is GND. | PLANNED |
| `CN9-12` | Reel 2 Motor `ALM-` plug pin 6 | LIVE |
| `CN8-11` | 3-wire `UART4` panel-link ground (`W090`). `CN8-13` is also GND on UM1974 Table 19; the wire in use is pin 11 | LIVE |
| `CN10-5` | Reel 1 Motor `ALM-`, drive plug pin 6. Lands on this Nucleo GND pin directly. Outboard Zio `J1`–`J4` are not populated. Not the star-ground landing. | LIVE |

### Reel assignment

Facing the machine: **Reel 1 Motor** is the feed reel on the left. **Reel 2 Motor** is the take-up reel on the right. Forward motion moves film from Reel 1 to Reel 2. The existing `CN10` drive wiring is Reel 1 Motor. Reel 2 Motor uses the `CN9` pins in the live table below.

A-wind means that reel turns counterclockwise as seen from the front during forward motion. B-wind means clockwise. Reverse and rewind flip both reels. Default is A/A. `REEL1_DIR_CCW_LEVEL` and `REEL2_DIR_CCW_LEVEL` in `motor-767/Core/Inc/reel_config.h` record which DIR level produces counterclockwise. Both default to `GPIO_PIN_RESET`. Jan 1 2027 bench: both reel motors mounted shaft-facing opposite the reel face via belt, so CCW level inverted; verified by Joanne.

Reel 2 Motor `PUL+` / `DIR+` follow the same External +5V WAGO rule as Reel 1. They are not on `CN8-9`. Joanne confirmed at 3:09 PM PT on Jan 1, 2027 that Reel 2 Ctrl 1 `PUL+` (`W027`) and Ctrl 3 `DIR+` (`W028`) are red wires to the External +5V WAGO, and that Reel 2 steps correctly.

### Live verified bench wiring

Zio pin checked against UM1974 Rev 11 Table 19 and `motor-767/` (`motor-767.ioc`, `Core/Inc/main.h`, `Core/Src/main.c`, `Core/Src/stm32f7xx_hal_msp.c`).

| Zio Pin | MCU Pin | Peripheral / Mode | Connected To | Wire / Notes | Status |
|---|---|---|---|---|---|
| `CN10-4` | `PE9` (`FT`) | `TIM1_CH1` AF1, configured for lamp testing. Idle is GPIO push-pull low. | Currently still Reel 1 Motor `PUL-` until the wire move | Former Reel 1 Motor `PUL-` landing. Chart `W020`. The live bench wire is still on `CN10-4` until Joanne moves it to `CN9-24` in the same session as the flash. After that move this pin is the planned `LAMP1` output and is not yet wired as `LAMP1`. Firmware `lamp test 1` drives it only after that move. | PLANNED |
| `CN10-2` | `PF13` (`FT`) | GPIO output, open-drain, no pull. Firmware name `DIR-`. | Reel 1 Motor `DIR-` | Sinks only. Chart `W021`, `J1-15` (chart reference only; outboard Zio `J1`–`J4` are not populated). Anode `DIR+` is External +5V WAGO (`W019`), not `CN8-9`. Joanne confirmed that on Dec 27, 2026. DIR level for counterclockwise is `REEL1_DIR_CCW_LEVEL`. Closed check: this anode is fed from the External +5V WAGO. | LIVE |
| `CN10-8` | `PF14` (`FT`) | GPIO input, pull-up. | Reel 1 Motor `ALM+`, drive plug pin 5 | Lands on this Nucleo pin directly. Outboard Zio `J1`–`J4` are not populated, so this wire does not go through `J1-18`. Drive-end cable: pin 5 `ALM+` is purple. Sinking open-collector: `ALM+` to this input, pull-up, high = alarm. The CubeMX label `ALM+` in `motor-767.ioc` is correct. See the Jan 1 2027 bench status above: the alarm is not yet verified working. | LIVE |
| `CN10-5` | GND | Ground | Reel 1 Motor `ALM-`, drive plug pin 6 | Inner-row GND on UM1974 Table 19. Lands on this Nucleo pin directly, not via Star GND WAGO. Drive-end cable: pin 6 `ALM-` is black. `ALM-` must be the Nucleo GND. Not the star-ground landing. Star GND WAGO lands on `CN7-8`. | LIVE |
| `CN9-24` | `PF8` (`FT`) | `TIM13_CH1` AF9, open-drain, no pull, very high speed. Firmware name Reel 1 `PUL-` (STEP). | Reel 1 Motor `PUL-` (`iSV57T-180S`) | Feed reel, left, facing the machine. UM1974 Rev 11 Table 19: `CN9-24` is D61 / `PF8`. DS11532 Table 11: `PF8` is `FT`. DS11532 Table 13: `PF8` AF9 is `TIM13_CH1`. Same open-drain, no-pull, very-high-speed setup as Reel 2 `PF9`. Sinks only. Anode `PUL+` stays External +5V WAGO (`W018`), not `CN8-9`. Firmware on this branch expects the wire here. Joanne still has to move the Reel 1 `PUL-` wire from `CN10-4`. | PLANNED |
| `CN9-28` | `PF9` (`FT`) | `TIM14_CH1` AF9, open-drain, no pull. Firmware name Reel 2 `PUL-`. | Reel 2 Motor `iSV57T-180S` `PUL-` | Take-up reel, right, facing the machine. UM1974 Rev 11 Table 19: `CN9-28` is D63 / `PF9`. DS11532 Table 11: `PF9` is `FT`. DS11532 Table 13: `PF9` AF9 is `TIM14_CH1`. Same open-drain, no-pull, very-high-speed setup as Reel 1 `PF8`. Sinks only. `PUL+` is on External +5V WAGO (`W027`, red). Joanne confirmed that at 3:09 PM PT on Jan 1, 2027. Reel 2 steps correctly. | LIVE |
| `CN9-22` | `PE3` (`FT`) | GPIO output, open-drain, no pull. Firmware name Reel 2 `DIR-`. | Reel 2 Motor `iSV57T-180S` `DIR-` | UM1974 Table 19: `CN9-22` is D60 / `PE3`. DS11532 Table 11: `PE3` is `FT`. `PE3` has no timer channel. Same open-drain GPIO as Reel 1 `PF13`. `DIR+` is on External +5V WAGO (`W028`, red). Joanne confirmed that at 3:09 PM PT on Jan 1, 2027. DIR level for counterclockwise is `REEL2_DIR_CCW_LEVEL`. | LIVE |
| `CN9-16` | `PE4` (`FT`) | GPIO input, pull-up. Firmware name Reel 2 `ALM+`. | Reel 2 Motor `ALM+`, drive plug pin 5 | UM1974 Table 19: `CN9-16` is D57 / `PE4`. Drive-end cable: pin 5 `ALM+` is purple. Sinking open-collector: `ALM+` to this input, pull-up, high = alarm (`alm2`). With `REEL_ALARMS_LINKED` at 0, a Reel 2 alarm stops and latches only Reel 2. Set `REEL_ALARMS_LINKED` to 1 before real film runs so either alarm stops both reels. See the Jan 1 2027 bench status above: the alarm is not yet verified working. | LIVE |
| `CN9-12` | GND | Ground | Reel 2 Motor `ALM-`, drive plug pin 6 | UM1974 Table 19: `CN9-12` is GND. Drive-end cable: pin 6 `ALM-` is black. `ALM-` must be the Nucleo GND, not the Star GND WAGO. `CN9-23` stays the `SN65HVD230` CAN transceiver ground. Not the star-ground landing. Star GND WAGO lands on `CN7-8`. | LIVE |
| `CN8-9` | `+5V` | 5 V output from the Nucleo | Not a source on SBL-WIR-012 v2.0 | Does not feed the Gate Counter Encoder, `PUL+`, or `DIR+`. Those loads are on External +5V WAGO. What remains on `CN8-9` is not recorded. The chart does not say this pin is free. Never join external +5 V to this pin. | Not recorded |
| `CN8-6` | `PC10` (`FT`) | `UART4_TX` AF8, 115200 8N1, 3.3 V | Panel `PC11` RX (`USART3` on the U575) | TX and RX are crossed. Pull-up in `HAL_UART_MspInit`. | Live |
| `CN8-8` | `PC11` (`FT`) | `UART4_RX` AF8, 115200 8N1, 3.3 V | Panel `PC10` TX (`USART3` on the U575) | Crossed with the row above. | Live |
| `CN8-11` | GND | Ground | Panel `CN8-11` | Third wire of the panel link. | Live |
| `CN9-25` | `PD0` (`FT`) | `CAN1_RX` AF9 | `SN65HVD230` RX → Take-Up Tension Motor (`CubeMars GL60 II KV28`) | 1 Mbit/s CAN1. Firmware `motor-767` starts CAN1 at boot and never transmits until a `can` CLI command. | Live |
| `CN9-27` | `PD1` (`FT`) | `CAN1_TX` AF9 | `SN65HVD230` TX → Take-Up Tension Motor (`CubeMars GL60 II KV28`) | Same CAN1 bus. Do not move `USART3` `PD8`/`PD9` or the encoder pins. | Live |
| `CN8-7` | `+3V3` | 3.3 V | `SN65HVD230` VCC | Transceiver is 3.3 V. Do not power it from `CN8-9` `+5V`. UM1974 Table 19: `CN8-7` is `+3.3 V`. SBL-WIR-013 v1.1/v1.2 routes this pin to DIN-U Pos 8 (upper Winford `TTA3515V1`), shared by `SN65HVD230` CAN1 VCC and a 4.7 kΩ pull-up for `CAM_EXPO` (`PB11` from Blackfly S pin 4, opto output). | Live |
| `CN9-23` | GND | Ground | `SN65HVD230` GND | CAN transceiver ground. | Live |

`USART3` (`PD8` TX, `PD9` RX, AF7, 115200 8N1) is the ST-LINK virtual COM port on `COM3`. It is not the panel link.

### Assigned / planned bench wiring (verified 5 V-tolerant `FT` pins)

Zio numbers are UM1974 Table 19. `FT` is DS11532 Table 11. Alternate functions are DS11532 Table 13. `SB121` ON / `SB122` OFF stay at the default, so `CN7-14` stays `PA7` for Ethernet. Encoder 1 B is `CN7-13`, which Table 19 connects directly to `PB5`. Pin assignments below are unchanged. ENC1 reaches the Nucleo through the Encoder Adapter Board. ENC2 and ENC3 are physically removed as of Dec 27, 2026.

| Zio Pin | MCU Pin | Peripheral / Mode | Connected To | Wire / Notes | Status |
|---|---|---|---|---|---|
| `CN7-19` | `PB4` (`FT`) | `TIM3_CH1` AF2, single-ended | Gate Counter Encoder A, green, through the Encoder Adapter Board | `CALT GHS38-06G2500BML5`. Chart `W035`/`W036`, `J2-11` (chart reference only; outboard Zio `J1`–`J4` are not populated). UM1974 Table 19: `CN7-19` is D25 / `PB4`. DS11532 Table 11: `PB4` is `FT`. At reset `PB4` is `NJTRST` (DS11532 Table 11 and Table 13 AF0). HAL / CubeMX remaps it to `TIM3_CH1` AF2. `A-` heat-shrunk, not connected (`W045`). Adapter board has a 10 kΩ pull-up on A (`W037`). Pull-up 5 V feed point is not recorded (`W044`). | LIVE |
| `CN7-13` | `PB5` (`FT`) | `TIM3_CH2` AF2, single-ended | Gate Counter Encoder B, white, through the Encoder Adapter Board | Chart `W038`/`W039`, `J1-40` (chart reference only; outboard Zio `J1`–`J4` are not populated). UM1974 Table 19: `CN7-13` is D22 / `PB5`, connected directly to `PB5`. DS11532 Table 11: `PB5` is `FT`. `SB121`/`SB122` stay default and only switch `CN7-14` (D11). `B-` heat-shrunk. Adapter board has a 10 kΩ pull-up on B (`W040`). Pull-up 5 V feed point is not recorded (`W044`). | LIVE |
| `CN7-16` | `PD14` (`FT`) | GPIO `EXTI14` | Gate Counter Encoder Z, yellow, through the Encoder Adapter Board | Chart `W041`/`W042`, `J1-21` (chart reference only; outboard Zio `J1`–`J4` are not populated). Index. `Z-` heat-shrunk. `PD14` can also be `TIM4_CH3` AF2; this assignment is the EXTI input. Adapter board has a 10 kΩ pull-up on Z (`W043`). Pull-up 5 V feed point is not recorded (`W044`). | LIVE |
| `CN8-9` | `+5V` | 5 V output | Does not feed Gate Counter Encoder `+5V` | Encoder `+5V` (red) comes from External +5V WAGO (`W033`). Never join that supply to `CN8-9`. The chart does not say `CN8-9` is free. | Not recorded |
| `CN7-8` | GND | Ground | Star GND WAGO | This file lists `CN7-8` as GND. Joanne confirmed on Jan 1, 2027 at 2:37-2:42 PM PT that Star GND WAGO is fitted to `CN7-8`. This replaces the old `J12-2` route on the abandoned carrier. Chart `W034` puts encoder `0V` on Star GND WAGO. Former Gate Counter Encoder bench-test ground. | FITTED |
| `CN10-21` | `PD12` (`FT`) | `TIM4_CH1` AF2 | Encoder 2 A, Dancer | Former assignment. ENC2 physically removed Dec 27, 2026. Firmware holds this unwired input with an internal pulldown. Do not reassign this pin. | Removed |
| `CN10-19` | `PD13` (`FT`) | `TIM4_CH2` AF2 | Encoder 2 B, Dancer | Former assignment. ENC2 physically removed Dec 27, 2026. Firmware holds this unwired input with an internal pulldown. Do not reassign this pin. | Removed |
| `CN10-23` | `PD11` (`FT`) | GPIO EXTI (optional Z) | Encoder 2 Z, Dancer | Former optional Z. ENC2 physically removed Dec 27, 2026. Firmware holds this unwired input with an internal pulldown. No timer AF on AF2 for `PD11`. Do not reassign this pin. | Removed |
| `CN7-1` | `PC6` (`FT`) | `TIM8_CH1` AF3 | Encoder 3 A, Dancer | Former assignment. ENC3 physically removed Dec 27, 2026. Firmware holds this unwired input with an internal pulldown. `PC6` is also `TIM3_CH1` AF2. Encoder 3 used AF3. Encoder 1 owns `TIM3` on `PB4`/`PB5`. Do not reassign this pin. | Removed |
| `CN7-11` | `PC7` (`FT`) | `TIM8_CH2` AF3 | Encoder 3 B, Dancer | Former assignment. ENC3 physically removed Dec 27, 2026. Firmware holds this unwired input with an internal pulldown. `PC7` is also `TIM3_CH2` AF2. Encoder 3 used AF3. Do not reassign this pin. | Removed |
| `CN7-3` | `PB15` (`FT`) | GPIO EXTI15 | Encoder 3 Z, yellow | Former assignment. Tested Dec 23, 2026 while fitted: 9,996 / 10,004 counts/rev across Z. ENC3 physically removed Dec 27, 2026. Firmware holds this unwired input with an internal pulldown. `PB15` is also `TIM8_CH3N` AF3; leave that channel off so the index pin stays GPIO. Do not reassign this pin. | Removed |

Encoder `A-` / `B-` / `Z-` leads stay individually heat-shrunk. They are not landed on the Nucleo.

### Planned lamp-driver-revB1 and camera reservations

These pins are reserved for the lamp-driver-revB1 4-channel strobe and camera trigger. SBL-WIR-013 v1.1/v1.2 (Trigger Chain: Keyence, Optocoupler, Lamp Driver, Camera on DIN Rail + Reel 1 PUL- Move) is the wiring reference for these pins and supersedes SBL-WIR-009, SBL-WIR-010, SBL-WIR-011, and SBL-WIR-013 v1.0. Firmware on this branch configures `PE9`/`PE11`/`PE13`/`PE14` as TIM1 CH1–CH4 for the bench `lamp test` command. Wiring of those four pins stays PLANNED. TIM2 and TIM9 stay unused. `PE7`, `PE5`, `PE15`, `PB10`, and `PB11` stay unconfigured. `CN10-4` / `PE9` is the former Reel 1 `PUL-` landing. None of these MCU pins is an Ethernet RMII pin while `JP6` is ON (UM1974 Table 11: `PA1`, `PA2`, `PC1`, `PA7`, `PC4`, `PC5`, `PG11`, `PG13`, `PB13`).

DIN names on SBL-WIR-013 v1.1/v1.2:
- **DIN-U** = upper TTA3515V1. PERF split on Pos 4/5. `+3V3` on Pos 8 with the 4.7 kΩ `CAM_EXPO` pull-up.
- **DIN-L** = lower TTA3515V1. 24 V Keyence.
- **DIN-3** = TTA3510 lamp J3 breakout. Positions 1–8 = J3 pins 1–8.
- **OPTO-1** = installed 4-channel 6N137 `B0HV1PRW8X`.
- SBL-WIR-013 v1.2 adds a 2.2 kΩ 1/2 W resistor in series with `W106` between DIN-L Pos 2 and OPTO-1 `IN1+`, because the onboard input resistor appears to be 1 kΩ.

Lamp-driver-revB1 input: EG27324 `Vin(H)` min 2.5 V, `Vin(L)` max 1.0 V. The driver board has a 10 kΩ pulldown. Firmware drives the four lamp pins active-high 3.3 V push-pull.

Zio numbers are UM1974 Rev 11 Table 19. `FT` is DS11532 Rev 9 Table 11. Alternate functions are DS11532 Rev 9 Table 13.

| Zio Pin | MCU Pin | Peripheral / Mode | Connected To | Wire / Notes | Status |
|---|---|---|---|---|---|
| `CN10-4` | `PE9` (`FT`) | `TIM1_CH1` AF1, configured for lamp testing | lamp-driver-revB1 `LAMP1` | UM1974 Table 19: `CN10-4` is D6 / `PE9` / `TIM1_CH1`. DS11532 Table 11: `PE9` is `FT`. DS11532 Table 13: `PE9` AF1 is `TIM1_CH1`. Firmware holds the pin push-pull low except during `lamp test 1`. Wiring not yet fitted. | PLANNED |
| `CN10-6` | `PE11` (`FT`) | `TIM1_CH2` AF1, configured for lamp testing | lamp-driver-revB1 `LAMP2` | UM1974 Table 19: `CN10-6` is D5 / `PE11` / `TIM1_CH2`. DS11532 Table 11: `PE11` is `FT`. DS11532 Table 13: `PE11` AF1 is `TIM1_CH2`. Firmware holds the pin push-pull low except during `lamp test 2`. Wiring not yet fitted. | PLANNED |
| `CN10-10` | `PE13` (`FT`) | `TIM1_CH3` AF1, configured for lamp testing | lamp-driver-revB1 `LAMP3` | UM1974 Table 19: `CN10-10` is D3 / `PE13` / `TIM1_CH3`. DS11532 Table 11: `PE13` is `FT`. DS11532 Table 13: `PE13` AF1 is `TIM1_CH3`. Firmware holds the pin push-pull low except during `lamp test 3`. Wiring not yet fitted. | PLANNED |
| `CN10-28` | `PE14` (`FT`) | `TIM1_CH4` AF1, configured for lamp testing | lamp-driver-revB1 `LAMP4` | UM1974 Table 19: `CN10-28` is D38 / `PE14`. Table 19 lists the Arduino function as I/O; the timer channel comes from DS11532. DS11532 Table 11: `PE14` is `FT`. DS11532 Table 13: `PE14` AF1 is `TIM1_CH4`. Firmware holds the pin push-pull low except during `lamp test 4`. Wiring not yet fitted. | PLANNED |
| `CN10-20` | `PE7` (`FT`) | `TIM1_ETR` AF1 | Keyence perf trigger, through OPTO-1 | UM1974 Table 19: `CN10-20` is D41 / `PE7` / `TIM1_ETR`. DS11532 Table 11: `PE7` is `FT`. DS11532 Table 13: `PE7` AF1 is `TIM1_ETR`. Same opto output is split on DIN-U Pos 4/5 to `CN9-18` / `PE5`. Not yet wired. Firmware does not configure this pin. | PLANNED |
| `CN9-18` | `PE5` (`FT`) | `TIM9_CH1` AF3 | `PERF_TRIG` mirror / timestamp input | Same opto output as `PE7`, split on DIN-U Pos 4/5. UM1974 Rev 11 Table 19: `CN9-18` is D58 / `PE5`. DS11532 Table 11: `PE5` is `FT`. DS11532 Table 13: `PE5` AF3 is `TIM9_CH1`. `PE5` and TIM9 are unused in `motor-767/` and were unused in this file. No live or reserved pin collision. TIM9 shares `TIM1_BRK_TIM9_IRQn` with TIM1 break; that is a later firmware constraint, not a pin collision. Not yet wired. | PLANNED |
| `CN10-30` | `PE15` (`FT`) | `TIM1_BKIN` AF1 | lamp-driver-revB1 break input | UM1974 Table 19: `CN10-30` is D37 / `PE15` / `TIM1_BKIN1`. DS11532 Table 11: `PE15` is `FT`. DS11532 Table 13: `PE15` AF1 is `TIM1_BKIN`. Not yet wired. | PLANNED |
| `CN10-32` | `PB10` (`FT`) | `TIM2_CH3` AF1 | `CAM_TRIG` | UM1974 Table 19: `CN10-32` is D36 / `PB10` / `TIM2_CH3`. DS11532 Table 11: `PB10` is `FT`. DS11532 Table 13: `PB10` AF1 is `TIM2_CH3`. `PB10` also has `ETH_MII_RX_ER` on AF11; Nucleo Ethernet is RMII and does not use that function. TIM2 is planned to slave to `TIM1_TRGO` (`ITR0`). Not yet wired. | PLANNED |
| `CN10-34` | `PB11` (`FT`) | `TIM2_CH4` AF1 | `CAM_EXPO` | UM1974 Table 19: `CN10-34` is D35 / `PB11` / `TIM2_CH4`. DS11532 Table 11: `PB11` is `FT`. DS11532 Table 13: `PB11` AF1 is `TIM2_CH4`. DS11532 also lists `ETH_RMII_TX_EN` on `PB11` AF11. UM1974 Table 11 assigns Nucleo RMII TX Enable to `PG11`, not `PB11`, so `JP6` ON does not take `CN10-34`. SBL-WIR-013 v1.1/v1.2: Blackfly S pin 4 through OPTO-1, with the 4.7 kΩ pull-up fed from `CN8-7` on DIN-U Pos 8. Not yet wired. | PLANNED |
| `CN10-17` | GND | Ground | lamp-driver-revB1 J3 signal GND | UM1974 Table 19: `CN10-17` is GND. SBL-WIR-013 v1.0: the single tie between the 40 V lamp plane and logic GND. Not fitted. | PLANNED |

### Firmware-owned on-board pins (no bench wire)

These are configured in `motor-767.ioc`. They are not free for a new assignment.

| MCU pin | Mode | Where it goes |
|---|---|---|
| `PC13` | GPIO input, no pull | B1 user button, active high. On the board, not a Zio signal in UM1974 Table 19. |
| `PB0` | GPIO output | LD1 green. Also **`CN10-31`** (D33) in UM1974 Table 19, with `SB120` ON tying the LED to `PB0`. Do not reuse `CN10-31`. |
| `PB7` | GPIO output | LD2 blue (`SB139` ON). Reel 2 alarm latched. This replaces the earlier use of LD2 as "motor stepping". Not a Zio pin in UM1974 Table 19. |
| `PB14` | GPIO output | LD3 red (`SB118` ON). Reel 1 alarm latched. Not a Zio pin in UM1974 Table 19. |
| `PD8` | `USART3_TX` AF7 | ST-LINK VCP TX. CubeMX label is `STLK_RX` (the ST-LINK side). `SB5`/`SB6` ON. |
| `PD9` | `USART3_RX` AF7 | ST-LINK VCP RX. CubeMX label is `STLK_TX`. |
| `PH0` | HSE bypass, 8 MHz from ST-LINK MCO | Clock input. Not a GPIO. |

---

## 2. NUCLEO-U575ZI-Q (Front Panel — Claude)

### Board and flashing identity

| Item | Value |
|---|---|
| Board | NUCLEO-U575ZI-Q |
| Owner | Claude |
| ST-LINK serial | `0046003D3433510A37363934` |
| Virtual COM port | `COM5` |
| Display | Riverdi `PCB_035_nucleo_144_rev_1.1`, plugged onto the top Zio headers |
| Morpho | `CN11` and `CN12` are unpopulated |
| Firmware | `panel/` (`STM32U575ZI_NUCLEO_RVA35HI.ioc`, TouchGFX) |

UM1974 is the MB1137 (F767 family) manual. It is **not** used here to invent U575 Zio numbers. Connector numbers in this section appear only where `panel/`, `common/link_protocol.h`, or the root `README.md` already states them. Anything else is **`TBD (verify)`**.

### Known cross-board link

3.3 V, 115200 8N1, three wires. The motor side is **`UART4`**. The panel side is **`USART3`** (`panel/Core/Src/machine_link.c`: `GPIOC` pins 10 and 11, `GPIO_AF7_USART3`).

| Panel | F767 | Ground |
|---|---|---|
| `PC10` TX, `CN8` pin 6 | `PC11` RX, `CN8` pin 8 | `CN8-11` both ends |
| `PC11` RX, `CN8` pin 8 | `PC10` TX, `CN8` pin 6 | |

Sources: `common/link_protocol.h`, `panel/Core/Src/machine_link.c`, root `README.md`, `motor-767/Core/Src/main.c`. `link_protocol.h` also allows panel ground on `CN8` pin 13; the wire recorded in the README is pin 11.

The panel also speaks the same frames on `USART1` (`PA9` TX / `PA10` RX) for the PC simulator. That is the ST-LINK serial port, not the motor wire. Zio pin for `PA9`/`PA10`: **`TBD (verify)`**.

### Pins `panel/` already names

Marked **from `panel/` — Claude to verify physical bench wiring.** The parenthetical Arduino names are copied from the source comment; this file does not re-check them against a U575 manual.

| Zio pin (as written in `panel/`) | MCU pin | Mode in the running firmware | Connected to | Source |
|---|---|---|---|---|
| `CN8-6` | `PC10` | `USART3_TX` AF7, 115200 8N1 | F767 `PC11` RX | `machine_link.c`, `link_protocol.h`, `README.md` |
| `CN8-8` | `PC11` | `USART3_RX` AF7, 115200 8N1 | F767 `PC10` TX | same |
| `CN8-11` | GND | Ground | F767 `CN8-11` | `README.md`, `link_protocol.h` |
| `CN9-11` (comment also says A5) | `PC0` | `I2C3_SCL` AF4 | Left chain: reverse NeoKey + framing dial, yellow SCL | `input_link.h`, `input_link.c`, `README.md` |
| `CN9-9` (comment also says A4) | `PC1` | `I2C3_SDA` AF4 | Left chain, blue SDA | same |
| `CN8-7` | — | `+3.3 V` | Left chain Vin, red | `README.md` |
| `CN9-12` | GND | Ground | Left chain GND, black | `README.md` |
| `CN10-8` (comment also says D4) | `PF14` | `I2C4_SCL` AF4 | Right chain: forward NeoKey + exposure dial, yellow SCL | `input_link.h`, `input_link.c`, `README.md` |
| `CN10-12` (comment also says D2) | `PF15` | `I2C4_SDA` AF4 | Right chain, blue SDA | same |
| `CN8-3` | — | IOREF | Right chain Vin, red | `README.md` |
| `CN10-5` | GND | Ground | Right chain GND, black | `README.md` |
| `CN10-2` | `PF13` | GPIO output, label `VSYNC_FREQ` | TouchGFX debug toggle | `panel/readme.md`, `.ioc` |
| `CN10-14` | `PG7` | GPIO output, label `MCU_ACTIVE` | TouchGFX debug toggle | `panel/readme.md`, `.ioc` |

`PF14` and `PF15` are still labeled `RENDER_TIME` and `FRAME_RATE` in `STM32U575ZI_NUCLEO_RVA35HI.ioc` and `panel/readme.md`. `panel/Core/Inc/main.h` and `input_link.c` use them as I2C4. The running firmware wins until Claude regenerates the `.ioc`.

On-board LEDs and the user button (no Zio number in `panel/`): `PC7` LD1 green, `PB7` LD2 blue, `PG2` LD3 red, `PC13` B1.

### TODO (Claude)

Verify these on the bench and fill the Zio column in a follow-up PR. Do not copy F767 UM1974 pin numbers onto this board. MCU pins below are the ones `panel/STM32U575ZI_NUCLEO_RVA35HI.ioc` already configures. Zio is **`TBD (verify)`** because `panel/` does not name a connector for them.

| Zio pin | MCU pin | `.ioc` function | Fill in |
|---|---|---|---|
| `TBD (verify)` | `PD14` | `FMC_D0` | Riverdi data bus |
| `TBD (verify)` | `PD15` | `FMC_D1` | Riverdi data bus |
| `TBD (verify)` | `PD0` | `FMC_D2` | Riverdi data bus |
| `TBD (verify)` | `PD1` | `FMC_D3` | Riverdi data bus |
| `TBD (verify)` | `PE7` | `FMC_D4` | Riverdi data bus |
| `TBD (verify)` | `PE8` | `FMC_D5` | Riverdi data bus |
| `TBD (verify)` | `PE9` | `FMC_D6` | Riverdi data bus |
| `TBD (verify)` | `PE10` | `FMC_D7` | Riverdi data bus |
| `TBD (verify)` | `PD7` | `FMC_NE1` | Display chip select |
| `TBD (verify)` | `PD5` | `FMC_NWE` | Display write |
| `TBD (verify)` | `PD4` | `FMC_NOE` | Display read |
| `TBD (verify)` | `PE4` | `FMC_A20` | Display RS |
| `TBD (verify)` | `PE11` | GPIO `LCD_RESET` | Display reset |
| `TBD (verify)` | `PE13` | `EXTI13` `LCD_TE` | Display tearing |
| `TBD (verify)` | `PE5` | `EXTI5` `TOUCH_IRQ` | Touch interrupt |
| `TBD (verify)` | `PE6` | GPIO `TOUCH_RST` | Touch reset |
| `TBD (verify)` | `PF0` | `I2C2_SDA` | Touch (or whatever this bus is on the bench) |
| `TBD (verify)` | `PF1` | `I2C2_SCL` | Touch (or whatever this bus is on the bench) |
| `TBD (verify)` | `PA2` | `OCTOSPIM_P1_NCS` | W25Q64 |
| `TBD (verify)` | `PB0` | `OCTOSPIM_P1_IO1` | W25Q64 |
| `TBD (verify)` | `PB10` | `OCTOSPIM_P1_CLK` | W25Q64 |
| `TBD (verify)` | `PE12` | `OCTOSPIM_P1_IO0` | W25Q64 |
| `TBD (verify)` | `PE14` | `OCTOSPIM_P1_IO2` | W25Q64 |
| `TBD (verify)` | `PE15` | `OCTOSPIM_P1_IO3` | W25Q64 |
| `TBD (verify)` | `PE1` | GPIO `DMA_TRANSFER` | Debug output |
| `TBD (verify)` | `PA9` | `USART1_TX` | ST-LINK / PC simulator |
| `TBD (verify)` | `PA10` | `USART1_RX` | ST-LINK / PC simulator |

Claude’s pass should also add, from the physical board:

- every other Zio pin the Riverdi `PCB_035_nucleo_144_rev_1.1` occupies (including backlight, if it is not in the `.ioc`)
- jumpers and solder bridges that change a pin
- power taps and splitters, and the current they draw
- do-not-use pins (3.3 V-only, Ethernet or USB solder bridges, LED bridges, pins the display already drives)
- confirmation that the I2C and UART rows above match the wires on the bench

Until that PR, treat every `TBD (verify)` cell as unassigned at the connector even though the MCU pin is already in use.

---

## Sources

- `motor-767/motor-767.ioc`, `motor-767/Core/Inc/main.h`, `motor-767/Core/Inc/reel_config.h`, `motor-767/Core/Src/main.c`, `motor-767/Core/Src/stm32f7xx_hal_msp.c`, `motor-767/README.md`
- `panel/STM32U575ZI_NUCLEO_RVA35HI.ioc`, `panel/Core/Inc/main.h`, `panel/Core/Inc/input_link.h`, `panel/Core/Src/input_link.c`, `panel/Core/Src/machine_link.c`, `panel/readme.md`
- `common/link_protocol.h`, root `README.md`
- UM1974 Rev 11: Table 6, Table 11, Table 12, Table 19, §7.4.1, §7.15
- DS11532 Rev 9: Table 11, Table 13
- Joanne bench report, Dec 27, 2026: Gate Counter Encoder through the Encoder Adapter Board; ENC2 and ENC3 removed
- Joanne answer, Dec 27, 2026: `PUL+` and `DIR+` are connected to 5 V from the WAGO connectors
- Joanne bench confirmation, Jan 1, 2027, 3:09 PM PT: Reel 2 Motor Ctrl 1 `PUL+` and Ctrl 3 `DIR+` are wired to the External +5V WAGO with red wires, same as Reel 1 (`W027`/`W028`). Reel 2 steps correctly.
- Owner decision, Dec 28, 2026: outboard Zio `J1`–`J4` screw-terminal headers are not populated
- Joanne bench verification, Dec 31, 2026: Reel 1 `iSV57T-180S` `ALM+` (plug pin 5) to `CN10-8` / `PF14`; `ALM-` (plug pin 6) to `CN10-5` GND
- Jan 1 2027 bench status: ALM wiring matches the iSV57T sinking manual; jumper test and cable continuity done; both alarm inputs still read about 2.8-3 V with the drives powered and no drive fault LED, so the alarm is not yet verified working.
- Joanne meter, Jan 1, 2027, 2:30 PM PT: no continuity and no voltage difference between the JC-25-5 0 V (`-V`) and Nucleo GND. That open ground is superseded by the fitted star ground below.
- Joanne bench confirmation, Jan 1, 2027, 2:37-2:42 PM PT: single-point star ground fitted and the machine works normally. FITTED: JC-25-5 5 V `-V` to Star GND WAGO; Star GND WAGO to NUCLEO-F767ZI `CN7-8` GND, replacing the old `J12-2` route on the abandoned carrier. Joanne confirmed at 2:48 PM PT that 24 V PSU `-V` is wired to Star GND WAGO. That tie is FITTED as the CAN1 common reference (GL60 II to `SN65HVD230`). The star has 5 V `-V`, 24 V `-V`, and `CN7-8`. The 40 V PSU `-V` is still untied. Reel drive Power 2 GND returns to the 40 V `-V`. Tension motor XT30 pin 2 returns to the 24 V `-V`. Open check: alarm verification. Closed: both reels' `PUL+` and `DIR+` are fed from the External +5V WAGO (`W004`); `PF8` / `PF13` / `PF9` / `PE3` are open-drain with `GPIO_NOPULL` in `motor-767.ioc`, `MX_GPIO_Init`, and the TIM init path.
- SBL-WIR-012 v2.0: 5 V PSU `JCPOWER JC-25-5`, External +5V WAGO, Star GND WAGO. Chart `W009` still names F767 Motherboard `J12-2`; the fitted Nucleo landing is `CN7-8`. SBL-WIR-012 v2.1 still shows the old Reel 1 `PUL-` landing on `CN10-4` until its v3.0.
- SBL-WIR-013 v1.1/v1.2: Trigger Chain: Keyence, Optocoupler, Lamp Driver, Camera on DIN Rail + Reel 1 PUL- Move. Wiring reference for the lamp, camera, and Keyence pins. Supersedes SBL-WIR-009, SBL-WIR-010, SBL-WIR-011, and SBL-WIR-013 v1.0. DIN-U is the upper TTA3515V1, DIN-L is the lower TTA3515V1, DIN-3 is the TTA3510 lamp J3 breakout, OPTO-1 is the installed 4-channel 6N137 `B0HV1PRW8X`. v1.2 adds the 2.2 kΩ 1/2 W series resistor on `W106`. Page 8 of the earlier v1.0 sheet documents the Reel 1 `PUL-` move (`W020` white, `CN10-4` → `CN9-24`). These sheets are not stored in this repo.
- Cookbook sheets `SBL-PIN-001` / `make_pin1.py` and `make_wir1.py` are superseded for ALM wiring. They still show the reversed Reel 1 alarm and `PUL+`/`DIR+` from `CN8-9`. Use this file.

---

## Changelog

- 2026-12-31: Correct Reel 1 ALM polarity to the Dec 31 bench wiring (`ALM+` plug pin 5 on `CN10-8` / `PF14`, `ALM-` plug pin 6 on `CN10-5`). Record that the CubeMX label `ALM+` on `PF14` in `motor-767.ioc` is correct, that outboard Zio `J1`–`J4` are not populated, and the Reel 2 ALM landing (`ALM+` plug pin 5 on `PE4` / `CN9-16`, `ALM-` plug pin 6 on `CN9-12` GND). `CN9-23` stays the `SN65HVD230` CAN transceiver ground.
- 2027-01-01: Merge `main` after PR #18. Keep Reel 2 pins, isolated alarms, the `alm` console command, and `REELn_DIR_CCW_LEVEL = GPIO_PIN_RESET`. Keep Reel 1 ALM wiring (`ALM+` pin 5 to `CN10-8`, `ALM-` pin 6 to `CN10-5`). Record the Jan 1 2027 bench status: wiring matches the manual, but the alarm is not yet verified working. Drive-end cable colors: pin 5 `ALM+` purple, pin 6 `ALM-` black.
- 2027-01-01: After review, cite `motor-767.ioc` for the `ALM+` label, mark remaining `J1`/`J2` numbers as chart references only, and note that the cookbook sheets are superseded for ALM wiring.
- 2027-01-01: Replace the earlier 5 V pull-up and `alm invert` next steps. Record the done jumper and continuity checks, the current both-reel `alm=1` reading, and that reversed wiring is blind. Mark Star GND WAGO / `J12-2` Nucleo landing as not yet confirmed on the bench.
- 2027-01-01: Record Joanne's unmetered Jan 1 report that no wire ties the JC-25-5 5 V supply to the Nucleo, not even ground, and that the Nucleo runs from USB only. Keep the landing as not yet confirmed on the bench. Note that this tie does not affect ALM and must be metered for the PUL/DIR return path.
- 2027-01-01: Record Joanne's Jan 1 2:30 PM PT meter result: no continuity and no voltage difference between the JC-25-5 0 V (`-V`) and Nucleo GND. Record the planned single ground tie as not yet fitted, pin not chosen. Confirm `CN7-8` is GND in this file before naming the review suggestion. Keep open checks for `PUL+`/`DIR+` 5 V source per reel and the actual `ALM-` landing. Add an open check that `PE9` / `PF13` / `PF9` / `PE3` have no internal pull-up.
- 2027-01-01: Record Joanne's Jan 1 2:37-2:42 PM PT confirmation that the star ground is fitted and the machine works normally. FITTED: JC-25-5 5 V `-V` to Star GND WAGO; Star GND WAGO to `CN7-8`, replacing the abandoned `J12-2` route. The 40 V PSU `-V` stays untied for now. Motor power returns go to their own PSU. Keep open checks for `PUL+`/`DIR+` 5 V source per reel, no internal pull-up on `PE9` / `PF13` / `PF9` / `PE3`, and alarm verification.
- 2027-01-01: Joanne correction at 2:43 PM PT: 24 V PSU `-V` is not tied to the star yet. Record that tie as planned, recommended for the CAN1 common reference (GL60 II to `SN65HVD230`), not fitted.
- 2027-01-01: Joanne confirmed at 2:48 PM PT that 24 V PSU `-V` is wired to Star GND WAGO. Mark that tie FITTED as the CAN1 common reference. The star has 5 V `-V`, 24 V `-V`, and `CN7-8`. The 40 V `-V` is still untied.
- 2027-01-01: Cancel the External +5V WAGO to `J12-1` plan because that carrier route is abandoned. Close the `PE9` / `PF13` / `PF9` / `PE3` pull-up check: those pins are open-drain with `GPIO_NOPULL` in `motor-767.ioc`, `MX_GPIO_Init`, and the TIM init path.
- 2027-01-01: Joanne confirmed at 3:09 PM PT that Reel 2 `PUL+` and `DIR+` are red wires to the External +5V WAGO (`W027`/`W028`), same as Reel 1, and that Reel 2 steps correctly. Close the `PUL+`/`DIR+` 5 V source check. Only alarm verification stays open.
- 2027-01-01: Move Reel 1 Motor `PUL-` from `CN10-4` / `PE9` / `TIM1_CH1` to `CN9-24` / `PF8` / `TIM13_CH1` AF9 so TIM1 is free for lamp-driver-revB1. Firmware on this branch expects the wire on `CN9-24`. Status PLANNED until Joanne moves the wire in the same session as the flash. `CN10-4` / `PE9` is reserved `LAMP1` `TIM1_CH1` and is not yet wired. Also reserve `CN10-6` `PE11` `LAMP2`, `CN10-10` `PE13` `LAMP3`, `CN10-28` `PE14` `LAMP4`, `CN10-20` `PE7` Keyence perf trigger, `CN10-30` `PE15` `TIM1_BKIN`, `CN10-32` `PB10` `CAM_TRIG`, and `CN10-34` `PB11` `CAM_EXPO`.
- 2027-01-02: Match SBL-WIR-013 v1.0. Reserve `CN9-18` / `PE5` `TIM9_CH1` AF3 as the `PERF_TRIG` mirror / timestamp input, split from the same opto output as `PE7` on DIN-2 Pos 4/5. Record `CN8-7` `+3V3` to DIN-2 Pos 8 for `SN65HVD230` CAN1 VCC and the 4.7 kΩ `CAM_EXPO` pull-up. Record `CN10-17` GND as the planned lamp-driver-revB1 J3 signal-ground tie. SBL-WIR-013 v1.0 page 8 documents the Reel 1 `PUL-` move (`W020` white, `CN10-4` → `CN9-24`). SBL-WIR-012 v2.1 still shows the old landing until its v3.0.
- 2027-01-02: Configure `PE9`/`PE11`/`PE13`/`PE14` TIM1 CH1–CH4 for bench lamp testing. Wiring stays PLANNED. Rename DIN-2 to DIN-U / DIN-L per SBL-WIR-013 v1.1/v1.2, record DIN-3 as the TTA3510 lamp J3 breakout, OPTO-1 as the installed 4-channel 6N137 `B0HV1PRW8X`, and the v1.2 2.2 kΩ 1/2 W series resistor on `W106` between DIN-L Pos 2 and OPTO-1 `IN1+`.
