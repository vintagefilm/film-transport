"""Bench facts for the DDR5X Windows 11 PC.

These match the machine this shell is written for. They are defaults, not
a requirement that the hardware be attached: the app runs without them.
"""

# FLIR Blackfly S, USB3, color, 2448 x 2048. Spinnaker / PySpin.
BLACKFLY_MODEL = "BFS-U3-50S5C-C"
BLACKFLY_SERIAL = "20419253"
BLACKFLY_WIDTH = 2448
BLACKFLY_HEIGHT = 2048

# NUCLEO-F767ZI ST-LINK virtual COM port (USART3).
NUCLEO_PORT = "COM3"
NUCLEO_BAUD = 115200
# U575 panel ST-LINK port on DDR5X. The encoder panel must not open it.
PANEL_PORT = "COM5"
# 2500 PPR quadrature, 4x. turns = pos / 10000.
ENCODER_COUNTS_PER_REV = 10000

# motor-767 motion scale (see motor-767/README.md). 16 frames/rev.
PULSES_PER_REV = 4000
PULSES_PER_FRAME = 250
RUN_FPS_DEFAULT = 24

APP_NAME = "Open Film Scanner"
APP_VERSION = "0.1-alpha"
ORGANIZATION = "Vintage Film"
# Process-wide Windows taskbar identity. Set before any window is shown.
APP_USER_MODEL_ID = "VintageFilm.OpenFilmScanner.PCHost"
DATA_DIR_NAME = "OpenScannerPC"
