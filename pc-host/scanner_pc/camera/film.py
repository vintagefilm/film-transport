"""Synthetic 16mm gate image.

Drawn with NumPy so the mock camera stays inside the required dependencies.
The picture (not the film base) follows exposure and gain: exposure scales
brightness around 8000 µs = 1.0, gain adds the same decibel scale a camera
uses and, above 0 dB, a little noise. Hardware-triggered frames get an
amber bar on the top edge and hold the perforations still; free-run creeps
the perforations so the viewport is obviously live.
"""

from __future__ import annotations

import numpy as np

_BASE = np.array([34, 28, 20], dtype=np.uint8)
_GATE = np.array([10, 11, 14], dtype=np.uint8)
_HOLE = np.array([6, 6, 8], dtype=np.uint8)
_PALETTE = np.array(
    [
        [192, 192, 192],
        [192, 192, 32],
        [32, 192, 192],
        [32, 180, 48],
        [192, 32, 192],
        [192, 32, 40],
        [40, 48, 192],
        [16, 16, 16],
    ],
    dtype=np.float32,
)

# 5x7 glyphs, left to right, top to bottom. '1' is ink.
_FONT = {
    "0": ("01110", "10001", "10011", "10101", "11001", "10001", "01110"),
    "1": ("00100", "01100", "00100", "00100", "00100", "00100", "01110"),
    "2": ("01110", "10001", "00001", "00010", "00100", "01000", "11111"),
    "3": ("01110", "10001", "00001", "00110", "00001", "10001", "01110"),
    "4": ("00010", "00110", "01010", "10010", "11111", "00010", "00010"),
    "5": ("11111", "10000", "11110", "00001", "00001", "10001", "01110"),
    "6": ("00110", "01000", "10000", "11110", "10001", "10001", "01110"),
    "7": ("11111", "00001", "00010", "00100", "01000", "01000", "01000"),
    "8": ("01110", "10001", "10001", "01110", "10001", "10001", "01110"),
    "9": ("01110", "10001", "10001", "01111", "00001", "00010", "01100"),
    "A": ("01110", "10001", "10001", "11111", "10001", "10001", "10001"),
    "E": ("11111", "10000", "10000", "11110", "10000", "10000", "11111"),
    "F": ("11111", "10000", "10000", "11110", "10000", "10000", "10000"),
    "M": ("10001", "11011", "10101", "10101", "10001", "10001", "10001"),
    "R": ("11110", "10001", "10001", "11110", "10100", "10010", "10001"),
    "+": ("00000", "00100", "00100", "11111", "00100", "00100", "00000"),
    "-": ("00000", "00000", "00000", "11111", "00000", "00000", "00000"),
    " ": ("00000", "00000", "00000", "00000", "00000", "00000", "00000"),
}


def aperture_rect(width: int, height: int) -> tuple[int, int, int, int]:
    """Image area inside the film strip, in pixels (x0, y0, x1, y1)."""
    strip = _strip_rect(width, height)
    return _aperture(width, height, strip)


def perf_rects(
    width: int,
    height: int,
    frame_number: int,
    *,
    hardware: bool,
) -> list[tuple[int, int, int, int]]:
    """Perforation rectangles (x0, y0, x1, y1), clipped to the frame."""
    x0, y0, x1, y1 = _strip_rect(width, height)
    pitch = max(10, int(height * 0.09))
    ph = max(4, int(pitch * 0.46))
    pw = max(4, int(width * 0.034))
    px = x0 + max(2, int(width * 0.012))
    if px + pw > x1:
        pw = max(1, x1 - px)
    phase = 0 if hardware else (frame_number * 7) % pitch
    y = y0 + (pitch - ph) // 2 - phase
    rects: list[tuple[int, int, int, int]] = []
    while y < y1:
        top = max(y, y0)
        bot = min(y + ph, y1)
        if bot > top:
            rects.append((px, top, px + pw, bot))
        y += pitch
    return rects


def render_frame(
    width: int,
    height: int,
    frame_number: int,
    exposure_us: float,
    gain_db: float,
    trigger_mode: str,
    seed: int = 0,
) -> np.ndarray:
    """Return an RGB ``uint8`` image of shape ``(height, width, 3)``."""
    if width < 16 or height < 16:
        raise ValueError("frame must be at least 16x16")
    hardware = trigger_mode == "hardware_line0"
    image = np.empty((height, width, 3), dtype=np.uint8)
    image[:] = _GATE
    sx0, sy0, sx1, sy1 = _strip_rect(width, height)
    image[sy0:sy1, sx0:sx1] = _BASE
    for px0, py0, px1, py1 in perf_rects(width, height, frame_number, hardware=hardware):
        image[py0:py1, px0:px1] = _HOLE
    ax0, ay0, ax1, ay1 = _aperture(width, height, (sx0, sy0, sx1, sy1))
    _paint_picture(image, ax0, ay0, ax1, ay1, frame_number, exposure_us, gain_db, seed)
    _stroke(image, ax0, ay0, ax1, ay1, (8, 8, 8))
    scale = 3 if height >= 500 else 2 if height >= 180 else 1
    label = f"FRAME {frame_number:+07d}"
    _blit(image, label, ax0 + 6, max(ay0 + 4, ay1 - 6 - 7 * scale), scale, (236, 236, 230))
    if hardware:
        image[0:3, :] = (214, 150, 42)
    return image


def _strip_rect(width: int, height: int) -> tuple[int, int, int, int]:
    x0 = max(0, int(width * 0.045))
    x1 = min(width, max(x0 + 8, int(width * 0.975)))
    y0 = max(0, int(height * 0.03))
    y1 = min(height, max(y0 + 8, int(height * 0.97)))
    return x0, y0, x1, y1


def _aperture(width: int, height: int, strip: tuple[int, int, int, int]) -> tuple[int, int, int, int]:
    sx0, sy0, sx1, sy1 = strip
    pw = max(4, int(width * 0.034))
    px = sx0 + max(2, int(width * 0.012))
    ax0 = min(sx1 - 2, px + pw + max(4, int(width * 0.018)))
    ay0 = min(sy1 - 2, sy0 + max(4, int(height * 0.07)))
    ax1 = max(ax0 + 1, sx1 - max(3, int(width * 0.02)))
    ay1 = max(ay0 + 1, sy1 - max(3, int(height * 0.07)))
    return ax0, ay0, ax1, ay1


def _paint_picture(
    image: np.ndarray,
    x0: int,
    y0: int,
    x1: int,
    y1: int,
    frame_number: int,
    exposure_us: float,
    gain_db: float,
    seed: int,
) -> None:
    ah = y1 - y0
    aw = x1 - x0
    if ah <= 0 or aw <= 0:
        return
    yy = np.linspace(0.0, 1.0, ah, dtype=np.float32)[:, None, None]
    xx = np.linspace(0.0, 1.0, aw, dtype=np.float32)
    index = np.minimum((xx * _PALETTE.shape[0]).astype(np.int32), _PALETTE.shape[0] - 1)
    picture = _PALETTE[index][None, :, :] * (0.80 + 0.20 * yy)
    pos = (frame_number % 48) / 48.0
    slit = (np.abs(xx - pos) < 0.012).astype(np.float32)
    picture = picture * np.where(slit, 0.22, 1.0)[None, :, None]
    bright = float(np.clip(exposure_us / 8000.0, 0.02, 6.0))
    bright *= float(10 ** (np.clip(gain_db, -6.0, 24.0) / 20.0))
    picture *= bright
    if gain_db > 0.05:
        rng = np.random.default_rng(seed + (frame_number & 0xFFFF))
        sigma = float(gain_db) * 0.7
        picture += rng.normal(0.0, sigma, picture.shape).astype(np.float32)
    np.clip(picture, 0, 255, out=picture)
    image[y0:y1, x0:x1] = picture.astype(np.uint8)


def _stroke(image: np.ndarray, x0: int, y0: int, x1: int, y1: int, color: tuple[int, int, int]) -> None:
    image[y0:y0 + 1, x0:x1] = color
    image[y1 - 1:y1, x0:x1] = color
    image[y0:y1, x0:x0 + 1] = color
    image[y0:y1, x1 - 1:x1] = color


def _blit(
    image: np.ndarray,
    text: str,
    x: int,
    y: int,
    scale: int,
    color: tuple[int, int, int],
) -> None:
    height, width = image.shape[:2]
    cursor = x
    for char in text:
        glyph = _FONT.get(char)
        if glyph is None:
            cursor += 6 * scale
            continue
        # 1px shadow so the counter stays readable on a bright bar.
        _stamp(image, glyph, cursor + scale, y + scale, scale, (0, 0, 0), width, height)
        _stamp(image, glyph, cursor, y, scale, color, width, height)
        cursor += 6 * scale


def _stamp(
    image: np.ndarray,
    glyph: tuple[str, ...],
    x: int,
    y: int,
    scale: int,
    color: tuple[int, int, int],
    width: int,
    height: int,
) -> None:
    for row, bits in enumerate(glyph):
        for col, bit in enumerate(bits):
            if bit != "1":
                continue
            x0 = x + col * scale
            y0 = y + row * scale
            x1 = min(width, x0 + scale)
            y1 = min(height, y0 + scale)
            if x1 <= 0 or y1 <= 0 or x0 >= width or y0 >= height:
                continue
            image[max(0, y0):y1, max(0, x0):x1] = color
