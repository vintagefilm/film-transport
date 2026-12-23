"""Read and write GenICam nodes without assuming every node exists.

The walker is duck-typed so a test can pass a fake node map. The Spinnaker
backend passes the camera's real ``NodeMap``.
"""

from __future__ import annotations

from scanner_pc.camera.backend import CameraError
from scanner_pc.camera.features import LOCKED_WHILE_STREAMING, FeatureNode

_KINDS = {
    "float": "float",
    "integer": "int",
    "boolean": "bool",
    "enumeration": "enum",
    "command": "command",
    "string": "string",
    "category": "category",
}


def read_nodes(nodemap, names: list[str] | None = None) -> list[FeatureNode]:
    """Return readable nodes. ``names`` limits the walk; otherwise every node."""
    found: list[FeatureNode] = []
    for node in _iter_nodes(nodemap, names):
        parsed = _read_one(node)
        if parsed is not None:
            found.append(parsed)
    return found


def write_node(nodemap, name: str, value) -> None:
    node = _node(nodemap, name)
    if node is None:
        raise CameraError(f"{name} is not on this camera.")
    kind = _kind(node)
    access = _access(node)
    if access not in ("RW", "WO"):
        raise CameraError(f"{name} is {access}, not writable.")
    try:
        if kind == "float":
            node.SetValue(float(value))
        elif kind == "int":
            node.SetValue(int(value))
        elif kind == "bool":
            node.SetValue(bool(value))
        elif kind == "enum":
            entry = node.GetEntryByName(str(value))
            if entry is None:
                raise CameraError(f"{name} has no entry {value!r}.")
            node.SetIntValue(int(entry.GetValue()))
        elif kind == "string":
            node.SetValue(str(value))
        else:
            raise CameraError(f"{name} is a {kind} node and cannot take a value.")
    except CameraError:
        raise
    except Exception as exc:
        raise CameraError(f"Could not set {name}: {exc}") from exc


def execute_node(nodemap, name: str) -> None:
    node = _node(nodemap, name)
    if node is None:
        raise CameraError(f"{name} is not on this camera.")
    if _kind(node) != "command":
        raise CameraError(f"{name} is not a command.")
    try:
        node.Execute()
    except Exception as exc:
        raise CameraError(f"Could not execute {name}: {exc}") from exc


def needs_pause(name: str) -> bool:
    return name in LOCKED_WHILE_STREAMING


def _iter_nodes(nodemap, names: list[str] | None):
    if names is not None:
        for name in names:
            node = _node(nodemap, name)
            if node is not None:
                yield node
        return
    getter = getattr(nodemap, "GetNodes", None)
    if getter is None:
        return
    try:
        nodes = getter()
    except Exception:
        return
    for node in nodes:
        yield node


def _node(nodemap, name: str):
    try:
        node = nodemap.GetNode(name)
    except Exception:
        return None
    if node is None:
        return None
    available = getattr(node, "IsAvailable", None)
    # Real PySpin uses module-level IsAvailable. A fake node can expose it.
    if callable(available):
        try:
            if not available():
                return None
        except Exception:
            return None
    return node


def _read_one(node) -> FeatureNode | None:
    try:
        name = str(node.GetName())
    except Exception:
        return None
    kind = _kind(node)
    if kind is None:
        return None
    access = _access(node)
    if access == "NA":
        return None
    description = ""
    try:
        description = str(node.GetDescription() or "")
    except Exception:
        description = ""
    feature = FeatureNode(name=name, kind=kind, access=access, description=description)
    try:
        if kind == "float":
            feature.value = float(node.GetValue())
            feature.minimum = float(node.GetMin())
            feature.maximum = float(node.GetMax())
        elif kind == "int":
            feature.value = int(node.GetValue())
            feature.minimum = float(node.GetMin())
            feature.maximum = float(node.GetMax())
            inc = getattr(node, "GetInc", None)
            if callable(inc):
                feature.increment = float(inc())
        elif kind == "bool":
            feature.value = bool(node.GetValue())
        elif kind == "enum":
            current = node.GetCurrentEntry()
            feature.value = str(current.GetSymbolic())
            feature.entries = tuple(_enum_entries(node))
        elif kind == "string":
            feature.value = str(node.GetValue())
        elif kind == "category":
            feature.children = _category_children(node)
    except Exception:
        # A node that cannot be read still belongs in the tree, marked RO.
        feature.access = "RO"
    return feature


def _kind(node) -> str | None:
    try:
        raw = node.GetPrincipalInterfaceType()
    except Exception:
        return None
    if isinstance(raw, str):
        return _KINDS.get(raw.lower())
    # PySpin uses integer interface ids. Map the common ones by name if present.
    for attr, kind in (
        ("intfIFloat", "float"),
        ("intfIInteger", "int"),
        ("intfIBoolean", "bool"),
        ("intfIEnumeration", "enum"),
        ("intfICommand", "command"),
        ("intfIString", "string"),
        ("intfICategory", "category"),
    ):
        if raw == attr:
            return kind
    text = str(raw).lower()
    for key, kind in _KINDS.items():
        if key in text:
            return kind
    return None


def _access(node) -> str:
    try:
        mode = node.GetAccessMode()
    except Exception:
        return "RO"
    text = str(mode).upper()
    for token in ("RW", "RO", "WO", "NA"):
        if token == text or text.endswith(token):
            return token
    if mode in (4, "RW"):
        return "RW"
    return "RO"


def _enum_entries(node) -> list[str]:
    names: list[str] = []
    try:
        entries = node.GetEntries()
    except Exception:
        return names
    for entry in entries:
        try:
            if hasattr(entry, "GetAccessMode") and _access(entry) == "NA":
                continue
            names.append(str(entry.GetSymbolic()))
        except Exception:
            continue
    return names


def _category_children(node) -> list[str]:
    names: list[str] = []
    try:
        children = node.GetFeatures()
    except Exception:
        return names
    for child in children:
        try:
            names.append(str(child.GetName()))
        except Exception:
            continue
    return names
