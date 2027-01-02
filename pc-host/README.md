# Open Film Scanner — PC host (v0.1-alpha)

Windows 11 desktop shell for the scanner bench on `DDR5X`.

It shows a live camera viewport and the NUCLEO-F767ZI text console. It does
not move the real transport yet. Play, step and counter reset work on the
**mock** Nucleo so the UI can be tried with nothing plugged in. On the live
`COM3` console those buttons are refused on purpose: the firmware does not
accept them there.

This tree does not build or flash `motor-767/` or `panel/`. It only reads
their contracts:

| Source | What the host copies |
|---|---|
| `motor-767/Core/Src/motor_hw.c` `motor_hw_log` | The 4 Hz status line (`LINK`/`WAIT`, transport, `dir`, `hz`, `rpm`, `frame`, `tension`, `lamp`, `alm`, `fault`, `drop`, `err`, `wind`, `alm1`, `alm2`, `lat1`, `lat2`, `acfg`) |
| `motor-767/Core/Src/console.c` | USART3 bench commands: `help`, `?`, `enc`, `enc 1\|2\|3`, `enc stream` / `enc watch`, `enc stop`, `enc zero`, `lamp test 1`–`4`, `lamp stop` |
| `common/link_protocol.h` | v1 binary frames: `0xA5`, CRC-8 poly `0x07` init 0, little-endian. Types `0x10` `0x11` `0x12` `0x80` |

`USART3` (ST-LINK, `COM3`, 115200 8N1) is the text console. The binary link
runs today on `UART4` between the U575 panel and the F767. The PC codec is
ready for Phase 2; it is not written to `COM3`.

## Hardware this build knows about

- Camera: FLIR Blackfly S `BFS-U3-50S5C-C`, USB3, 2448×2048, serial `20419253`, via Spinnaker `PySpin`.
- Controller: `NUCLEO-F767ZI` on `COM3`.
- PC: Windows 11 Pro, Python 3.12.10. UI stack is PySide6, pyserial, numpy. `PySpin` is optional so the window still opens when Spinnaker is not installed.

## Run it on DDR5X

From `pc-host`:

```powershell
powershell -ExecutionPolicy Bypass -File .\Setup-ScannerPC.ps1
```

That creates `.venv` with Python 3.12, installs `requirements.txt`, and
looks for a PySpin wheel. Then either double-click `Start-ScannerPC.vbs`
(no console) or, while bringing it up, keep the traceback visible:

```powershell
.\.venv\Scripts\python.exe -m scanner_pc
```

First launch uses **Auto** camera (Spinnaker if a camera answers, otherwise
the mock gate) and the **Mock Nucleo**. The viewport should show a 16mm
frame with moving perforations, and the right-hand panel should show
`LINK` / `STOP` updating about four times a second. The transport buttons
move that mock: Play runs at 24 fps (6000 Hz, 90.00 rpm, the motor-767
scale of 250 pulses/frame and 4000 pulses/rev).

Logs and the last window / COM port / camera settings go to
`%LOCALAPPDATA%\OpenScannerPC\`. Fatal Python tracebacks land in
`logs\crash.log`. `faulthandler` covers hard crashes (a bad PySpin or Qt
load) in `logs\faulthandler.log`.

The process sets a Windows AppUserModelID (`VintageFilm.OpenFilmScanner.PCHost`)
so the taskbar button is not grouped with other `pythonw.exe` windows.

### Mock only

Leave the camera backend on **Auto** or choose **Mock Camera**, and the
scanner backend on **Mock Nucleo**. No SDK, no board.

The **Lamp Test** tab sends `lamp test 1`–`4` and `lamp stop` on the same
Nucleo console. Stop stays available while connected. Disconnect and close
send `lamp stop` if the port is still open. Older firmware answers
`unknown command`.

The **F767 Encoders** card sits beside the U575 panel. It polls `enc`
about six times a second and shows ENC1 Gate, ENC2 Supply / Dancer 1, and
ENC3 Take-Up / Dancer 2 as counts, revolutions (`pos / 10000`), and rpm.
**Zero** sends `enc zero 1|2|3`; **Zero All** sends `enc zero`. The card
does not start `enc stream`, because the F767 treats the next key as
"stop streaming" and drops the rest of that line. The 4 Hz `LINK` line is
shown in the card's status strip, including `wind`, `alm1` and `alm2`. Connect prefers `COM3`. `COM5` is the
U575 panel port and is not opened from this card. Close PuTTY first if
the port is busy.

The **GL60 II CAN** row on that card sends the F767 `can` bench commands
on the same `COM3` connection: `can scan`, `can status`, `can enable`,
`can disable`, and Stage 4 `can pulse`. Encoder polling pauses until the
CAN reply finishes. The board needs the CAN1 CLI firmware for those
commands to answer.

The command line under the readouts is the USART3 console, not the
transport bar. `help` and `enc` behave like `console.c`. Typing `play`
there answers `unknown command`, on the mock and on the real board.
Use the painted transport buttons for Play / Rev / Step / Zero.

The U575 card has **Feed: A-wind / B-wind** and **Take-up: A-wind / B-wind**.
They follow the firmware status, grey out while the transport is moving,
and are stored in the app config. On every connect the host sends
`wind <feed> <takeup>` to the Nucleo. The mock accepts the same command.

### Blackfly S, when the SDK is installed

1. Install the Teledyne **Spinnaker SDK** for Windows, including the USB3 driver. Use the same SDK build as the Python wheel.
2. Install the **Python 3.12** wheel, `spinnaker_python-*-cp312-cp312-win_amd64.whl` (the module name is `PySpin`). Either:
   - put the wheel in `pc-host\wheels\` and re-run `Setup-ScannerPC.ps1`, or
   - set `PYSPIN_WHEEL` to the `.whl` path and re-run the script, or
   - `.\.venv\Scripts\python.exe -m pip install C:\path\to\that.whl`
3. Plug in the Blackfly on a USB3 port. In the camera panel choose **Spinnaker (PySpin)**, Refresh, and Connect. Serial `20419253` is preferred when it is in the list.
4. **Free-Run / Continuous** streams frames. **Hardware Trigger Line 0** calls `TriggerSource = Line0`, `TriggerSelector = FrameStart`, rising edge. The camera panel says so when PySpin cannot be imported, instead of crashing at startup.

`PySpin` is imported only inside the Spinnaker backend, on the camera
worker thread. Acquisition releases each image, then `EndAcquisition`,
`DeInit`, `CameraList.Clear`, and `System.ReleaseInstance`.

Pixels are taken as `RGB8`, `BGR8`, or `Mono8` when the camera is already
in that format, otherwise converted to `RGB8`. The viewport keeps aspect
and can switch between fit-to-window and 1:1. **Snapshot PNG** writes the
current frame.

### Live F767 on COM3

Scanner backend **Real Serial (COM)**, port `COM3` (selected by default
when it is present), baud fixed at **115200 8N1**. Connect. The readouts
follow `motor_hw_log`. `help`, `enc`, `enc zero`, `enc stream`, and
`enc stop` are sent as carriage-return terminated lines, capped at 95
characters (`LINE_MAX` in `console.c`).

The transport bar stays clickable so the refusal is visible: the amber
line says two-way transport control waits on Phase 2, and the click is
written to the log as a notice. Nothing like `PLAY` is written to the port.
While `enc stream` is running the firmware itself stops printing the 4 Hz
line; the mock does the same.

## Tests

On the PC, or on a Linux checkout with Python 3.12:

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements-dev.txt
.\.venv\Scripts\python.exe -m pytest
```

```sh
python3 -m venv .venv
.venv/bin/pip install -r requirements-dev.txt
.venv/bin/pytest
```

The suite covers the status-line parser (including the `console.c` strings
that must *not* parse as status, and the encoder line it prints), the
`0xA5` CRC-8 codec, the mock camera, the mock Nucleo, the serial backend
with a fake port, and a headless PySide6 smoke test
(`QT_QPA_PLATFORM=offscreen`) that opens the window, receives a mock frame,
and plays the mock transport.

## Layout

```
pc-host/
  Setup-ScannerPC.ps1      venv + requirements + PySpin wheel check
  Start-ScannerPC.vbs      no-console launcher
  scanner_pc/
    app.py                 entry, crash log, AppUserModelID
    main_window.py
    camera/                CameraBackend, Spinnaker, mock 16mm gate, worker
    transport/             status line, serial console, mock Nucleo, link_protocol.py
    widgets/               viewport, panels, painted transport bar
  tests/
```

Per-PC files (not in git): `%LOCALAPPDATA%\OpenScannerPC\config.json`,
`logs\`, `snapshots\`.

## Phase 2

`scanner_pc/transport/link_protocol.py` encodes and decodes the v1 frame
from `common/link_protocol.h`:

| Type | Direction today | Payload |
|---|---|---|
| `0x10` PANEL_STATE | panel → F767, 5 Hz and on change | version, transport, framing i16, exposure u16, flags, fps_set |
| `0x11` STEP | panel → F767, one per press | seq u8, frames i8. A repeated seq is a duplicate |
| `0x12` COUNTER_RESET | panel → F767, three copies of each seq | seq u8. Act once per seq |
| `0x80` TELEMETRY | F767 → panel, ~10 Hz | version, transport, flags u16, frame i32, fps×100, panel_rx |

Phase 2 is the part that lets this PC send `PANEL_STATE`, `STEP` and
`COUNTER_RESET` and apply `TELEMETRY`, on whatever port the firmware grows
for a host. That port is not `COM3` today. `COM3` stays the text console
(status and `enc`). Do not inject `0xA5` bytes into the text console; the
line editor would treat them as junk or as a key that stops `enc stream`.

Rules the codec's callers still have to keep, same as the two boards: the
film moves only with tension on and the preview lamp off; a repeated `seq`
does nothing; counter reset is idempotent per `seq`.
