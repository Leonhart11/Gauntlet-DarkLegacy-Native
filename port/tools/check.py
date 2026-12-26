"""The regression test of the PC version: one command, a table, and PASS or FAIL (exit code 0 or 1).

usage: python port/tools/check.py [--game <folder with the disc's files>] [--toolchain <llvm-mingw>] [--sysroot <older Linux>]
                                   [--no-build] [--quick] [--arm <older Linux for ARM>]
       python3 port/tools/check.py --linux-only [--keep]
       python3 port/tools/check.py --mac arm64[,x86_64] --sdl <SDL2's headers> [--reference <build/check/runs of a Linux run>] [--keep]

What it does, without a window, sound or graphics driver (-headless -nogl):
  builds      the game (64-bit) and the two older versions (--pointers 4, --bits 32), and the GameCube build (main.dol: OK)
              when it is set up in this folder
  play        first start without a save, a new hero, loading that hero, the introduction, a level, a boss up to the
              shop, with made-up game files (check_data.py), so that no disc is needed
  older 64    on Linux (through Wine): the same runs in the older 64-bit version have to give the same log and the same
              save files, byte for byte, and each version has to load the other's hero
  Linux       on Linux: the native Linux version (build_unix.py) plays the same runs without Wine and has to give the
              same log and save files as the Windows version, loads its hero and the other way round
  ARM         on Linux, with --arm: the Linux version for ARM processors does all that too, in qemu-aarch64-static
  Mac         on a Mac only the Mac version runs: the same runs, two copies online, and with --reference (the logs and saves
              that a Linux run left, where the Windows version has given the same) the comparison
  online      on Linux: two copies on this machine in one boss level, also the game with the older 64-bit version
              and with the native Linux version
  --game      the play runs once more with the real files; error lines the game prints that are not in check_known.txt
              fail (--accept adds them)

On Windows only the game itself runs, one copy at a time, not while a game of ours is open, and nothing more after a
graphics driver error in the Windows log. Nothing here reaches the
online lobby. Not covered: the picture, sound, movies, real controllers, the 32-bit version's play, a real internet line,
long sessions, and every level and boss that isn't in RUNS.
Everything it makes is in build/check; the logs of the last run stay there."""
import argparse
import concurrent.futures
import ctypes
import filecmp
import os
import re
import shutil
import subprocess
import sys
import time

import check_data

ROOT = check_data.ROOT
OUT = os.path.join(ROOT, "build", "check")
FILES = os.path.join(OUT, "files")
KNOWN = os.path.join(ROOT, "port", "tools", "check_known.txt")
WINDOWS = os.name == "nt"
MAC = sys.platform == "darwin"
KEEP = []                               # --keep
ARM_RUNNER = []                         # what starts a program for ARM Linux here
NATIVE = {"linux": "the Linux version", "linux-arm64": "the ARM Linux version", "mac/arm64": "the Apple Silicon version", "mac/x86_64": "the Intel Mac version"}
HEAP = 0x03000000                       # PC_HEAP_FREE in port/sdk/os.c
GAMES = ("gauntletdl.exe", "gauntletdl-64.exe", "gauntlet_dl.exe", "mohf_native.exe")

# presses on controller 1: past the title, a new hero or the first saved one, then all buttons in turn
TITLE = "100:down+130:a+300:start+500:a"
NEW = TITLE + "".join("+%d:a" % f for f in range(560, 860, 60))
LOAD = TITLE + "+560:down+590:a+650:a+710:a+770:a+830:a+1000:up+1040:a+1100:a+1160:a+1220:a"
PLAY = "".join("+%d:%s" % (f, "yb"[i % 2]) for i, f in enumerate(range(860, 1660, 20))) + "".join("+%d:%s" % (f, "yaxb"[i % 4]) for i, f in enumerate(range(1700, 7000, 100)))
TOWER = r"game_mode 0x4010"
ONLINE_PORT = 47100

# name, frames, options, what the log has to hold in this order
LEVEL = "TestGod=1,TestGo=1250,TestWave=0x%X,TestTour=2"
BOSS = "TestGod=1,TestGo=1250,TestWave=0x205,TestBoss=100"
RUNS = [
    ("first start", 900, ["-input", "100:a+160:a+220:a"], [r'CARD: saved slot 0 "Gauntlet', r"game_mode 0x8009"]),
    ("introduction", 9000, [], [r"game_mode 0x8009", r"game_mode 0x8008", r"game_mode 0x8008", r"game_mode 0x8001"]),
    ("new hero", 2500, ["-input", NEW + PLAY], [r"game_mode 0x400B", r"save: \w+ to file 0: ok", TOWER]),
    ("load hero", 2400, ["-input", LOAD], [r"game_mode 0x400B", r"saves: 1 hero files", r"save: \w+ to file 0: ok", TOWER]),
    ("level 101", 5000, ["-input", NEW + PLAY, "-coop", LEVEL % 0x101], [TOWER, r"game_mode 0x400F", TOWER, r"wave 101 P1 .*state 1"]),
    ("level 202", 5000, ["-input", NEW + PLAY, "-coop", LEVEL % 0x202], [TOWER, r"game_mode 0x400F", TOWER, r"wave 202 P1 .*state 1"]),
    ("level 301", 5000, ["-input", NEW + PLAY, "-coop", LEVEL % 0x301], [TOWER, r"game_mode 0x400F", TOWER, r"wave 301 P1 .*state 1"]),
    ("boss 205", 12000, ["-host", "", "-input", NEW + PLAY, "-coop", BOSS],
     [TOWER, r"boss level 205, boss 34", r"lava: a ball lands", r"brought the boss or a part of it down",
      r"game_mode 0x4012"]),
]
NEEDS = {"new hero": "first start", "load hero": "new hero"}      # the save folder a run starts with; the others: "first start"
EXACT = ("introduction", "new hero", "level 101", "level 202", "level 301")     # a hosted game's network runs on the clock

results = []


def result(name, ok, note=""):
    results.append(ok)
    print("%-4s %-46s %s" % ("skip" if ok is None else "ok" if ok else "FAIL", name, note), flush=True)
    return ok


def slug(name):
    return re.sub(r"\W+", "-", name)


def windows_path(path):
    return path if WINDOWS else "Z:" + path.replace("/", "\\")


def read(path):
    try:
        with open(path, encoding="latin-1", newline="") as f:
            return f.read().replace("\r", "")
    except OSError:
        return ""


def open_games():
    """our games that run on this PC (Windows)"""
    if not WINDOWS:
        return []
    out = subprocess.run(["tasklist", "/fo", "csv", "/nh"], capture_output=True, text=True).stdout.lower()
    return [g for g in GAMES if '"%s"' % g in out]


def driver_error(seconds):
    """a graphics driver error in the Windows log of the last seconds: nothing more is run then"""
    if not WINDOWS:
        return False
    query = "*[System[Provider[@Name='nvlddmkm' or @Name='Display'] and TimeCreated[timediff(@SystemTime) <= %d]]]" % (seconds * 1000)
    return bool(subprocess.run(["wevtutil", "qe", "System", "/q:" + query, "/c:1", "/f:text"], capture_output=True, text=True).stdout.strip())


def peak_memory(process):
    """the most memory the program had in use, in bytes (Windows)"""
    class Counters(ctypes.Structure):
        _fields_ = [("cb", ctypes.c_uint32), ("faults", ctypes.c_uint32)] + [(n, ctypes.c_size_t) for n in
                    ("peak_working", "working", "a", "b", "c", "d", "private", "peak_private")]
    c = Counters(cb=ctypes.sizeof(Counters))
    get = ctypes.windll.kernel32.K32GetProcessMemoryInfo
    get.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32]
    return c.peak_private if get(int(process._handle), ctypes.byref(c), c.cb) else 0


class Run:
    driver_failed = False

    def __init__(self, folder, build, args, files, save=None, seed=7, limit=300):
        self.folder = os.path.join(OUT, "runs", folder)
        shutil.rmtree(self.folder, ignore_errors=True)
        os.makedirs(self.folder)
        if save and os.path.isdir(save):
            shutil.copytree(save, os.path.join(self.folder, "save"))
        native = build in NATIVE
        self.program = os.path.join(ROOT, "build", build, "gauntlet_dl" if native else "gauntlet_dl.exe")
        self.exe = shutil.copy(self.program, self.folder)
        self.command = (ARM_RUNNER if build == "linux-arm64" else [] if WINDOWS or native else ["wine"]) + [self.exe, "-headless", "-nogl", "-nomovies", "-log", "-seed", str(seed),
                                                                  "-game", files if native else windows_path(files)] + args
        self.limit, self.code, self.memory, self.stopped = limit, None, 0, ""

    def go(self):
        env = dict(os.environ, RECOMP_LOBBY="http://127.0.0.1:9")
        if not WINDOWS:
            env.update(WINEDEBUG="-all", WINEPREFIX=os.path.join(OUT, "wine"))
        flags = {"creationflags": subprocess.BELOW_NORMAL_PRIORITY_CLASS} if WINDOWS else {}
        if open_games():
            self.stopped = "not run: %s is open" % open_games()[0]
        if Run.driver_failed:
            self.stopped = "not run after the graphics driver's error"
        if self.stopped:
            return self
        start = time.time()
        p = subprocess.Popen(self.command, cwd=self.folder, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, **flags)
        end = time.time() + self.limit
        while p.poll() is None:
            time.sleep(0.1 if not WINDOWS else 0.5)
            if time.time() > end:
                self.stopped = "still running after %d s" % self.limit
            elif WINDOWS and [g for g in open_games() if g != "gauntlet_dl.exe"]:
                self.stopped = "stopped, a game was opened"
            if self.stopped:
                p.kill()
        self.code = p.wait()
        if WINDOWS:
            self.memory = peak_memory(p)
            if driver_error(int(time.time() - start) + 5):
                Run.driver_failed, self.stopped = True, "graphics driver error in the Windows log"
        os.remove(self.exe)
        return self

    @property
    def log(self):
        return read(os.path.join(self.folder, "gdl.log"))

    @property
    def game_log(self):
        return read(os.path.join(self.folder, "gdl_game.log"))

    @property
    def save(self):
        return os.path.join(self.folder, "save")

    def heap(self):
        return max([int(x) for x in re.findall(r"^TOTAL: +(\d+)", self.game_log, re.M)], default=0)

    def problem(self, expected):
        """what went wrong, or "" """
        log = self.log
        if self.stopped:
            return self.stopped
        bad = re.search(r"(CRASH|FATAL|HANG)[^\n]*", log)
        if bad or self.code != 0:
            return bad.group(0)[:110] if bad else "ended with code %s" % self.code
        if not re.search(r"frame limit \d+ reached", log):
            return "stopped before its last frame"
        at = 0
        for e in expected:
            m = re.compile(e).search(log, at)
            if not m:
                return "never came to: " + e
            at = m.end()
        if self.heap() > HEAP * 0.9:
            return "the game's memory is nearly full: %d of %d bytes" % (self.heap(), HEAP)
        return ""


def comparable(run):
    """both logs without what is allowed to differ: times, addresses, and memory sizes (pointers take twice the room)"""
    lines = []
    for text in (run.log, run.game_log):
        for line in text.split("\n"):
            if re.search(r"sound:|speed:|call stack|TIME=|MEM|alloc=|exe offsets|^[A-Z ]+: +\d+$", line):
                continue
            lines.append(re.sub(r"^\[ *[\d.]+\] |pbLoad \d+|, [\d.]+ ms|(?<=game files: ).*", "", line))
    return lines


def differences(a, b):
    a, b = comparable(a), comparable(b)
    n = sum(x != y for x, y in zip(a, b)) + abs(len(a) - len(b))
    first = next((x or y for x, y in zip(a, b) if x != y), "") if n else ""
    return n, first


def same_files(a, b):
    names = sorted(os.listdir(a)) if os.path.isdir(a) else []
    return bool(names) and names == sorted(os.listdir(b) if os.path.isdir(b) else []) and all(
        filecmp.cmp(os.path.join(a, n), os.path.join(b, n), shallow=False) for n in names)


# ---------------------------------------------------------------- the parts

def builds(a):
    def build(name, flags):
        tool = ["--toolchain", a.toolchain] if a.toolchain else []
        script = "build_pc.py"
        if name == "the Linux version":
            script, tool = "build_unix.py", ["--sysroot", a.sysroot] if a.sysroot else []
        if name == NATIVE["linux-arm64"]:
            script, tool = "build_unix.py", ["--arch", "arm64", "--sysroot", a.arm] + (["--sdl", a.sdl] if a.sdl else [])
        p = subprocess.run([sys.executable, os.path.join(ROOT, "port", script), "-j", str(a.jobs)] + tool + flags, capture_output=True, text=True, cwd=ROOT)
        out = p.stdout + p.stderr
        ok = p.returncode == 0 and "built" in out
        with open(os.path.join(OUT, "build-%s.log" % slug(name)), "w") as f:
            f.write(out)
        return result("build: " + name, ok, "" if ok else "see build/check/build-%s.log" % slug(name))
    done = build("the game (64-bit)", [])
    older = build("older 64-bit version", ["--pointers", "4"])
    build("older 32-bit version", ["--bits", "32"])
    native = build("the Linux version", []) if not WINDOWS else None
    if a.arm:
        build(NATIVE["linux-arm64"], []) or sys.exit(1)
    ninja = shutil.which("ninja") or a.ninja
    if ninja and os.path.exists(os.path.join(ROOT, "build.ninja")):
        p = subprocess.run([ninja], capture_output=True, text=True, cwd=ROOT)
        made, disc = os.path.join(ROOT, "build", "GUNE5D", "main.dol"), os.path.join(ROOT, "orig", "GUNE5D", "sys", "main.dol")
        same = p.returncode == 0 and os.path.exists(made) and os.path.exists(disc) and filecmp.cmp(made, disc, shallow=False)
        result("build: GameCube", same, "main.dol is the disc's" if same else "main.dol differs, or ninja failed")
    else:
        result("build: GameCube", None, "not set up here (ninja, configure.py)")
    return done, older, native


def with_files(make_run):
    """runs it, and again as long as it misses made-up files"""
    for _ in range(12):
        r = make_run().go()
        missing = [m for m in sorted(set(re.findall(r"DVDOpen: no file (\S+)", r.log))) if m.startswith("/") and "/" in m[1:]
                   and not os.path.exists(FILES + m)]
        if not [m for m in missing if check_data.make(FILES, m)]:
            break
    return r


def play(build, label, files, wanted, jobs, port, made_up=True):
    """every run of RUNS that is wanted, in the order of their saves; name -> Run"""
    done = {}

    def one(run):
        name, frames, args, expected = run
        args = list(args)
        if "-host" in args:
            args[args.index("-host") + 1] = str(port)
        before = done.get(NEEDS.get(name, "first start"))
        save = before.save if before and name != "first start" else None

        def make():
            return Run("%s-%s" % (label, slug(name)), build, ["-frames", str(frames)] + args, files, save, limit=300 if made_up else 900)
        done[name] = with_files(make) if made_up else make().go()
    todo = [r for r in RUNS if r[0] in wanted]
    order = [r for r in todo if r[0] in NEEDS or r[0] in NEEDS.values()]
    for r in order:
        one(r)
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        list(pool.map(one, [r for r in todo if r not in order]))
    return done


def show(run):
    """the end of a run's log, for where the log can't be fetched (GitHub's pages)"""
    print("---- %s" % " ".join(run.command)[-300:])
    lines = [l for l in run.log.splitlines() if "DVDOpen" not in l]
    print("\n".join(l[:200] for l in lines[:15] + ["..."] + lines[-45:]))
    offsets = re.findall(r"^\[ *[\d.]+\]   from (0x[0-9A-F]{1,7})$", run.log, re.M)
    if offsets and run.program:
        print(subprocess.run(["atos", "-o", run.program, "-offset"] + offsets, capture_output=True, text=True).stdout)
    print("----", flush=True)


def report(label, runs, made_up=True):
    for name, frames, _, expected in RUNS:
        if name in runs:
            r = runs[name]
            bad = r.problem(expected)
            note = "%d frames" % frames + (", %.1f of %d MB of game memory" % (r.heap() / 1048576, HEAP >> 20) if r.heap() else "")
            result("%s: %s" % (label, name), not bad, bad or note + (", program %d MB" % (r.memory >> 20) if r.memory else ""))
            if bad and MAC:
                show(r)


def compare(new, old, old_name="the older 64-bit version", old_build="pc4"):
    for name in EXACT:
        if name in new and name in old:
            n, first = differences(new[name], old[name])
            result("same as %s: %s" % (old_name, name), n == 0, "%d of %d log lines differ%s" % (n, len(comparable(new[name])), ": " + first[:70] if n else ""))
    heroes = [os.path.join(x["new hero"].save, "heroes") for x in (new, old)]
    result("save files equal, byte for byte", same_files(*heroes), ", ".join(sorted(os.listdir(heroes[0]))) if os.path.isdir(heroes[0]) else "no saves")
    _, frames, args, expected = next(r for r in RUNS if r[0] == "load hero")
    for name, build, save in (("the game loads %s's hero" % old_name, "pc", old), (old_name + " loads the game's hero", old_build, new)):
        r = Run("swap-%s-%s" % (old_build, build), build, ["-frames", str(frames)] + args, FILES, save["new hero"].save).go()
        bad = r.problem(expected)
        result(name, not bad, bad)


class Kept:
    """a run that another computer made"""
    def __init__(self, folder):
        self.log, self.game_log, self.save = read(os.path.join(folder, "gdl.log")), read(os.path.join(folder, "gdl_game.log")), os.path.join(folder, "save")


def compare_kept(folder, runs, build):
    """a Mac's runs with those that the Linux version made elsewhere"""
    kept = {name: Kept(os.path.join(folder, "linux-" + slug(name))) for name in runs}
    for name in EXACT:
        if name in runs:
            n, first = differences(runs[name], kept[name])
            result("%s, same as on Linux: %s" % (build, name), n == 0 and bool(kept[name].log), "%d of %d log lines differ%s" % (n, len(comparable(runs[name])), ": " + first[:70] if n else ""))
    result("%s: save files equal, byte for byte" % build, same_files(*[os.path.join(x["new hero"].save, "heroes") for x in (runs, kept)]))
    _, frames, args, expected = next(r for r in RUNS if r[0] == "load hero")
    bad = Run("swap-" + slug(build), build, ["-frames", str(frames)] + args, FILES, kept["new hero"].save).go().problem(expected)
    result("%s loads a hero from Linux" % build, not bad, bad)


def without_windows(a, start):
    """a Mac's own versions, or only the Linux one"""
    done = []
    for name in ["mac/" + arch for arch in a.mac.split(",")] if a.mac else ["linux"]:
        p = subprocess.run([sys.executable, os.path.join(ROOT, "port", "build_unix.py"), "-j", str(a.jobs)] + (["--mac", name[4:]] if a.mac else []) +
                           (["--sysroot", a.sysroot] if a.sysroot else []) + (["--sdl", a.sdl] if a.sdl else []),
                           capture_output=True, text=True, cwd=ROOT) if not a.no_build else None
        if p:
            print(p.stdout + p.stderr)
        if result("build: " + NATIVE[name], not p or p.returncode == 0):
            done.append(name)
    if not done:
        return finish(start)
    made_up_files()
    wanted = [r[0] for r in RUNS]
    for i, build in enumerate(done):
        runs = play(build, slug(build), FILES, wanted, a.jobs, ONLINE_PORT + i)
        report(NATIVE[build], runs)
        if a.reference:
            compare_kept(a.reference, runs, build)
    pairs = [("%s hosts %s" % (NATIVE[h], NATIVE[g]), h, g) for h in done for g in done if h != g] or [(NATIVE[done[0]] + " with itself", done[0], done[0])]
    for line in online(runs["first start"].save, False, False, pairs):
        result(*line)
    return finish(start)


def made_up_files():
    shutil.rmtree(FILES, ignore_errors=True)
    check_data.everything(FILES)
    os.makedirs(os.path.join(OUT, "sys"), exist_ok=True)
    with open(os.path.join(OUT, "sys", "main.dol"), "wb") as f:     # the Linux and Mac versions read the static model at each start
        f.write(check_data.main_dol())


def online(save, older, native, pairs=None):
    """two copies on this machine, in real time, so all pairs at once; the lines for the table"""
    lines = []
    pairs = pairs or [("the game with the game", "pc", "pc")] + ([("the game hosts the older 64-bit version", "pc", "pc4"), ("the older 64-bit version hosts the game", "pc4", "pc")] if older else [])
    pairs += [("the Windows version hosts the Linux version", "pc", "linux"), ("the Linux version hosts the Windows version", "linux", "pc")] if native else []
    if ARM_RUNNER:
        for other in ("pc", "linux"):
            pairs += [("ARM hosts %s" % other, "linux-arm64", other), ("%s hosts ARM" % other, other, "linux-arm64")]
    waiting = []
    with concurrent.futures.ThreadPoolExecutor(2 * len(pairs)) as pool:
        for i, (name, host, guest) in enumerate(pairs):
            port = ONLINE_PORT + 10 + i
            common = ["-pace", "-frames", "2700", "-input", NEW + PLAY]
            h = Run("online%d-host" % i, host, common + ["-host", str(port), "-coop", BOSS.replace("TestGo=1250", "TestGo=1500")], FILES, save, 7)
            g = Run("online%d-guest" % i, guest, common + ["-join", "127.0.0.1:%d" % port, "-coop", "TestGod=1"], FILES, save, 8)
            waiting.append((name, pool.submit(h.go), h, g))
        time.sleep(1)
        waiting = [(name, h, pool.submit(g.go)) for name, _, h, g in waiting]
    for name, h, g in waiting:
        g = g.result()
        bad = h.problem([r"online: hero 2 .* joins the level", r"level 205 starts for everybody", r"online: level 205, number \d+, 2 heroes", r"online: hero 2 .* joins the level"])
        bad = "host: " + bad if bad else g.problem([r"online: joined", r"level D00 as the host's|the tower here is the host's now", r"level 205 as the host's", r"online: hero 1 .* joins the level"])
        if not bad:
            boss = [re.findall(r"boss level 205, boss (\d+)", x.log) for x in (h, g)]
            bad = "" if boss[0] and boss[0][0] == "34" else "the host never saw the boss"
        lines.append(("online: " + name, not bad, bad or "tower and boss level together"))
    return lines


def errors(run):
    """the kinds of error lines a run printed, without their numbers"""
    return {re.sub(r"0x[0-9A-Fa-f]+|\d+", "#", x).strip() for x in re.findall(r"^--> ERROR: *(.*)$", run.game_log, re.M)}


def real_files(a):
    folder = a.game
    for inner in ("", "files", os.path.join("game", "files")):
        if os.path.isdir(os.path.join(a.game, inner, "gauntlet")):
            folder = os.path.abspath(os.path.join(a.game, inner))
            break
    else:
        return result("real files", False, "no gauntlet folder in " + a.game)
    runs = play("pc", "real", folder, [r[0] for r in RUNS if not a.quick or r[0] in ("first start", "new hero", "level 101")], 1, ONLINE_PORT + 2, made_up=False)
    report("real files", runs)
    found = set().union(*(errors(r) for r in runs.values()))
    known = set(read(KNOWN).split("\n")) - {""}
    if a.accept:
        with open(KNOWN, "w", encoding="latin-1", newline="\n") as f:
            f.write("".join(x + "\n" for x in sorted(known | found)))
        known |= found
    fresh = sorted(found - known)
    result("real files: no new kinds of error lines", not fresh, "; ".join(fresh)[:160] if fresh else "%d known" % len(found))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--game", help="the folder with the disc's files: also run with them")
    ap.add_argument("--accept", action="store_true", help="with --game: the error lines of this run are fine from now on")
    ap.add_argument("--toolchain", default=os.environ.get("GDL_LLVM_MINGW"))
    ap.add_argument("--sysroot", default=os.environ.get("GDL_SYSROOT"), help="build_unix.py's --sysroot")
    ap.add_argument("--arm", help="on Linux: unix_sysroot.py's folder for arm64; checks the ARM version too (needs qemu-aarch64-static)")
    ap.add_argument("--mac", help="on a Mac: arm64, x86_64 or both with a comma")
    ap.add_argument("--linux-only", action="store_true", help="on Linux: nothing that needs Wine or the Windows compiler")
    ap.add_argument("--keep", action="store_true", help="leave the made-up game files in build/check/files")
    ap.add_argument("--reference", help="on a Mac: build/check/runs of a Linux run")
    ap.add_argument("--sdl", help="build_unix.py's --sdl")
    ap.add_argument("--ninja", help="ninja, when it isn't on the PATH")
    ap.add_argument("--no-build", action="store_true")
    ap.add_argument("--quick", action="store_true", help="only a hero, a level and the boss")
    ap.add_argument("-j", "--jobs", type=int, default=2)
    a = ap.parse_args()
    start = time.time()
    if open_games():
        sys.exit("%s is open: close it first" % open_games()[0])
    if MAC != bool(a.mac):
        sys.exit("--mac is for a Mac, and needed there")
    if not WINDOWS and not MAC and not a.linux_only and not shutil.which("wine"):
        sys.exit("wine not found (Linux runs the Windows program through it)")
    if a.arm:
        ARM_RUNNER.extend(["qemu-aarch64-static", "-L", os.path.abspath(a.arm)])
    shutil.rmtree(os.path.join(OUT, "runs"), ignore_errors=True)
    os.makedirs(OUT, exist_ok=True)
    KEEP.extend([1] if a.keep else [])
    if MAC or a.linux_only:
        return without_windows(a, start)

    dol = os.path.join(ROOT, "orig", "GUNE5D", "sys", "main.dol")
    if not os.path.exists(dol):         # no disc here: a made-up static model, so that the program can be built
        for build in ("pc", "pc4", "pc32"):
            inc = os.path.join(ROOT, "build", build, "include", "assets", "static_model.inc")
            if not os.path.exists(inc):
                os.makedirs(os.path.dirname(inc), exist_ok=True)
                with open(inc, "w") as f:
                    f.write(check_data.static_model())
    have, older, native = (True, True, not WINDOWS) if a.no_build else builds(a)
    if not have:
        return finish(start)
    made_up_files()
    if not WINDOWS:                     # Wine makes its folder on the first call: not from several runs at once
        subprocess.run(["wine", "cmd", "/c", "exit"], env=dict(os.environ, WINEDEBUG="-all", WINEPREFIX=os.path.join(OUT, "wine")), capture_output=True)

    wanted = [r[0] for r in RUNS if not a.quick or r[0] in ("first start", "new hero", "level 101", "boss 205")]
    game = play("pc", "game", FILES, wanted, 1 if WINDOWS else 3, ONLINE_PORT)
    report("the game", game)
    if WINDOWS:
        result("older versions and two copies online", None, "they run on Linux only")
    else:
        with concurrent.futures.ThreadPoolExecutor(1) as pool:
            together = None if a.quick else pool.submit(online, game["first start"].save, older, native)     # in real time, 45 s
            if older:
                old = play("pc4", "older", FILES, wanted, 2, ONLINE_PORT + 1)
                report("older 64-bit version", old)
                compare(game, old)
            if native:
                linux = play("linux", "linux", FILES, wanted, 2, ONLINE_PORT + 3)
                report("Linux version", linux)
                compare(game, linux, "the Linux version", "linux")
            if a.arm:
                arm = play("linux-arm64", "arm", FILES, wanted, 3, ONLINE_PORT + 4)
                report("ARM Linux version", arm)
                compare(game, arm, "the ARM Linux version", "linux-arm64")
            for line in together.result() if together else ():
                result(*line)
    if a.game:
        real_files(a)
    return finish(start)


def finish(start):
    if not KEEP:
        shutil.rmtree(FILES, ignore_errors=True)    # the logs stay, nothing big does
    failed = results.count(False)
    print("\n%s: %d checks, %d failed, %d skipped, %d s" % ("FAIL" if failed else "PASS", len(results), failed, results.count(None), time.time() - start))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
