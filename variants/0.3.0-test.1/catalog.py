"""Validate world points and compile them into the plugin. No JSON dependency in-game."""
import json
import math
from pathlib import Path
import re

root = Path(__file__).parent
data = json.loads((root / "src/catalog.json").read_text("utf-8"))
ids = set()

def coords(p):
    values = [p[k] for k in "xyz"]
    assert all(math.isfinite(v) and abs(v) < 20000 for v in values)
    return "{" + ", ".join(f"{v:.3f}f" for v in values) + "}"

lines = []
for group in ("homes", "hotels"):
    lines.append(f"inline constexpr Place {group}[] = {{")
    assert 1 <= len(data[group]) <= 32
    for row in data[group]:
        assert re.fullmatch(r"[a-z_0-9]{1,23}", row["id"]) and row["id"] not in ids
        ids.add(row["id"])
        price = row.get("price", 0)
        assert type(price) is int and 0 <= price < 1000000000
        if group == "homes":
            assert price and "kind" in row and "inside" in row
        labels = (row["id"], row["name"], row["area"], row.get("kind", "Hotel"))
        assert all(s.isprintable() and s.isascii() and 0 < len(s) < 32 for s in labels)
        values = [*map(json.dumps, labels), str(price), coords(row), coords(row.get("inside",row))]
        lines.append("    {" + ", ".join(values) + "},")
    lines.append("};")

(root/"build").mkdir(exist_ok=True)
(root/"build/catalog.inc").write_text("\n".join(lines)+"\n", "utf-8")
