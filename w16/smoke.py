#!/usr/bin/env python3
"""Exercise the Win16 EXE in a disposable ELKS guest. Requires Python 3.9+,
QEMU (qemu-system-i386 with a PC BIOS) and mtools. Use a stock ELKS 0.9.2
hd32-fat.img (no MBR, root login with no password) and W16 v0.1.3 W16.TAR.

    export ELKS_IMAGE=/path/to/hd32-fat.img W16_BUNDLE=/path/to/W16.TAR
    python3 w16/smoke.py build/w16/REVW16.EXE build/test-vga
    MODE=EGA python3 w16/smoke.py build/w16/REVW16.EXE build/test-ega t f :1 @pull e

Use a new output directory for each test. MODE may be VGA, EGA or CGA.
The temporary copy enables the stock XMS options and disables the mouse.
Set W16_PROBE to a test DLL built from tests/w16probe.c to log frames.
After the two paths, give QEMU keys (e.g. f4 4 t f), holds (w:900 in ms),
waits (:1.5 in seconds) or extra PPM captures (@name). Do not send quit.
The script logs in, opens the app, sends your keys, presses Alt+F4 and
checks W16's return report. Inspect the captures to verify the controls.
"""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile
import time


def install(exe, work):
    disk = work / "guest.img"
    shutil.copyfile(os.environ["ELKS_IMAGE"], disk)
    copy = ["mcopy", "-i", str(disk), "-o"]
    opts = subprocess.check_output(["mtype", "-i", disk, "::/bootopts"])
    opts = opts.replace(b"#xms=on", b"xms=on").replace(b"#xmsbuf=0", b"xmsbuf=64")
    opts = opts.replace(b"#MOUSE_PORT=/dev/ttyS1", b"MOUSE_PORT=none")
    (work / "bootopts").write_bytes(opts)
    subprocess.run([*copy, work / "bootopts", "::/bootopts"], check=True)
    subprocess.run([*copy, exe, "::/root/revw16.exe"], check=True)
    if os.getenv("W16_PROBE"):
        subprocess.run([*copy, os.environ["W16_PROBE"], "::/root/w16sfx.dll"], check=True)
    with tarfile.open(os.environ["W16_BUNDLE"]) as bundle:
        for filename in ("bin/w16", "lib/w16/w16", "lib/w16/w16run",
                         "lib/w16/nano-x", "lib/w16/nx-vga"):
            member = bundle.getmember(filename)
            if not member.isfile():
                raise ValueError("Expected regular file " + filename)
            dest = work / filename
            dest.parent.mkdir(parents=True, exist_ok=True)
            with bundle.extractfile(member) as src, dest.open("wb") as dst:
                shutil.copyfileobj(src, dst)
    subprocess.run([*copy, work / "bin/w16", "::/bin/"], check=True)
    subprocess.run([*copy, "-s", work / "lib/w16", "::/lib/"], check=True)
    return disk


def exercise(vm, mode, steps):
    def send(command):
        vm.stdin.write(command + "\n")
        vm.stdin.flush()

    def key(name, ms=75):
        send(f"sendkey {name} {ms}")
        time.sleep(ms / 1000 + 0.06)

    def line(text):
        names = {"-": "minus", " ": "spc", ".": "dot", "=": "equal", "_": "shift-minus",
                 ">": "shift-dot", "\n": "ret"}
        for c in text + "\n":
            key("shift-" + c.lower() if c.isupper() else names.get(c, c), 20)

    time.sleep(3)
    line("root")
    time.sleep(0.5)
    line("export MODE=" + mode)
    options = "-L w16sfx.dll " if os.getenv("W16_PROBE") else ""
    line("w16 " + options + "revw16.exe 2>run.log")
    time.sleep(3)
    for token in ["@start", *steps, ":0.35", "@end", "alt-f4", ":1"]:
        if re.fullmatch(r"@[A-Za-z0-9_-]+", token):
            send("screendump ../" + token[1:] + ".ppm")
            time.sleep(0.15)
        elif token.startswith(":"):
            time.sleep(float(token[1:]))
        elif re.fullmatch(r"[a-z0-9_-]+(:[0-9]+)?", token):
            name, _, duration = token.partition(":")
            key(name, int(duration or 75))
        else:
            raise ValueError("Invalid test step " + token)
    key("ctrl-u")  # Discard pending keystrokes if the guest app returned early.
    line("sync")
    time.sleep(1)
    send("screendump ../exit.ppm")
    time.sleep(0.2)
    send("quit")
    vm.wait(timeout=10)
    if vm.returncode:
        raise RuntimeError("QEMU failed")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("exe", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("steps", nargs="*")
    args = parser.parse_args()
    mode = os.environ.get("MODE", "VGA")
    if mode not in ("VGA", "EGA", "CGA"):
        parser.error("Use MODE=VGA, EGA or CGA")
    if not os.getenv("ELKS_IMAGE") or not os.getenv("W16_BUNDLE"):
        parser.error("Set ELKS_IMAGE and W16_BUNDLE (see --help)")
    args.output.mkdir(parents=True)
    with tempfile.TemporaryDirectory(dir=args.output) as tmp:
        disk = install(args.exe.resolve(), Path(tmp))
        cmd = ["qemu-system-i386", "-cpu", "486", "-m", "4", "-vga", "std",
               "-display", "none", "-monitor", "stdio", "-net", "none",
               "-serial", "file:../serial.log", "-parallel", "none",
               "-drive", "file=guest.img,format=raw,if=ide,index=0"]
        with subprocess.Popen(cmd, cwd=tmp, stdin=subprocess.PIPE,
                              stdout=subprocess.DEVNULL, text=True) as vm:
            try:
                exercise(vm, mode, args.steps)
            finally:
                if vm.poll() is None:
                    vm.kill()
        try:
            log = subprocess.check_output(["mtype", "-i", disk, "::/root/run.log"])
        except subprocess.CalledProcessError:
            raise SystemExit("No W16 log. Inspect exit.ppm and serial.log.") from None
        (args.output / "run.log").write_bytes(log)
        print(log.decode("ascii", errors="replace"))
        if b"program exited with code 0;" not in log:
            raise SystemExit("No clean W16 exit. Inspect the output directory.")
        if os.getenv("W16_PROBE"):
            report = subprocess.check_output(["mtype", "-i", disk, "::/root/sfxtest.txt"])
            (args.output / "sfxtest.txt").write_bytes(report)
            print(report.decode("ascii"))
            stats = dict(re.findall(rb"(\w+)=(\d+)", report))
            if (stats[b"invalid"] != b"0" or stats[b"released"] != b"1"
                    or stats[b"last"] != b"0" or int(stats[b"changed"]) == 0):
                raise SystemExit("Bad frame or incomplete release")
        for name in ("start", "end", "exit"):
            frame = (args.output / (name + ".ppm")).read_bytes()
            if not frame.startswith(b"P6") or len(set(frame.split(b"\n", 3)[-1])) < 2:
                raise SystemExit("Blank or invalid screen dump " + name)


if __name__ == "__main__":
    main()
