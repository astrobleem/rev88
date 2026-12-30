"""Build two demand-loaded Win16 art resources from the DOS byte tables.

This runs during an ordinary Open Watcom build, without rendering the art.
Only the named byte arrays and tachometer records move. The generated
struct members remain arrays, so the wheel decoder can keep using sizeof.
"""
from pathlib import Path
import re
import struct

PANEL = ("engine_panel", "instruments", "knob", "track", "points", "tips",
         "vehicle_panel", "clock_font", "gear_font", "rpm_font")
WHEEL = ("roller_bed", "roller_ribs", "tread_runs", "tread_frames",
         "rim_runs", "rim_frames")
ARRAY = re.compile(r"^static const unsigned char (?:(?:__far|FILM_BANK) )?"
                   r"(\w+)\[\] = \{\n([\d,\s]+)\};$", re.MULTILINE)


def pack(src, dest, name, names):
    tables = {}

    def take(match):
        key, data = match.groups()
        if key not in names:
            return match[0]
        if key in tables:
            raise ValueError(f"Duplicate table {key} in {src}")
        tables[key] = bytes(int(v) for v in data.strip().rstrip(",").split(","))
        return ""

    rest = ARRAY.sub(take, src.read_text("ascii"))
    if set(tables) != set(names):
        raise ValueError(f"Missing literal tables in {src}: {set(names) - tables.keys()}")
    data = b"".join(tables.values())
    # Only the tach uses the reversible redline patches. Move the packed
    # little-endian records as well so the two resources fit the same hole.
    if name == "panel":
        block = re.search(r"^static const struct [^\n]+ zones\[\] = \{\n"
                          r"((?:\{\d+,\d+,\d+\},\n)+)\};$", rest, re.MULTILINE)
        if not block or len(data) % 2:
            raise ValueError("Unexpected tachometer patch layout")
        rest = rest[:block.start()] + rest[block.end():]
        rows = block[1].splitlines()
        for row in rows:
            data += struct.pack("<HBB", *map(int, row.strip("{},").split(",")))
    if not 0 < len(data) < 65520:
        raise ValueError("Win16 resource must fit one segment")
    dest.joinpath(name + ".bin").write_bytes(data)
    with dest.joinpath(name + ".h").open("w", encoding="ascii") as f:
        f.write('#include "w16/art.h"\nstruct Art {\n')
        for key, block in tables.items():
            f.write(f"    unsigned char part_{key}[{len(block)}];\n")
        if name == "panel":
            f.write("    struct { unsigned short pos; unsigned char before, after; } "
                    f"part_zones[{len(rows)}];\n")
        f.write("};\n")
        f.write(f"typedef char CheckArt[sizeof(struct Art)=={len(data)} ? 1 : -1];\n")
        if name == "panel":
            f.write("#define zones (((const struct Art __far *)art_data)->part_zones)\n")
        for key in tables:
            f.write(f"#define {key} (((const struct Art __far *)art_data)->part_{key})\n")
        f.write(rest)
    return len(data)


def build(out):
    out.mkdir(parents=True, exist_ok=True)
    panel = pack(Path("build/dash.h"), out, "panel", PANEL)
    wheel = pack(Path("pipeart.h"), out, "wheel", WHEEL)
    # Avoid fragmenting conventional memory when W16 loads its native
    # file bank just after the panel. Either art bank must fit in the
    # exact space freed by its predecessor.
    size = max(panel, wheel)
    for name in ("panel.bin", "wheel.bin"):
        path = out / name
        path.write_bytes(path.read_bytes().ljust(size, b"\0"))
    out.joinpath("artsizes.h").write_text(f"#define ART_SIZE {size}U\n", "ascii")
    print(f"Win16 art resources: bench {panel}, wheel {wheel} bytes")


if __name__ == "__main__":
    build(Path("build/w16"))
