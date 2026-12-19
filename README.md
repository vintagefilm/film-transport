# film-transport

Control electronics for a film transport: a touchscreen control panel and the
767 motor control board, two STM32 boards talking over a serial link.

| Folder | What |
|---|---|
| `panel/` | The control panel: NUCLEO-U575ZI-Q with the Riverdi 3.5" touchscreen, two NeoKey 1x4 key boards and two rotary dials. TouchGFX app. |
| `motor-767/` | NUCLEO-F767ZI HAL motor board for one StepperOnline iSV57T-180S. Speaks `common/link_protocol.h` to the panel over UART4. STM32CubeIDE project. See its README. |
| `common/` | `link_protocol.h`, the link between the two boards. Both builds use it. |
| `hal-cubeide/`, `lcd-demo/`, `hal/`, `/` | Earlier bring-up demos for the Nucleo and the display (below). |

## Control panel (`panel/`)

TouchGFX 4.27 app, landscape 480 x 320, built from Riverdi's TouchGFX board
setup for this kit (FreeRTOS, DMA2D).

**Screen:** FPS SET button (top left; each touch steps 6, 12, 16, 18, 24 fps, the run speed sent to the motor board); frame counter, fps and timecode from the motor board; the
transport state; TENSION and preview LAMP buttons above the framing and
exposure dials; four status lamps reported by the motor board (MOTOR,
PREVIEW, TENSION, LIMIT); six touch buttons for the transport.

**Keys** (two Adafruit NeoKey 1x4 side by side, read as one row left to right):

| spare | fast reverse | step back | reverse play/stop | play/stop | step forward | fast forward | spare |
|---|---|---|---|---|---|---|---|

Pressing the key of what is running stops it; there is no separate STOP.
Key lights and the six screen buttons: white at rest, green while running,
red after being stopped; the step keys flash green; spare keys stay dark.
The table is `KEY_MAP`, written in that physical order (a board mounted the other way round is flipped with `BOARD_REVERSED`), in `panel/TouchGFX/gui/src/model/Model.cpp`.

**Counter reset:** hold the frame counter on the screen for a second (it turns
amber) to zero it at the current film position. The panel sends COUNTER_RESET;
the motor board keeps the count, so it does the zeroing.

**Dials:** dial A sets framing (-500..+500, push to centre), dial B exposure
(0-100 %, push for 50 %).

**Link light** (top right): green "767 LINK OK", amber "PC SIMULATOR",
red "LINK LOST". If the link drops while the film moves, the panel goes to
STOP and stays there; reconnecting does not restart anything.

**Rules:** the film moves only with tension on and the preview lamp off;
turning the lamp on or tension off stops it. A transport key pressed while
the film may not move shows why on screen.

**I2C boards:** two Stemma QT chains, one per side. Wiring drawing (bottom view, with the motor board link): [docs/panel-wiring-bottom.png](docs/panel-wiring-bottom.png).

| Chain | Boards | SCL (yellow, "C") | SDA (blue, "D") | 3V3 (red, "Vin") | GND (black) |
|---|---|---|---|---|---|
| Left (I2C3) | reverse NeoKey, framing dial | PC0, CN9 pin 11 | PC1, CN9 pin 9 | CN8 pin 7 | CN9 pin 12 |
| Right (I2C4) | forward NeoKey, exposure dial | PF14, CN10 pin 8 | PF15, CN10 pin 12 | IOREF, CN8 pin 3 | CN10 pin 5 |

The firmware finds the boards by product number at any address from 0x30 to
0x3F on either chain (NeoKey 4980, encoders 4991/5880), up to three NeoKeys
and two dials, and picks up boards plugged in while it runs. The left chain
comes first: its NeoKey is the reverse row and its dial is framing. Two
boards on different chains may share an address. PF14/PF15 were TouchGFX
debug outputs; regenerating from the .ioc in CubeMX would put them back.

**Link to the motor board:** USART3, 3.3 V, 115200 8N1. Panel TX = PC10 (CN8
pin 6) to the motor board's RX, panel RX = PC11 (CN8 pin 8) from its TX, GND
(CN8 pin 11). Messages: `common/link_protocol.h`.

**Without the motor board:** the panel sends the same frames on the ST-LINK
USB serial port, and `panel/pc/machine-sim.ps1` answers in the motor board's
place (frame counter, tension, lamp, the same rules):

**Double-click `panel\pc\Start-Machine-Simulator.bat`** to start it; close the
window to stop it. It finds the panel by itself, even with a second Nucleo
(the motor board) plugged in, and waits if the panel is not running yet. From a
prompt it is:

    powershell -ExecutionPolicy Bypass -File panel\pc\machine-sim.ps1   # Ctrl+C stops it

The panel's frame counter only moves while the simulator or the motor board
is answering; the panel itself does not count frames. When the motor board is
on the wire, the panel listens only to it and ignores the simulator.

**Build and flash:** `panel/flash.ps1` builds with the TouchGFX CLI and
flashes internal flash plus the board's W25Q64 (fonts live there) with
Riverdi's external loader. The TouchGFX framework is not in git: `flash.ps1`
copies it from your TouchGFX install (default `E:\TouchGFX\4.27.0`, change
with `-TouchGFX`). `panel/verify.ps1` reads the panel's state over the
ST-LINK, can fake inputs (`-Action n`, `-Key 1..12`, `-TurnA n`, `-TurnB n`,
`-PushDial 1|2`) and saves the screen as a PNG.

Note: the board files were generated by TouchGFX Generator 4.25; one line in
`TouchGFX/target/generated/STM32DMA.cpp` is changed for the 4.27 framework
(solid fills now pass RGB565 straight to the DMA2D).

## Bring-up demos
Minimal bare-metal LED blink for the **NUCLEO-U575ZI-Q** (STM32U575, Cortex-M33).
Blinks the green LED **LD1 (PC7)** at 1 Hz. No HAL, no CubeMX: one C file, a
startup file, a linker script and a Makefile.

## Three versions

| Folder | What | Output |
|---|---|---|
| `/` | bare-metal, registers only (~240 bytes), LD1 green at 1 Hz | `blink.bin` |
| `hal/` | ST STM32CubeU5 HAL (`HAL_GPIO_TogglePin`, `HAL_Delay`), LD1 green at 1 Hz | `blink-hal.bin` |
| `hal-cubeide/` | HAL, 160 MHz clock: **LD1 green, LD2 blue, LD3 red in turn, 1 s each**. Built with STM32CubeIDE's GCC and verified on the board | `blink-hal-cubeide.bin` |

`hal-cubeide/` on Windows: `build.ps1` builds against the local STM32Cube
repository (`STM32Cube_FW_U5_V1.7.0`), and `flash-and-verify.ps1` flashes over
the ST-LINK with STM32_Programmer_CLI, then reads the pin levels of PC7, PB7
and PG2 to show the three LEDs lighting in turn (`-NoFlash` only reads).
LD3 (PG2) is on port G, which is powered from VDDIO2, so the code enables it
with `HAL_PWREx_EnableVddIO2()`.

## Riverdi 3.5" display demo (`lcd-demo/`)

For the **Riverdi RVA35HI-NUCLEO144A** display kit plugged onto the board
(ILI9488 controller, 320 x 480, used here in landscape). The panel is driven
over an 8-bit 8080 bus by the FMC: DB0..7 on PD14 PD15 PD0 PD1 PE7 PE8 PE9
PE10, CS = PD7 (NE1), WR = PD5, RD = PD4, RS = PE4 (FMC_A20), RESET = PE11,
backlight = PB8. Pinout from Riverdi's datasheet rev 1.1; other display
revisions moved some pins.

It shows "Hello from Claude!", eight colour bars (white, yellow, cyan, green,
magenta, red, blue, black) and an uptime counter. `flash-and-verify.ps1` flashes
it and reads a diagnostics struct back over the ST-LINK: the controller ID
(`00 94 88`), the power mode, and one pixel read back from each colour bar.
Output: `lcd-demo.bin`.

The HAL, CMSIS device and CMSIS core files are git submodules pinned to ST's
releases (HAL v1.6.3, CMSIS device v1.4.3). Clone with
`git clone --recursive`, or run `git submodule update --init`.

Flash whichever you like the same way.

## Get the firmware

Every push to `main` is built by GitHub Actions. Download `blink.bin` from the
**latest** release (or from the workflow run's artifacts).

## Flash it

**Drag and drop (easiest):** plug the Nucleo in via the ST-LINK USB port. It
shows up as a USB drive (named `NOD_...`). Copy `blink.bin` onto it. The drive
disappears briefly, then the green LED blinks.

**STM32CubeProgrammer:** Connect (ST-LINK, SWD) → Open file `blink.elf` or
`blink.hex` → Download. For `blink.bin` set the address to `0x08000000`.

**STM32CubeIDE:** File → Import → C/C++ → *Existing Code as Makefile Project*,
pick this folder and the *MCU ARM GCC* toolchain. Build, then debug with an
*STM32 C/C++ Application* config pointing at `build/blink.elf`.

## Build locally

```sh
make            # bare-metal, needs arm-none-eabi-gcc
make -C hal     # HAL version
```

## Retarget

Edit the top of `src/main.c`: `LED_PORT_INDEX` (0=A, 1=B, 2=C…) and `LED_PIN`.
On this board LD2 blue is PB7 (`1`, `7`). LD3 red (PG2) also needs VDDIO2
enabled, so it's not a drop-in change. Other STM32 families need the RCC/GPIO
addresses, `-mcpu` and memory sizes in `linker.ld` updated.
