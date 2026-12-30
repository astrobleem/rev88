"""Build REV/88 from a host with Open Watcom v2 configured for 16-bit DOS."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent
out = root / "build"
out.mkdir(exist_ok=True)
base = ["main", "motor", "timbre", "track", "fm", "blaster", "sb", "cards", "duo", "gus", "gusconf", "builds", "factory", "garage", "dyno", "speaker", "libtandy/src/lt_keys",
        "libtandy/adapters/lt_keys_dos", "libtandy/adapters/lt_tick_dos"]
tandy = ["tandy", "pipe", "synth", "libtandy/src/lt_chip", "libtandy/src/lt_gfx",
         "libtandy/adapters/lt_dos", "libtandy/adapters/lt_dos_app",
         "libtandy/adapters/lt_dos_app_dos"]

def build(name, files, options, common=base):
    args = ["wcl", "-q", "-bt=dos", "-0", "-ms", "-ecc", "-os", "-s",
            "-w4", "-wx", "-i=.", "-i=../libtandy/include", "-k4096",
            "-fe=" + name] + options + ["../" + f + ".c" for f in common + files]
    subprocess.run(args, cwd=out, check=True)
    print(name, (out / name).stat().st_size, "bytes", flush=True)

if __name__ == "__main__":
    subprocess.run([sys.executable, "tools/effects.py"], cwd=root, check=True)
    subprocess.run([sys.executable, "tools/gus.py"], cwd=root, check=True)
    build("REV88.EXE", ["setup", "choices", "cards", "gusconf", "blaster", "adapter"], [], common=[])
    build("REVPC.EXE", ["pc"], ["-dPC_ONLY"])
    subprocess.run([sys.executable, "tools/dash.py"], cwd=root, check=True)
    build("REV.EXE", tandy, [])
    build("REVGA.EXE", ["tandy", "pipe", "pcgfx", "adapter", "libtandy/src/lt_gfx",
          "libtandy/adapters/lt_dos", "libtandy/adapters/lt_dos_app_dos"],
          ["-dPC_ONLY", "-dPC_GRAPHICS"])
