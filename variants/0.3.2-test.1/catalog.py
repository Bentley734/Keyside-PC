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

# Lot outlines are keyed by deed ID. Reject missing, crossed or misplaced
# polygons before they can confer rights at the wrong address.
lots = json.loads((root/"src/lots.json").read_text("utf-8"))
assert set(lots) == {p["id"] for p in data["homes"]}
lines = []
for home in data["homes"]:
    low, high, corners = lots[home["id"]]
    assert len(corners)==4 and 0 < high-low <= 20
    def side(a,b,p):
        return (b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0])
    direction = side(*corners[:3])
    for i,a in enumerate(corners):
        b = corners[(i+1)%4]
        assert 0 < math.dist(a,b) < 150
        assert side(a,b,corners[(i+2)%4])*direction > 0
        for p in (home,home["inside"]):
            assert low <= p["z"] <= high
            assert side(a,b,(p["x"],p["y"]))*direction >= 0, home["id"]
    points = ", ".join("{%.3ff,%.3ff}"%(x,y) for x,y in corners)
    lines.append("    {%.3ff,%.3ff,{%s}},"% (low, high, points))
(root/"build/lots.inc").write_text("\n".join(lines)+"\n", "utf-8")

doors = json.loads((root/"src/doors.json").read_text("utf-8"))
assert set(doors)==set(lots)
seen=set()
lines=[]
for index, home in enumerate(data["homes"]):
    points = doors[home["id"]]
    assert points
    for key,*location in points:
        assert re.fullmatch(r"[0-9a-f]{16}", key) and int(key,16) and key not in seen
        seen.add(key)
        assert len(location) in (0,3)
        if location:
            assert math.dist(location,[home["inside"][a] for a in "xyz"]) < 140
            where=coords(dict(zip("xyz",location)))
        else:
            where="{}"
        lines.append("    {%d,0x%sULL,%s,%s}," % (index,key,where,"true" if location else "false"))
(root/"build/doors.inc").write_text("\n".join(lines)+"\n", "utf-8")
