"""Camera feature nodes shared by the mock camera and the Spinnaker browser."""

from __future__ import annotations

from dataclasses import dataclass, field

# GenICam nodes that Blackfly S cameras refuse to change while acquiring.
LOCKED_WHILE_STREAMING = frozenset(
    {
        "PixelFormat",
        "Width",
        "Height",
        "OffsetX",
        "OffsetY",
        "BinningHorizontal",
        "BinningVertical",
        "DecimationHorizontal",
        "DecimationVertical",
        "ReverseX",
        "ReverseY",
        "AdcBitDepth",
        "TriggerMode",
        "TriggerSource",
        "TriggerSelector",
        "TriggerActivation",
        "TriggerOverlap",
        "AcquisitionMode",
    }
)

CURATED_GROUPS = (
    (
        "Acquisition & Timing",
        (
            "AcquisitionMode",
            "AcquisitionFrameRateEnable",
            "AcquisitionFrameRate",
            "AcquisitionResultingFrameRate",
            "ExposureAuto",
            "ExposureTime",
            "ExposureMode",
        ),
    ),
    (
        "Analog & Color",
        (
            "GainAuto",
            "Gain",
            "BlackLevel",
            "GammaEnable",
            "Gamma",
            "BalanceWhiteAuto",
            "BalanceRatioRed",
            "BalanceRatioBlue",
            "SaturationEnable",
            "Saturation",
        ),
    ),
    (
        "Image Format & ROI",
        (
            "PixelFormat",
            "Width",
            "Height",
            "OffsetX",
            "OffsetY",
            "BinningHorizontal",
            "BinningVertical",
            "DecimationHorizontal",
            "DecimationVertical",
            "ReverseX",
            "ReverseY",
            "AdcBitDepth",
        ),
    ),
    (
        "Trigger & Strobe / GPIO",
        (
            "TriggerSelector",
            "TriggerMode",
            "TriggerSource",
            "TriggerActivation",
            "TriggerOverlap",
            "TriggerDelay",
            "TriggerSoftware",
            "LineSelector",
            "LineMode",
            "LineInverter",
            "LineSource",
            "V3_3Enable",
        ),
    ),
    (
        "Device & User Sets",
        (
            "UserSetSelector",
            "UserSetLoad",
            "UserSetSave",
            "UserSetDefault",
            "DeviceTemperature",
            "DeviceModelName",
            "DeviceSerialNumber",
            "DeviceFirmwareVersion",
            "DeviceLinkSpeed",
        ),
    ),
)


@dataclass
class FeatureNode:
    name: str
    kind: str  # float, int, bool, enum, command, string, category
    value: object = None
    minimum: float | None = None
    maximum: float | None = None
    increment: float | None = None
    access: str = "RO"  # RO, RW, WO, NA
    description: str = ""
    unit: str = ""
    entries: tuple[str, ...] = ()
    category: str = ""
    children: list[str] = field(default_factory=list)

    @property
    def writable(self) -> bool:
        return self.access in ("RW", "WO") and self.kind != "category"
