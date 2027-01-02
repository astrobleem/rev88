"""Build two demand-loaded Win16 art resources from the DOS byte tables.

This runs during an ordinary Open Watcom build, without rendering the art.
Only the named byte arrays and tachometer records move. The generated
struct members remain arrays, so the wheel decoder can keep using sizeof.
"""
from pathlib import Path
import re
import struct

PANEL = ("engine_panel", "instruments", "knob", "track", "points", "tips",
         "vehicle_panel", "gear_font", "rpm_font")
WHEEL = ("pipe_top", "pipe_bottom", "pipe_bar", "body_left", "body_right",
         "mark_arc", "vapor_bg", "vapor_levels", "smoke_tiles", "smoke_movie",
         "roller_bed", "roller_ribs", "tread_runs", "tread_frames", "lip_top", "lip_tread",
         "rim_runs", "rim_frames", "flare_runs", "flare_frames")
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

    text = src.read_text("ascii")
    # The two longer DOS-only animation sequences are not part of Win16.
    text = re.sub(r"^#ifndef REV_W16\n.*?^#endif\n", "", text, flags=re.M | re.S)
    rest = ARRAY.sub(take, text)
    if set(tables) != set(names):
        raise ValueError(f"Missing literal tables in {src}: {set(names) - tables.keys()}")
    if name == "wheel":
        assets=[]
        for idx,key in enumerate(("pipe_top","pipe_bottom","pipe_bar","roller_bed","flare_frames"),3):
            assets.append((idx,key,tables.pop(key)))
        for key,base in (("tread_frames",20),("rim_frames",30)):
            size = key.replace("_frames", "_bytes")
            count = int(re.search(rf"^#define {size} (\d+)$", rest, re.M)[1])
            data = tables.pop(key)
            if not count or len(data)%count:
                raise ValueError(f"Invalid {size} for {key}")
            n=len(data)//count
            rest=rest.replace(f"#define {key.split('_')[0]}_count (sizeof({key})/{key.split('_')[0]}_bytes)",f"#define {key.split('_')[0]}_count {n}")
            for i in range(n):assets.append((base+i,key+str(i),data[i*count:(i+1)*count]))
        with dest.joinpath("stream.rc").open("w",encoding="ascii") as rc, dest.joinpath("streamids.h").open("w",encoding="ascii") as ids:
            for i,k,data in assets:
                filename=f"ART{i}.BIN";dest.joinpath(filename).write_bytes(data)
                rc.write(f'{i} RCDATA MOVEABLE DISCARDABLE "{filename}"\n')
                ids.write(f'#define A_{k.upper()} {i}\n#define N_{k.upper()} {len(data)}U\n')
        rest='#include "streamids.h"\n'+rest
    # Keep the word-sized tach patches aligned after the compressed art.
    if name == "panel" and sum(map(len, tables.values())) % 2:
        tables["art_pad"] = bytes(1)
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
    # Do not pad the bench bank to the much larger wheel-only bank.
    # Store each exact size; reserve only the active view's art.
    size = max(panel, wheel)
    out.joinpath("artsizes.h").write_text(
        f"#define ART_SIZE {size}U\n#define ART_BENCH_SIZE {panel}U\n#define ART_WHEEL_SIZE {wheel}U\n", "ascii")
    print(f"Win16 art resources: bench {panel}, wheel {wheel} bytes")


if __name__ == "__main__":
    build(Path("build/w16"))
