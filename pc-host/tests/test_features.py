"""Mock camera features, locked-node pause, and the GenICam walker."""

from scanner_pc.camera.genicam import read_nodes, write_node
from scanner_pc.camera.mock import MockCameraBackend


class FakeNode:
    def __init__(self, name, kind, value, access="RW", minimum=0, maximum=10):
        self._name = name
        self._kind = kind
        self._value = value
        self._access = access
        self._min = minimum
        self._max = maximum

    def GetName(self):
        return self._name

    def GetPrincipalInterfaceType(self):
        return self._kind

    def GetAccessMode(self):
        return self._access

    def GetDescription(self):
        return self._name + " node"

    def GetValue(self):
        return self._value

    def SetValue(self, value):
        self._value = value

    def GetMin(self):
        return self._min

    def GetMax(self):
        return self._max


class FakeMap:
    def __init__(self, nodes):
        self._nodes = {node.GetName(): node for node in nodes}

    def GetNode(self, name):
        return self._nodes.get(name)

    def GetNodes(self):
        return list(self._nodes.values())


def test_mock_features_cover_the_curated_groups_and_pause_for_pixel_format():
    cam = MockCameraBackend(width=64, height=48, pace_s=0)
    cam.connect()
    cam.start()
    names = {node.name for node in cam.list_features()}
    for required in (
        "ExposureTime",
        "Gain",
        "PixelFormat",
        "TriggerMode",
        "LineSelector",
        "UserSetLoad",
        "DeviceSerialNumber",
        "V3_3Enable",
    ):
        assert required in names
    assert cam.acquiring is True
    cam.set_feature("PixelFormat", "Mono8")
    assert cam.acquiring is True
    pixel = next(node for node in cam.list_features() if node.name == "PixelFormat")
    assert pixel.value == "Mono8"
    cam.set_feature("ExposureTime", 4000)
    assert cam.grab(10).exposure_us == 4000
    cam.execute_feature("UserSetLoad")


def test_genicam_walker_reads_and_writes_a_fake_map():
    exposure = FakeNode("ExposureTime", "float", 8000.0, minimum=100, maximum=50000)
    model = FakeNode("DeviceModelName", "string", "BFS-U3-50S5C", access="RO")
    nodemap = FakeMap([exposure, model])
    nodes = {node.name: node for node in read_nodes(nodemap)}
    assert nodes["ExposureTime"].value == 8000.0
    assert nodes["ExposureTime"].access == "RW"
    assert nodes["DeviceModelName"].access == "RO"
    write_node(nodemap, "ExposureTime", 2500)
    assert exposure.GetValue() == 2500.0
