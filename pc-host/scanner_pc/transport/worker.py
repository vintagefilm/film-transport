"""Background thread for the Nucleo console.

The UI thread only posts commands. The worker owns the backend, so
pyserial reads never block the window.
"""

from __future__ import annotations

import queue
import time

from PySide6.QtCore import QThread, Signal

from scanner_pc.hardware import NUCLEO_BAUD
from scanner_pc.transport.backend import ConsoleLine, TransportAction, TransportError
from scanner_pc.transport.mock import MockNucleoBackend
from scanner_pc.transport.serial_console import SerialConsoleBackend


class NucleoWorker(QThread):
    log_line = Signal(str, str)
    status_received = Signal(object)
    panel_changed = Signal(object)
    connected_changed = Signal(bool)
    notice = Signal(str)
    failed = Signal(str)

    def __init__(self, parent=None) -> None:
        super().__init__(parent)
        self._queue: queue.Queue = queue.Queue()
        self._stop = False
        self._backend = None

    def open_mock(self) -> None:
        self._queue.put(("open", "mock", "", NUCLEO_BAUD))

    def open_serial(self, port: str, baud: int = NUCLEO_BAUD) -> None:
        self._queue.put(("open", "serial", port, baud))

    def close_backend(self) -> None:
        self._queue.put(("close",))

    def send_command(self, command: str) -> None:
        self._queue.put(("command", command))

    def request_transport(self, action: TransportAction) -> None:
        self._queue.put(("transport", action))

    def panel_action(self, action: str, value: int | None = None) -> None:
        self._queue.put(("panel", action, value))

    def shutdown(self) -> None:
        self._stop = True
        self._queue.put(("stop",))
        self.wait(4000)

    def run(self) -> None:
        try:
            while not self._stop:
                self._drain(0.02)
                backend = self._backend
                if backend is None or not backend.connected:
                    continue
                try:
                    lines = backend.poll()
                except TransportError as exc:
                    self.failed.emit(str(exc))
                    self._close_silent()
                    continue
                self._emit_lines(lines)
                status = backend.status()
                if status is not None and lines:
                    self.status_received.emit(status)
                if lines:
                    self._emit_panel(backend)
        finally:
            self._close_silent()

    def _drain(self, wait_s: float) -> None:
        deadline = time.monotonic() + wait_s
        while not self._stop:
            timeout = deadline - time.monotonic()
            if timeout <= 0 and not self._queue.empty():
                timeout = 0
            elif timeout <= 0:
                return
            try:
                item = self._queue.get(timeout=timeout)
            except queue.Empty:
                return
            self._handle(item)
            while True:
                try:
                    item = self._queue.get_nowait()
                except queue.Empty:
                    return
                self._handle(item)

    def _handle(self, item: tuple) -> None:
        op = item[0]
        if op == "stop":
            self._stop = True
            return
        if op == "close":
            self._close_silent()
            self.connected_changed.emit(False)
            self.notice.emit("Nucleo disconnected.")
            return
        if op == "open":
            _, kind, port, baud = item
            self._open(kind, port, baud)
            return
        if op == "command":
            self._command(item[1])
            return
        if op == "transport":
            self._transport(item[1])
            return
        if op == "panel":
            self._panel(item[1], item[2])

    def _open(self, kind: str, port: str, baud: int) -> None:
        self._close_silent()
        try:
            if kind == "mock":
                backend = MockNucleoBackend()
                backend.connect("MOCK", baud)
            elif kind == "serial":
                backend = SerialConsoleBackend()
                backend.connect(port, baud)
            else:
                raise TransportError(f"Unknown Nucleo backend {kind!r}.")
        except TransportError as exc:
            self.failed.emit(str(exc))
            self.connected_changed.emit(False)
            return
        self._backend = backend
        self.connected_changed.emit(True)
        if kind == "mock":
            self.notice.emit("Mock Nucleo connected. Transport buttons move the simulated gate.")
        else:
            self.notice.emit(
                f"Connected to {port} at {baud} 8N1. "
                "Status and enc commands are live. Transport buttons are not sent."
            )
        # Pull the boot banner and the first status line without waiting a tick.
        try:
            self._emit_lines(backend.poll())
            status = backend.status()
            if status is not None:
                self.status_received.emit(status)
        except TransportError as exc:
            self.failed.emit(str(exc))

    def _command(self, command: str) -> None:
        backend = self._backend
        if backend is None or not backend.connected:
            self.failed.emit("Connect the Nucleo before sending a command.")
            return
        try:
            self._emit_lines(backend.send_command(command))
        except TransportError as exc:
            self.failed.emit(str(exc))

    def _transport(self, action: TransportAction) -> None:
        backend = self._backend
        if backend is None or not backend.connected:
            self.failed.emit("Connect the Nucleo before using the transport bar.")
            return
        try:
            ack = backend.request_transport(action)
        except TransportError as exc:
            self.failed.emit(str(exc))
            return
        self.log_line.emit("info", ack.message)
        status = backend.status()
        if status is not None and ack.applied:
            self.status_received.emit(status)
        self._emit_panel(backend)

    def _panel(self, action: str, value: int | None) -> None:
        backend = self._backend
        if backend is None or not backend.connected:
            self.failed.emit("Connect the Nucleo before using the panel.")
            return
        handler = getattr(backend, "panel_action", None)
        if handler is None:
            self.failed.emit("This Nucleo backend has no panel actions.")
            return
        try:
            ack = handler(action, value)
        except TransportError as exc:
            self.failed.emit(str(exc))
            return
        self.log_line.emit("info", ack.message)
        if not ack.applied:
            self.notice.emit(ack.message)
        status = backend.status()
        if status is not None:
            self.status_received.emit(status)
        self._emit_panel(backend)

    def _emit_panel(self, backend) -> None:
        snapshot = getattr(backend, "panel_snapshot", None)
        if callable(snapshot):
            self.panel_changed.emit(snapshot())

    def _emit_lines(self, lines: list[ConsoleLine]) -> None:
        for line in lines:
            self.log_line.emit(line.direction, line.text)

    def _close_silent(self) -> None:
        backend = self._backend
        self._backend = None
        if backend is not None:
            try:
                backend.disconnect()
            except Exception:
                pass
