# nucleo-blink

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
