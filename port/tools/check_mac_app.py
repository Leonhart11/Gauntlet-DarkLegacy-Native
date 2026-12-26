"""Try the finished Mac package as a player would, on a Mac, with the made-up files that check.py --keep left:

  the setup     the app's own program copies the made-up disc image into a new game folder, all files equal; a second time it keeps it
  the game      started from there with a window and OpenGL: title, new hero, tower; pictures of it, and no OpenGL error in the log
  the launcher  opened as an app: a picture, a click on START SETUP and on PLAY (a Mac may forbid the clicks: "skip" then)
  signature     the app is whole; what the Mac's own check says about it is printed

usage: python3 port/tools/check_mac_app.py <GauntletDL-Native-v...-macos.zip> --out <folder for pictures and logs>"""
import argparse, base64, ctypes, filecmp, os, platform, re, shutil, subprocess, sys, tempfile, time
import check, check_data

APP = "Gauntlet Dark Legacy.app"
SHOTS = [400, 620, 700, 800, 900, 920, 950]


def shell(*cmd, **more):
    return subprocess.run(cmd, capture_output=True, text=True, **more)


def same_tree(a, b):
    c = filecmp.dircmp(a, b, ignore=[])
    return not (c.left_only or c.right_only or c.funny_files) and not filecmp.cmpfiles(a, b, c.common_files, shallow=False)[1] and \
        all(same_tree(os.path.join(a, d), os.path.join(b, d)) for d in c.common_dirs)


def click(x, y):
    """the mouse, through the system"""
    class Point(ctypes.Structure):
        _fields_ = [("x", ctypes.c_double), ("y", ctypes.c_double)]
    cg = ctypes.CDLL("/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices")
    cg.CGEventCreateMouseEvent.restype = ctypes.c_void_p
    cg.CGEventCreateMouseEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint32, Point, ctypes.c_uint32]
    cg.CGEventPost.argtypes = [ctypes.c_uint32, ctypes.c_void_p]
    for kind in (5, 1, 2):      # moved, down, up
        cg.CGEventPost(0, cg.CGEventCreateMouseEvent(None, kind, Point(x, y), 0))
        time.sleep(0.25)


def window_of(pid):
    """where the program's window is: x, y, w, h, without its title bar's height taken off"""
    source = """
ObjC.import('CoreGraphics'); ObjC.import('Foundation');
var l = ObjC.deepUnwrap(ObjC.castRefToObject($.CGWindowListCopyWindowInfo(1, 0))) || [];
l.filter(w => w.kCGWindowOwnerPID == %d && w.kCGWindowLayer == 0).map(w => [w.kCGWindowBounds.X, w.kCGWindowBounds.Y, w.kCGWindowBounds.Width, w.kCGWindowBounds.Height].join(' ')).join('\\n')""" % pid
    r = shell("osascript", "-l", "JavaScript", "-e", source)
    rows = [[float(v) for v in l.split()] for l in r.stdout.splitlines() if len(l.split()) == 4]
    if rows:
        return max(rows, key=lambda r: r[2] * r[3])
    # the system doesn't say: the launcher opens in the middle, and on GitHub's screens it takes this part
    print("where the window is:", (r.stderr or "no answer").strip()[:300])
    cg = ctypes.CDLL("/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices")
    cg.CGDisplayPixelsWide.restype = cg.CGDisplayPixelsHigh.restype = ctypes.c_size_t
    w, h = (f(cg.CGMainDisplayID()) for f in (cg.CGDisplayPixelsWide, cg.CGDisplayPixelsHigh))
    return [.142 * w, .093 * h, .716 * w, .789 * h]


def window_run(command, game, out):
    """the game with its window. It asks for a hero's files that the hidden runs didn't need: they are made, and it starts again"""
    log = os.path.join(game, "gdl.log")
    for _ in range(12):
        p, end, missing = subprocess.Popen(command, cwd=game, stdout=open(os.path.join(out, "game-output.txt"), "w"), stderr=subprocess.STDOUT), time.time() + 400, set()
        shot = time.time() + 12
        while p.poll() is None and not missing and time.time() < end:
            time.sleep(0.5)
            if shot and time.time() > shot:
                shell("screencapture", "-x", os.path.join(out, "screen-game.png"))
                shot = 0
            with open(log, "rb") as f:
                f.seek(max(0, os.path.getsize(log) - 100000))
                missing = {m for m in re.findall(r"DVDOpen: no file (/\S+/\S+)", f.read().decode("latin1")) if not os.path.exists(game + "/game/files" + m)}
        if p.poll() is not None:
            return p.returncode
        p.kill()
        p.wait()
        if not [m for m in missing if check_data.make(os.path.join(game, "game", "files"), m)]:
            return "none, " + ("it misses " + min(missing) if missing else "still running after 400 s")
    return "none, it always misses files"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("package")
    ap.add_argument("--out", required=True)
    ap.add_argument("--print-pictures", action="store_true", help="also into the log, as text, for whoever can only read that")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    start, work = time.time(), os.path.realpath(tempfile.mkdtemp())
    os.environ.update(GDL_TEST_DISC="1", RECOMP_LOBBY="http://127.0.0.1:9")
    print(platform.platform(), platform.machine())
    subprocess.run(["ditto", "-x", "-k", a.package, work], check=True)
    app = os.path.join(work, os.listdir(work)[0], APP)
    program = os.path.join(app, "Contents", "Resources", "program")
    r = shell("codesign", "--verify", "--deep", "--strict", "--verbose=2", app)
    check.result("the app's signature is whole", r.returncode == 0, r.stderr.strip().splitlines()[-1] if r.stderr else "")
    print("the Mac's own verdict:", (shell("spctl", "--assess", "--type", "execute", "--verbose=2", app).stderr or "none").strip())

    # the setup
    disc, home = os.path.join(work, "It's a disc.iso"), os.path.join(work, "home")
    check_data.disc(check.FILES, check_data.main_dol(), disc)
    data = os.path.join(home, "Library", "Application Support", "Gauntlet Dark Legacy")
    game = os.path.join(data, "GauntletDL-Native")
    os.makedirs(os.path.join(data, "gldata"))
    setup = [os.path.join(program, "gauntlet_dl"), "-setup", game, "-disc", disc]
    r = shell(*setup)
    check.result("the setup", r.returncode == 0 and "[100%]" in r.stdout and same_tree(check.FILES, os.path.join(game, "game", "files")), r.stdout.strip().splitlines()[-1] if r.stdout else r.stderr[-200:])
    r = shell(*setup)
    check.result("the setup again", r.returncode == 0 and "there already" in r.stdout)

    # the game with its window
    with open(os.path.join(game, "graphics.ini"), "w") as f:
        f.write("[Graphics]\r\nDisplayMode=0\r\nWindowWidth=640\r\nWindowHeight=400\r\n")
    exe = os.path.join(game, "gauntlet_dl")
    os.environ["GDL_TEST_CLOCK"] = "1"      # with FrameRate=30 every frame takes the same game time, also on a slow Mac
    code = window_run([exe, "-log", "-nomovies", "-seed", "7", "-frames", "1100", "-gfx", "FrameRate=30,RenderScale=50,MSAA=0", "-input", check.NEW + check.PLAY,
                       "-shots", ",".join(map(str, SHOTS))], game, out)
    del os.environ["GDL_TEST_CLOCK"]
    log = check.read(os.path.join(game, "gdl.log"))
    gl = re.search(r"gfx: (OpenGL .*)", log)
    lines = [l[:200] for l in log.splitlines() if not re.search("DVDOpen|sound:|prompts:", l)]
    print("\n".join(lines if len(lines) < 220 else lines[:160] + ["..."] + lines[-60:]))
    if code != 0 or not gl or not re.search(check.TOWER, log):
        print(check.read(os.path.join(out, "game-output.txt"))[-2000:])
    check.result("the game with a window", code == 0 and bool(gl) and bool(re.search(check.TOWER, log)), "code %s, %s" % (code, gl.group(1) if gl else "no OpenGL"))
    bad = re.findall(r"^.*(?:shader|GL error|compile|CRASH|FATAL|HANG).*$", log, re.M)
    check.result("no OpenGL complaint", bool(gl) and not bad, bad[0][:100] if bad else "")
    tower = re.search(r"frame (\d+): " + check.TOWER, log)
    drawn = {}
    for n in SHOTS:
        path = os.path.join(game, "shot_%05d.bmp" % n)
        if os.path.exists(path):
            with open(path, "rb") as f:
                drawn[n] = len(set(f.read()[54:]))      # 1 or 2 values: all of one color
    print("different values in each picture:", drawn)
    after = [n for n in drawn if tower and n > int(tower[1]) + 50]
    check.result("pictures of the tower too", any(drawn[n] > 2 for n in after), "" if after else "none was taken after frame %s" % (tower and tower[1]))
    for f in sorted(os.listdir(game)):
        if f.endswith(".bmp"):
            shell("sips", "-s", "format", "png", os.path.join(game, f), "--out", os.path.join(out, "game-" + f[:-4] + ".png"))
        elif f.endswith((".log", ".txt")):
            shutil.copy(os.path.join(game, f), os.path.join(out, "game-" + f))

    # the launcher, first without a game folder
    shutil.rmtree(game)
    with open(os.path.join(data, "gldata", "gauntlet.ini"), "w") as f:
        f.write("[darklegacy]\nDisc=%s\n[Launcher]\nCheckUpdates=0\n" % disc)
    err = open(os.path.join(out, "launcher-output.txt"), "w")
    p = subprocess.Popen([os.path.join(app, "Contents", "MacOS", "GauntletLauncher")], env=dict(os.environ, HOME=home), stdout=err, stderr=err)
    time.sleep(6)
    shell("screencapture", "-x", os.path.join(out, "screen-launcher.png"))
    where = window_of(p.pid)
    check.result("the launcher runs", p.poll() is None, "window %s" % where)
    if where and p.poll() is None:
        def at(x, y):       # the launcher's own 1600 x 960, below the title bar
            bar = 28
            s = min(where[2] / 1600, (where[3] - bar) / 960)
            click(where[0] + (where[2] - 1600 * s) / 2 + x * s, where[1] + bar + (where[3] - bar - 960 * s) / 2 + y * s)
        at(800, 60)         # comes to the front
        at(1449, 530)       # START SETUP
        for _ in range(40):
            time.sleep(1)
            if os.path.exists(os.path.join(game, ".made-by-setup")):
                break
        made = os.path.exists(os.path.join(game, "gauntlet_dl"))
        check.result("START SETUP in the launcher", made or None, "" if made else "no click arrived, or it failed: see the picture")
        time.sleep(2)
        shell("screencapture", "-x", os.path.join(out, "screen-launcher-setup.png"))
        at(110, 245)        # the page Controls: its small window runs the game
        time.sleep(12)
        shell("screencapture", "-x", os.path.join(out, "screen-launcher-page.png"))
    p.terminate()
    try:
        p.wait(10)
    except subprocess.TimeoutExpired:
        p.kill()
    time.sleep(1)
    left = shell("pgrep", "-fl", "gauntlet_dl").stdout.strip()
    check.result("nothing stays behind", not left, left[:100])
    crashes = os.path.expanduser("~/Library/Logs/DiagnosticReports")
    for f in os.listdir(crashes) if os.path.isdir(crashes) else []:
        if f.lower().startswith("gauntlet"):
            shutil.copy(os.path.join(crashes, f), out)
            check.result("no crash report", False, f)
    if a.print_pictures:
        for f in sorted(os.listdir(out)):
            if f.endswith(".png"):
                small = os.path.join(work, "small.jpg")
                shell("sips", "-Z", "1000", "-s", "format", "jpeg", "-s", "formatOptions", "60", os.path.join(out, f), "--out", small)
                with open(small, "rb") as g:
                    print("PICTURE %s %s" % (f, base64.b64encode(g.read()).decode()), flush=True)
                os.remove(small)
    shutil.rmtree(work, ignore_errors=True)
    return check.finish(start)


if __name__ == "__main__":
    sys.exit(main())
