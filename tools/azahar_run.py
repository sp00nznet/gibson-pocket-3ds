"""Drive GIBSON POCKET in Azahar against a real sshd and keep the proof (after ashcombe-3ds/tools/azahar_run.py).

    python tools/azahar_run.py firstusable --host <ip> --user <user> --pwfile <file>
    python tools/azahar_run.py badkey      --host <ip> --user <user> --pwfile <file>
    python tools/azahar_run.py badpass     --host <ip> --user <user>
    python tools/azahar_run.py noanswer    (dials 192.0.2.1, TEST-NET, where nobody answers)
    python tools/azahar_run.py title --secs 10

Writes hosts.cfg (with the password, in the emulator's own SD card only, never in the repo) and auto.txt into
sdmc:/3ds/gibson-pocket in a portable Azahar copy (F:/tools/azahar/gibson-pocket-0), starts the .3dsx, watches
the app's log.txt for "shot <name>" and grabs the emulator window into docs/screenshots/<name>.png, then checks
the log: no "timeout"/"failed", and the scenario's own expectations. Exits 1 on a failure.
firstusable leaves the host's key in known_hosts; badkey swaps it for another real key and expects a refusal.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent
AZ = Path("F:/tools/azahar/azahar-windows-msvc-2126.2")
INST = Path("F:/tools/azahar/gibson-pocket-0")

FIRST = r"""dial box
waitstate keyprompt
shot hostkey
button A
waitstate session
waitfor $
type stty size\r
waitfor 30 80
shot shell
zoom
wait 1500
type clear; stty size\r
waitfor 24 66
shot zoom66
zoom
wait 1000
type clear; stty size\r
waitfor 30 80
type sleep 100\r
wait 1500
ctrl c
type echo ctrl-c-ok\r
waitfor ctrl-c-ok
screen
type htop\r
wait 5000
shot htop
panel SPECS
wait 4500
shot specs
panel NET
wait 500
shot net
panel KEYS
type q
wait 1000
type rm -f /tmp/gp-vim.txt; vim /tmp/gp-vim.txt\r
wait 2500
type ihello from the pocket
key Esc
wait 300
shot vim
type :wq\r
wait 1500
type cat /tmp/gp-vim.txt\r
waitfor hello from the pocket
shot after-vim
screen
type seq 1 400 | less\r
wait 1500
key Sym
key Down
key Sym
wait 800
screen
shot less
type q
wait 800
type tmux new -s gp\r
wait 2500
type htop\r
wait 3000
shot tmux
type q
wait 500
ctrl b
type d
waitfor detached
type tmux kill-server\r
panel NYX
nyx
nyx
wait 300
shot nyx
panel KEYS
type exit\r
waitstate hosts
shot hosts
quit
"""
TYPING = r"""dial box
waitstate session
waitfor $
type cat > /tmp/gp-cat.txt\r
wait 1000
type the quick brown fox jumps over the lazy dog 0123456789\r
ctrl d
type cat /tmp/gp-cat.txt\r
wait 1500
screen
type vim /tmp/gp-v2.txt\r
wait 2500
type ihello from the pocket
key Esc
wait 500
screen
type :q!\r
wait 800
type exit\r
waitstate hosts
quit
"""
SCRIPTS = {
    "typing": TYPING,
    "firstusable": FIRST,
    "badkey": "dial box\nwaitstate hosts\nwait 500\nscreen\nshot refused\nquit\n",
    "badpass": "dial box\nwaitstate keyprompt\nbutton A\nwaitstate hosts\nwait 500\nscreen\nshot badpass\nquit\n",
    "noanswer": "dial box\nwaitstate hosts\nwait 500\nscreen\nshot noanswer\nquit\n",
}
EXPECT = {
    "typing": [r"\| the quick brown fox jumps over the lazy dog 0123456789"],
    "firstusable": [r"state keyprompt", r"state session", r"\| 30 80", r"shot htop", r"\| hello from the pocket",
                    r"zoom 66x24", r"\^C", r"state hosts", r"(?m)\| 5[0-9]$"],   # the last: less paged down
    "badkey": [r"\| HOST KEY CHANGED", r"state hosts \(refused"],
    "badpass": [r"login failed"],
    "noanswer": [r"no answer from|connect failed"],
}


def instance():
    if not (INST / "azahar.exe").exists():
        shutil.copytree(AZ, INST, ignore=shutil.ignore_patterns("*.zip"))
    user = INST / "user"
    (user / "config").mkdir(parents=True, exist_ok=True)
    src = Path(os.environ["APPDATA"]) / "Azahar"
    for sub in ["sysdata", "nand"]:
        if (src / sub).exists() and not (user / sub).exists():
            shutil.copytree(src / sub, user / sub)
    ini = (src / "config" / "qt-config.ini").read_text(encoding="utf-8")
    ini = ini.replace("use_gdbstub=true", "use_gdbstub=false").replace("confirmClose=true", "confirmClose=false")
    if os.environ.get("AZAHAR_API"):   # 2 = Vulkan, for when the desktop has no OpenGL (a locked or remote session)
        ini = ini.replace("graphics_api\\default=true", "graphics_api\\default=false")
        ini = re.sub(r"(?m)^graphics_api=\d+", "graphics_api=" + os.environ["AZAHAR_API"], ini)
    (user / "config" / "qt-config.ini").write_text(ini, encoding="utf-8")
    d = user / "sdmc" / "3ds" / "gibson-pocket"
    d.mkdir(parents=True, exist_ok=True)
    return d


def shot(pid, path):
    h = subprocess.run(["powershell", "-NoProfile", "-c", f"(Get-Process -Id {pid}).MainWindowHandle"],
                       capture_output=True, text=True).stdout.strip()
    r = subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "gdigrab", "-draw_mouse", "0", "-i", f"hwnd={int(h):#x}",
                        "-frames:v", "1", str(path)], capture_output=True, text=True)
    if r.returncode != 0:
        return False
    try:   # keep only the two 3DS screens (Azahar's default stacked layout in its window)
        from PIL import Image
        im = Image.open(path)
        w, h = im.size
        im.crop((int(w * 0.3435), int(h * 0.0605), int(w * 0.6565), int(h * 0.9465))).convert("RGB").save(path, optimize=True)
    except ImportError:
        pass
    return True


def from_bmp(bmp, png):
    """The app's own framebuffer dump (main.c dump_shot), as a PNG."""
    for _ in range(20):
        if bmp.exists() and bmp.stat().st_size >= 54 + 400 * 3 * 480:
            break
        time.sleep(0.1)
    else:
        return False
    from PIL import Image
    Image.open(bmp).convert("RGB").save(png, optimize=True)
    bmp.unlink()
    return True


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=list(SCRIPTS) + ["title"])
    ap.add_argument("--host", default="192.0.2.1")   # TEST-NET; pass your sshd
    ap.add_argument("--port", type=int, default=22)
    ap.add_argument("--user", default="gibsontest")
    ap.add_argument("--pwfile", help="a file holding the test password (kept out of the repo)")
    ap.add_argument("--secs", type=int, default=240)
    ap.add_argument("--build", default=str(HERE / "gibson-pocket.3dsx"))
    a = ap.parse_args()
    d = instance()
    pw = Path(a.pwfile).read_text().strip() if a.pwfile else ""
    if a.mode == "badpass":
        pw = "not-the-password"
    host = "192.0.2.1" if a.mode == "noanswer" else a.host
    (d / "hosts.cfg").write_text(f"box {host} {a.port} {a.user}" + (f" pass={pw}" if pw else "") + "\n")
    kh = d / "known_hosts"
    if a.mode in ("firstusable", "badpass"):
        kh.unlink(missing_ok=True)
    if a.mode == "badkey":   # the same host, someone else's real key
        k = d / "otherkey"
        for f in (k, k.with_suffix(".pub")):
            f.unlink(missing_ok=True)
        subprocess.run(["ssh-keygen", "-q", "-t", "ecdsa", "-N", "", "-f", str(k)], check=True)
        key = " ".join(k.with_suffix(".pub").read_text().split()[:2])
        kh.write_text(f"{a.host} {key}\n")
    auto = d / "auto.txt"
    if a.mode == "title":
        auto.unlink(missing_ok=True)
    else:
        auto.write_text(SCRIPTS[a.mode])
    log = d / "log.txt"
    log.unlink(missing_ok=True)
    shots = HERE / "docs" / "screenshots"
    shots.mkdir(parents=True, exist_ok=True)
    p = subprocess.Popen([str(INST / "azahar.exe"), a.build], cwd=str(INST))
    taken, t0, pos, seen = [], time.time(), 0, set()
    try:
        while time.time() - t0 < a.secs and p.poll() is None:
            time.sleep(0.05)
            if not log.exists():
                if a.mode == "title" and time.time() - t0 > 8:
                    print("shot title", "ok" if shot(p.pid, shots / "title.png") else "FAILED")
                    break
                continue
            text = log.read_text(errors="replace")
            new, pos = text[pos:], len(text)
            for line in new.splitlines():
                m = re.search(r"\bshot (\S+)", line)
                if m and m.group(1) not in seen:
                    seen.add(m.group(1))
                    time.sleep(0.3)
                    ok = from_bmp(d / "shots" / f"{m.group(1)}.bmp", shots / f"{m.group(1)}.png") or shot(p.pid, shots / f"{m.group(1)}.png")
                    taken.append(m.group(1))
                    print("shot", m.group(1), "ok" if ok else "FAILED", flush=True)
                if re.search(r"\d quit$", line):
                    raise StopIteration
    except StopIteration:
        pass
    time.sleep(0.5)
    p.kill()
    text = log.read_text(errors="replace") if log.exists() else ""
    print(text[-6000:])
    bad = [l for l in text.splitlines() if re.search(r"timeout|failed: no (host|key)", l)]
    if a.mode != "title":
        if " quit" not in text:
            bad.append("never reached quit")
        for e in EXPECT[a.mode]:
            if not re.search(e, text):
                bad.append(f"expected /{e}/ in the log")
    for l in bad:
        print("FAIL", l)
    print("PASS" if not bad else "FAIL", a.mode, f"shots {len(taken)}")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
