#!/usr/bin/env python3
"""Exercise the Win16 EXE in a disposable ELKS guest. Requires Python 3.9+,
QEMU (qemu-system-i386 with a PC BIOS) and mtools. Use a stock ELKS 0.9.2
hd32-fat.img (no MBR, root login with no password) and either stock W16.TAR or the optional W16P4.TAR.

    export ELKS_IMAGE=/path/to/hd32-fat.img W16_BUNDLE=/path/to/W16.TAR
    python3 w16/smoke.py build/w16/REVW16.EXE build/test-vga
    MODE=EGA python3 w16/smoke.py build/w16/REVW16.EXE build/test-ega t f :1 @pull e

Use a new output directory for each test. MODE may be VGA, EGA or stock CGA.
Set W16_WAIT to the seconds to allow for boot, first paint and shutdown.
Set W16_SAVE=1 to require a slot 1 save and changed preferences on exit.
Set W16_SAVE=6 to require a 53-byte bore/stroke or quarter-mile record instead.
Set W16_EXEC=1 to release the shell for the duration of a low-memory test.
The temporary copy disables the mouse and enables the stock XMS options.
W16_RAM_KB=608 uses a read-only test floppy, XMS off and the disk's
minimal kernel settings. 600 is also accepted for an 8 KiB margin.
These two tests need GNU as and ld with i386 support. Use W16_EXEC=1.
This checks the memory budget on a PC. It cannot emulate Tandy graphics.
Set W16_PROBE to a test DLL built from tests/w16probe.c to log frames.
After the two paths, give QEMU keys (e.g. f4 4 t f), holds (w:900 or s-w:3000 in ms),
waits (:1.5 in seconds) or extra PPM captures (@name). Do not send quit.
The script logs in, opens the app, sends your keys, presses Alt+F4 and
checks W16's return report. Inspect the captures to verify the controls.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile
import time


def memory_cap(work, limit):
    """Report the requested base RAM to ELKS even on a stock PC BIOS."""
    obj, disk = work / "memtest.o", work / "memtest.img"
    subprocess.run(["as", "--32", "--defsym", "limit=" + limit, "-o", obj,
                    Path(__file__).with_name("memtest.s")], check=True)
    subprocess.run(["ld", "-melf_i386", "-Ttext", "0x600", "--oformat", "binary",
                    "-o", disk, obj], check=True)
    return ["-boot", "a", "-drive", "file=memtest.img,format=raw,if=floppy,readonly=on"]


def check_memory(disk, output, limit):
    memory = subprocess.check_output(["mtype", "-i", disk, "::/root/m.log"])
    (output / "memory.log").write_bytes(memory)
    entries = re.findall(rb"^\s*([0-9a-fA-F]{6,8})\s+\w+\s+\w+\s+(\d+)\s+", memory, re.M)
    top = max((int(addr, 16) + int(size) for addr, size in entries), default=0)
    if top != int(limit) * 1024:
        raise SystemExit(f"Unexpected ELKS memory limit {top:#x}. Inspect memory.log.")
    print("ELKS conventional RAM verified at", limit, "KiB")


def install(exe, work):
    disk = work / "guest.img"
    shutil.copyfile(os.environ["ELKS_IMAGE"], disk)
    copy = ["mcopy", "-i", str(disk), "-o"]
    opts = subprocess.check_output(["mtype", "-i", disk, "::/bootopts"])
    if os.getenv("W16_RAM_KB"):
        opts = opts.replace(b"dmesg=1", b"dmesg=0")
        minimal = b"task=6 buf=8 cache=4 file=20 inode=24 heap=15000"
        opts = opts.replace(b"hma=kernel", minimal).replace(b"#xms=off", b"xms=off")
    else:
        opts = opts.replace(b"#xms=on", b"xms=on").replace(b"#xmsbuf=0", b"xmsbuf=64")
    # Only hda is attached. Avoid probing absent XT-IDE / CF devices.
    opts = opts.replace(b"#disable=cfa", b"disable=cfa,cfb,hdb")
    opts = opts.replace(b"#MOUSE_PORT=/dev/ttyS1", b"MOUSE_PORT=none")
    (work / "bootopts").write_bytes(opts)
    subprocess.run([*copy, work / "bootopts", "::/bootopts"], check=True)
    subprocess.run([*copy, exe, "::/root/revw16.exe"], check=True)
    if os.getenv("W16_PROBE"):
        subprocess.run([*copy, os.environ["W16_PROBE"], "::/root/w16sfx.dll"], check=True)
    with tarfile.open(os.environ["W16_BUNDLE"]) as bundle:
        if "bin/w16p4" in bundle.getnames():
            launcher = "w16p4"
            runtime = ("w16", "nx-vga")
        else:
            launcher = "w16"
            runtime = ("w16", "w16run", "nano-x", "nx-vga")
        files = [f"bin/{launcher}"] + [f"lib/{launcher}/{f}" for f in runtime]
        for filename in files:
            member = bundle.getmember(filename)
            if not member.isfile():
                raise ValueError("Expected regular file " + filename)
            dest = work / filename
            dest.parent.mkdir(parents=True, exist_ok=True)
            with bundle.extractfile(member) as src, dest.open("wb") as dst:
                shutil.copyfileobj(src, dst)
    subprocess.run([*copy, work / "bin" / launcher, "::/bin/"], check=True)
    subprocess.run([*copy, "-s", work / "lib" / launcher, "::/lib/"], check=True)
    return disk, launcher


def exercise(vm, launcher, mode, steps):
    wait = float(os.environ.get("W16_WAIT", "6"))

    def command(name, **params):
        request = {"execute": name, "arguments": params}
        vm.stdin.write(json.dumps(request) + "\n")
        vm.stdin.flush()
        for line in vm.stdout:
            message = json.loads(line)
            if "error" in message:
                raise RuntimeError(str(message["error"]))
            if "return" in message:
                return message["return"]
        raise RuntimeError("QEMU closed its monitor")

    if "QMP" not in json.loads(vm.stdout.readline()):
        raise RuntimeError("QEMU did not start its monitor")
    command("qmp_capabilities")

    def capture(name):
        command("screendump", filename="../" + name + ".ppm")

    def key(name, ms=75):
        # One event batch per edge. HMP sendkey can insert the entire
        # requested hold duration between keys of a two-pedal chord.
        keys = name.split("-")
        for down in (True, False):
            events = [{"type": "key", "data": {
                "down": down, "key": {"type": "qcode", "data": k}}}
                for k in keys]
            command("input-send-event", events=events)
            time.sleep(ms / 1000 if down else 0.06)
            keys.reverse()

    def line(text):
        names = {"-": "minus", " ": "spc", ".": "dot", "=": "equal", "_": "shift-minus",
                 ">": "shift-dot", "\n": "ret"}
        for c in text + "\n":
            key("shift-" + c.lower() if c.isupper() else names.get(c, c), 20)

    time.sleep(wait)
    line("root")
    time.sleep(1)
    if os.getenv("W16_RAM_KB"):
        capture("boot")
        line("meminfo -mf >m.log")
        time.sleep(1)
    line("export MODE=" + mode)
    options = "-L w16sfx.dll " if os.getenv("W16_PROBE") else ""
    replace = os.getenv("W16_EXEC") == "1"
    line(("exec " if replace else "") + launcher + " -v -m " + options + "revw16.exe 2>run.log")
    time.sleep(wait)
    for token in ["@start", *steps, ":0.35", "@end", "alt-f4", f":{wait}"]:
        if re.fullmatch(r"@[A-Za-z0-9_-]+", token):
            capture(token[1:])
            time.sleep(0.15)
        elif token.startswith(":"):
            time.sleep(float(token[1:]))
        elif re.fullmatch(r"[a-z0-9_-]+(:[0-9]+)?", token):
            name, _, duration = token.partition(":")
            key(name, int(duration or 75))
        else:
            raise ValueError("Invalid test step " + token)
    key("ctrl-u")  # Discard pending keystrokes if the guest app returned early.
    if replace:
        capture("login")
        line("root")
        time.sleep(1)
    line("sync")
    time.sleep(1)
    capture("exit")
    time.sleep(0.2)
    command("quit")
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
    limit = os.getenv("W16_RAM_KB")
    if limit and limit not in ("608", "600"):
        parser.error("Use W16_RAM_KB=608 or 600")
    args.output.mkdir(parents=True)
    with tempfile.TemporaryDirectory(dir=args.output) as tmp:
        disk, launcher = install(args.exe.resolve(), Path(tmp))
        if mode == "CGA" and launcher == "w16p4":
            parser.error("Choose stock W16.TAR for CGA")
        cmd = ["qemu-system-i386", "-cpu", "486", "-m", "4", "-vga", "std",
               "-display", "none", "-qmp", "stdio", "-net", "none",
               "-serial", "file:../serial.log", "-parallel", "none",
               "-drive", "file=guest.img,format=raw,if=ide,index=0"]
        if limit:
            cmd.extend(memory_cap(Path(tmp), limit))
        with subprocess.Popen(cmd, cwd=tmp, stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, text=True) as vm:
            try:
                exercise(vm, launcher, mode, args.steps)
            finally:
                if vm.poll() is None:
                    vm.kill()
        try:
            log = subprocess.check_output(["mtype", "-i", disk, "::/root/run.log"])
        except subprocess.CalledProcessError:
            raise SystemExit("No W16 log. Inspect exit.ppm and serial.log.") from None
        if limit:
            check_memory(disk, args.output, limit)
        (args.output / "run.log").write_bytes(log)
        print(log.decode("ascii", errors="replace"))
        if b"program exited with code 0;" not in log:
            raise SystemExit("No clean W16 exit. Inspect the output directory.")
        if b"bank " in log and b"unavailable (memory" in log:
            raise SystemExit("Cold API bank unavailable. Inspect the W16 log.")
        if os.getenv("W16_SAVE") in ("1", "6"):
            version = 6 if os.getenv("W16_SAVE") == "6" else 3
            for name, size in (("rev88-1.eng", 53 if version == 6 else 44), ("rev88.w16", 10)):
                saved = subprocess.check_output(["mtype", "-i", disk, "::/root/" + name])
                if len(saved) != size:
                    raise SystemExit("Bad file size for " + name)
                if name.endswith(".eng"):
                    first = second = 0
                    for byte in saved[:-2]:
                        first = (first + byte) % 255
                        second = (second + first) % 255
                    if (not saved.startswith(b"REV88" + bytes([version])) or
                            saved[-2:] != bytes((first, second))):
                        raise SystemExit(f"Invalid version {version} garage record")
                elif (not saved.startswith(b"REV88W\x01") or max(saved[7:9]) > 1 or
                      saved[-1] != 255 - saved[7] - 8 * saved[8]):
                    raise SystemExit("Invalid Win16 preference record")
                (args.output / name).write_bytes(saved)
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
