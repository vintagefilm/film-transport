# 767 motor control board

Firmware for the board that runs the film transport: the feed and take-up
reel motors, the dancer arms, the framing motor, the preview lamp, and the
frame counter. It takes its orders from the control panel (`../panel/`) over
a serial link and reports back.

This folder is a placeholder. The code goes here; please work on a branch and
open a pull request, so changes can be reviewed before they reach `main`.

## The link (fixed)

`../common/link_protocol.h` is the contract between the two boards. Include
it, do not copy it. If a change is needed, change it there in the same pull
request, and bump `LINK_PROTOCOL_VERSION` if the meaning of a field changes.

- 3.3 V UART, 115200 baud, 8N1. Cross TX and RX with the panel and join the
  grounds. The panel's side: TX = PC10 (CN8 pin 6), RX = PC11 (CN8 pin 8),
  GND (CN8 pin 11).
- Frames: `0xA5 | type | len | payload | crc8` (CRC-8, polynomial 0x07,
  init 0, over type, len and payload; `link_crc8()`). Little-endian fields.
  Ignore unknown types and extra payload bytes.

What the panel sends:

| Type | When | Payload |
|---|---|---|
| `0x10` PANEL_STATE | every 200 ms and on every change | version, transport, framing (-500..+500), exposure (0..1000 = 0-100 %), flags (bit 0 tension, bit 1 preview lamp), fps_set (run speed chosen on the panel: 6, 12, 16, 18 or 24) |
| `0x11` STEP | once per step press | seq (counts up; a repeat is a duplicate), frames (+1 / -1) |
| `0x12` COUNTER_RESET | when the operator holds the counter on the screen for 1 s | seq (sent three times; act on each seq once). Set the frame counter to 0 at the current film position. |

What the motor board must send:

| Type | When | Payload |
|---|---|---|
| `0x80` TELEMETRY | about 10 times a second | version, transport (what it is actually doing), flags, frame counter (i32), fps x 100, panel_rx (u8: good PANEL_STATE frames received, mod 256) |

panel_rx lets the panel notice a broken panel->motor wire: while it hears
telemetry but panel_rx stops changing for 1 s, it shows LINK LOST and latches
STOP. Send it in every TELEMETRY.

Telemetry flags, shown on the panel as lamps: bit 0 MOTOR (transport motor
turning), bit 1 PREVIEW (preview lamp on), bit 2 TENSION (film is under
tension), bit 3 LIMIT (framing at the end of its travel). More bits can be
added; the panel needs a matching lamp.

Transport values: 0 stop, 1 pause, 2 play, 3 play reverse, 4 fast forward,
5 fast reverse.

## Rules the motor board must keep

The panel already enforces these, but the motor board is the one moving
film, so it must enforce them too:

1. The film moves only while tension is on and the preview lamp is off.
   Ignore play, fast wind and STEP otherwise.
2. When tension goes off, or the preview lamp goes on, stop the transport.
3. If no PANEL_STATE arrives for 1 s (`LINK_LOSS_MS`), stop the transport,
   and stay stopped (latched): when PANEL_STATE comes back, do not resume the
   old transport. Move again only after the transport field has been STOP
   at least once since the link returned (the panel sends STOP after a link
   loss, and the operator then presses play again).
4. Run PLAY (forward and reverse) at fps_set, or as close below it as the
   film allows, and report the real speed in TELEMETRY fps. fps_set is also
   the speed to write into the video output metadata (to be designed).
5. Set the TENSION flag only once the film is actually taut (the panel shows
   "TENSIONING" until then), and clear it when tension is released.

## How to test without the panel

`../panel/pc/machine-sim.ps1` is a PC stand-in for this board. It shows the
expected behaviour: the frame counter at 24 fps (8x for fast wind), tension
taking a second to come up, and the rules above. The motor board's real
behaviour should match it.

## Not designed yet

These are open and need decisions before or while the code is written:

- The board itself: which MCU and board ("767", presumably an STM32F767 /
  NUCLEO-F767ZI?), and which UART and pins it uses for the link.
- Pin list and wiring diagram.
- Motors and drivers: feed and take-up reel motors, the capstan or sprocket
  drive for the transport, the framing motor; driver type (stepper, BLDC, DC
  with encoder) and how each is controlled.
- Tension control: how the dancer arms are read (potentiometer, encoder,
  Hall sensor) and the control loop that holds tension on the feed and
  take-up motors; tension set point; what happens at the reel ends.
- Preview lamp: hardware, how it is switched or dimmed. (Exposure from the
  panel is for the capture lamp, which is a separate system.)
- Frame counting: sensor (perforation sensor, encoder on the sprocket) and
  where the count is kept when the power goes off.
- Speeds: play and fast-wind speeds, ramps for starting and stopping.
- Framing: what framing -500..+500 means in steps or millimetres; limit
  switches.
- Faults: what to report to the panel (film break, motor stall, overcurrent)
  and how. A new TELEMETRY flag or a new frame type would carry it.
