"""list_devices must drop every camera handle before ReleaseInstance."""

import scanner_pc.camera.spinnaker as spinnaker
from scanner_pc.camera.spinnaker import SpinnakerBackend


class FakeCam:
    live = 0

    def __init__(self):
        FakeCam.live += 1

    def __del__(self):
        FakeCam.live -= 1

    def GetTLDeviceNodeMap(self):
        return self


class FakeList:
    def __init__(self):
        self.cleared = False

    def GetSize(self):
        return 1

    def GetByIndex(self, index):
        assert index == 0
        return FakeCam()

    def Clear(self):
        if FakeCam.live:
            raise RuntimeError("SpinnakerException -1004: camera still referenced")
        self.cleared = True


class FakeSystem:
    def __init__(self):
        self.released = False
        self.cameras = FakeList()

    def GetCameras(self):
        return self.cameras

    def ReleaseInstance(self):
        if FakeCam.live:
            raise RuntimeError("SpinnakerException -1004: camera still referenced")
        self.released = True


class FakePySpin:
    class System:
        instance = None

        @staticmethod
        def GetInstance():
            FakePySpin.System.instance = FakeSystem()
            return FakePySpin.System.instance

    class CStringPtr:
        def __init__(self, node):
            self._node = node

        def GetValue(self):
            return "20419253" if self._node else ""

    @staticmethod
    def IsAvailable(node):
        return True

    @staticmethod
    def IsReadable(node):
        return True


def test_list_devices_releases_camera_handles_before_release_instance(monkeypatch):
    FakeCam.live = 0

    def require():
        return FakePySpin

    monkeypatch.setattr(spinnaker, "_require_pyspin", require)
    monkeypatch.setattr(
        spinnaker,
        "_identity",
        lambda _pyspin, _cam: ("20419253", "BFS-U3-50S5C"),
    )
    devices = SpinnakerBackend().list_devices()
    assert devices[0].serial == "20419253"
    assert FakeCam.live == 0
    assert FakePySpin.System.instance.released is True
    assert FakePySpin.System.instance.cameras.cleared is True
