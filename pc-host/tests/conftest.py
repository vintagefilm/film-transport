"""Headless Qt for the smoke test. Harmless for the pure unit tests."""

import os

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
