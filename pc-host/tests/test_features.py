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


class BareNode:
    """Base INode shape from real PySpin: integer ids, no GetValue until cast."""

    def __init__(self, name, interface, access=4):
        self._name = name
        self._interface = interface
        self._access = access

    def GetName(self):
        return self._name

    def GetPrincipalInterfaceType(self):
        return self._interface

    def GetAccessMode(self):
        return self._access

    def GetDescription(self):
        return self._name


class TypedFloat(BareNode):
    def __init__(self, bare):
        super().__init__(bare.GetName(), 5, bare.GetAccessMode())
        self._value = 8000.0

    def GetValue(self):
        return self._value

    def SetValue(self, value):
        self._value = value

    def GetMin(self):
        return 100.0

    def GetMax(self):
        return 50000.0


class BareEntry:
    def __init__(self, symbolic, value):
        self._symbolic = symbolic
        self._value = value

    def GetAccessMode(self):
        return 4


class TypedEntry(BareEntry):
    def GetSymbolic(self):
        return self._symbolic

    def GetValue(self):
        return self._value


class TypedEnum(BareNode):
    def __init__(self, bare):
        super().__init__(bare.GetName(), 9, bare.GetAccessMode())
        self._entries = [BareEntry("Off", 0), BareEntry("On", 1)]
        self._current = self._entries[0]

    def GetEntries(self):
        return list(self._entries)

    def GetCurrentEntry(self):
        return self._current

    def GetEntryByName(self, name):
        for entry in self._entries:
            if entry._symbolic == name:
                return entry
        return None

    def SetIntValue(self, value):
        for entry in self._entries:
            if entry._value == value:
                self._current = entry


def test_real_pyspin_integer_ids_and_uncast_nodes(monkeypatch):
    """PySpin 4.4 returns int interface ids and INode objects with no GetValue."""
    import scanner_pc.camera.genicam as genicam

    exposure = BareNode("ExposureTime", 5, 4)
    trigger = BareNode("TriggerMode", 9, 4)
    typed = {}

    def cast_float(node):
        typed["float"] = TypedFloat(node)
        return typed["float"]

    def cast_enum(node):
        typed["enum"] = TypedEnum(node)
        return typed["enum"]

    monkeypatch.setattr(genicam, "_CASTERS", {"float": cast_float, "enum": cast_enum})
    monkeypatch.setattr(genicam, "_ENTRY_CASTER", lambda entry: TypedEntry(entry._symbolic, entry._value))

    nodes = {node.name: node for node in read_nodes(FakeMap([exposure, trigger]))}
    assert nodes["ExposureTime"].kind == "float"
    assert nodes["ExposureTime"].access == "RW"
    assert nodes["ExposureTime"].value == 8000.0
    assert nodes["TriggerMode"].kind == "enum"
    assert nodes["TriggerMode"].entries == ("Off", "On")
    assert nodes["TriggerMode"].value == "Off"

    write_node(FakeMap([exposure]), "ExposureTime", 2500)
    assert typed["float"].GetValue() == 2500.0
    write_node(FakeMap([trigger]), "TriggerMode", "On")
    assert typed["enum"]._current._symbolic == "On"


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
