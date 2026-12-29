"""The product's name for players and the start of its package names (tools/product.json)."""
import json
from pathlib import Path

_DATA = json.loads((Path(__file__).resolve().parents[1] / "product.json").read_text(encoding="utf-8"))
NAME = _DATA["name"]
PACKAGE = _DATA["package"]
REPOSITORY = _DATA["repository"]
DESKTOP = "".join(f"{key}={value}\n" for key, value in _DATA["desktop"].items())  # a menu entry's keys for openSU
