"""A Blackfly-shaped feature set for the mock camera.

The names match the Spinnaker / GenICam nodes the curated panel looks up.
Values the mock image actually uses (ExposureTime, Gain, TriggerMode) stay
in step with the backend.
"""

from __future__ import annotations

from scanner_pc.camera.features import FeatureNode
from scanner_pc.hardware import BLACKFLY_HEIGHT, BLACKFLY_MODEL, BLACKFLY_SERIAL, BLACKFLY_WIDTH


def _n(name, kind, value, **kwargs) -> FeatureNode:
    return FeatureNode(name=name, kind=kind, value=value, **kwargs)


def mock_feature_nodes(
    *,
    exposure_us: float,
    gain_db: float,
    trigger_mode: str,
    acquiring: bool,
) -> list[FeatureNode]:
    trigger = "On" if trigger_mode == "hardware_line0" else "Off"
    nodes = [
        _n("AcquisitionMode", "enum", "Continuous", access="RW", entries=("Continuous", "SingleFrame"),
           description="Continuous free-run, or one frame."),
        _n("AcquisitionFrameRateEnable", "bool", True, access="RW", description="Limit the free-run rate."),
        _n("AcquisitionFrameRate", "float", 12.0, minimum=1.0, maximum=24.0, increment=0.1, access="RW", unit="Hz"),
        _n("AcquisitionResultingFrameRate", "float", 12.0 if acquiring else 0.0, access="RO", unit="Hz",
           description="Measured frame rate."),
        _n("ExposureAuto", "enum", "Off", access="RW", entries=("Off", "Once", "Continuous")),
        _n("ExposureTime", "float", float(exposure_us), minimum=100.0, maximum=50000.0, increment=1.0,
           access="RW", unit="us", description="Exposure time."),
        _n("ExposureMode", "enum", "Timed", access="RW", entries=("Timed", "TriggerWidth")),
        _n("GainAuto", "enum", "Off", access="RW", entries=("Off", "Once", "Continuous")),
        _n("Gain", "float", float(gain_db), minimum=0.0, maximum=24.0, increment=0.1, access="RW", unit="dB"),
        _n("BlackLevel", "float", 0.0, minimum=0.0, maximum=25.0, increment=0.1, access="RW", unit="%"),
        _n("GammaEnable", "bool", False, access="RW"),
        _n("Gamma", "float", 1.0, minimum=0.5, maximum=4.0, increment=0.01, access="RW"),
        _n("BalanceWhiteAuto", "enum", "Off", access="RW", entries=("Off", "Once", "Continuous")),
        _n("BalanceRatioRed", "float", 1.5, minimum=0.5, maximum=4.0, increment=0.01, access="RW"),
        _n("BalanceRatioBlue", "float", 2.0, minimum=0.5, maximum=4.0, increment=0.01, access="RW"),
        _n("SaturationEnable", "bool", True, access="RW"),
        _n("Saturation", "float", 1.0, minimum=0.0, maximum=2.0, increment=0.01, access="RW"),
        _n("PixelFormat", "enum", "RGB8", access="RW",
           entries=("RGB8", "BGR8", "BayerRG8", "Mono8"), description="Locked while streaming."),
        _n("Width", "int", BLACKFLY_WIDTH, minimum=16, maximum=BLACKFLY_WIDTH, increment=8, access="RW"),
        _n("Height", "int", BLACKFLY_HEIGHT, minimum=16, maximum=BLACKFLY_HEIGHT, increment=2, access="RW"),
        _n("OffsetX", "int", 0, minimum=0, maximum=BLACKFLY_WIDTH - 16, increment=8, access="RW"),
        _n("OffsetY", "int", 0, minimum=0, maximum=BLACKFLY_HEIGHT - 16, increment=2, access="RW"),
        _n("BinningHorizontal", "int", 1, minimum=1, maximum=4, increment=1, access="RW"),
        _n("BinningVertical", "int", 1, minimum=1, maximum=4, increment=1, access="RW"),
        _n("DecimationHorizontal", "int", 1, minimum=1, maximum=4, increment=1, access="RW"),
        _n("DecimationVertical", "int", 1, minimum=1, maximum=4, increment=1, access="RW"),
        _n("ReverseX", "bool", False, access="RW"),
        _n("ReverseY", "bool", False, access="RW"),
        _n("AdcBitDepth", "enum", "Bit12", access="RW", entries=("Bit10", "Bit12")),
        _n("TriggerSelector", "enum", "FrameStart", access="RW", entries=("FrameStart", "AcquisitionStart")),
        _n("TriggerMode", "enum", trigger, access="RW", entries=("Off", "On")),
        _n("TriggerSource", "enum", "Line0", access="RW", entries=("Line0", "Line2", "Line3", "Software")),
        _n("TriggerActivation", "enum", "RisingEdge", access="RW", entries=("RisingEdge", "FallingEdge")),
        _n("TriggerOverlap", "enum", "Off", access="RW", entries=("Off", "ReadOut")),
        _n("TriggerDelay", "float", 0.0, minimum=0.0, maximum=10000.0, increment=1.0, access="RW", unit="us"),
        _n("TriggerSoftware", "command", None, access="WO", description="Fire one software trigger."),
        _n("LineSelector", "enum", "Line0", access="RW", entries=("Line0", "Line1", "Line2", "Line3")),
        _n("LineMode", "enum", "Input", access="RW", entries=("Input", "Output")),
        _n("LineInverter", "bool", False, access="RW"),
        _n("LineSource", "enum", "Off", access="RW", entries=("Off", "ExposureActive", "FrameTriggerWait")),
        _n("V3_3Enable", "bool", False, access="RW", description="3.3 V output enable."),
        _n("UserSetSelector", "enum", "Default", access="RW", entries=("Default", "UserSet0", "UserSet1")),
        _n("UserSetLoad", "command", None, access="WO"),
        _n("UserSetSave", "command", None, access="WO"),
        _n("UserSetDefault", "enum", "Default", access="RW", entries=("Default", "UserSet0", "UserSet1")),
        _n("DeviceTemperature", "float", 41.5, access="RO", unit="C"),
        _n("DeviceModelName", "string", BLACKFLY_MODEL, access="RO"),
        _n("DeviceSerialNumber", "string", BLACKFLY_SERIAL, access="RO"),
        _n("DeviceFirmwareVersion", "string", "mock-0.1", access="RO"),
        _n("DeviceLinkSpeed", "int", 400, access="RO", unit="MB/s"),
    ]
    return nodes


class MockFeatureStore:
    def __init__(self) -> None:
        self._values: dict[str, object] = {}

    def nodes(self, *, exposure_us: float, gain_db: float, trigger_mode: str, acquiring: bool) -> list[FeatureNode]:
        built = mock_feature_nodes(
            exposure_us=exposure_us,
            gain_db=gain_db,
            trigger_mode=trigger_mode,
            acquiring=acquiring,
        )
        for node in built:
            if node.name in self._values and node.kind != "command":
                node.value = self._values[node.name]
        # Live values the backend owns win over a stale store entry.
        for node in built:
            if node.name == "ExposureTime":
                node.value = float(exposure_us)
            elif node.name == "Gain":
                node.value = float(gain_db)
            elif node.name == "TriggerMode":
                node.value = "On" if trigger_mode == "hardware_line0" else "Off"
            elif node.name == "AcquisitionResultingFrameRate":
                node.value = 12.0 if acquiring else 0.0
        return built

    def remember(self, name: str, value: object) -> None:
        self._values[name] = value
