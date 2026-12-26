#!/usr/bin/env python3
"""python3 port/tools/mac_look.py x86_64|arm64|linux: after a failed check.py on a Mac, prints what is needed to find the cause
from the run's page alone: where the variables ended up, a level under the debugger, and the same
built with --find-overruns. Made-up files only (build/check/files, from check.py)."""
import concurrent.futures, os, re, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CHECK = os.path.join(ROOT, "build", "check")
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check
LEVEL = next(r for r in check.RUNS if r[0] == "level 101")
ARGS = ["-headless", "-nogl", "-nomovies", "-log", "-seed", "7", "-game", os.path.join(CHECK, "files"), "-frames", str(LEVEL[1])] + LEVEL[2]


def sh(cmd, limit=240, **kw):
    try:
        p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, timeout=limit, **kw)
        return p.stdout.decode("utf-8", "replace")
    except subprocess.TimeoutExpired as e:
        return (e.stdout or b"").decode("utf-8", "replace") + "\n(stopped after %d s)" % limit


def section(name, text, most=400):
    lines = text.splitlines()
    print("==== %s\n%s\n" % (name, "\n".join(l[:240] for l in (lines if len(lines) <= most else lines[:most - 60] + ["..."] + lines[-60:]))), flush=True)


def folder(name, build):
    d = os.path.join(CHECK, "look", name)
    shutil.rmtree(d, ignore_errors=True)
    shutil.copytree(os.path.join(CHECK, "sys"), os.path.join(d, "sys"))
    for f in ("gauntlet_dl", "prompts.png", "Inter-Bold.ttf"):
        shutil.copy2(os.path.join(build, f), d)
    return d


def end(d):
    try:
        with open(os.path.join(d, "gdl.log"), errors="replace") as f:
            return "\nthe end of its log:\n" + "".join(f.readlines()[-12:])
    except OSError:
        return "\n(it wrote no log)"


def main():
    arch = sys.argv[1]
    sdl = ["--sdl", sys.argv[2]] if len(sys.argv) > 2 else []
    build = os.path.join(ROOT, "build", "linux" if arch == "linux" else os.path.join("mac", arch))
    exe = os.path.join(build, "gauntlet_dl")
    env = dict(os.environ, RECOMP_LOBBY="http://127.0.0.1:9", SDL_AUDIODRIVER="dummy")
    check.made_up_files()       # check.py deletes its own at the end
    u = "" if arch == "linux" else "_"
    names = sh([shutil.which("llvm-nm") or "nm", "-n"] + ([] if arch == "linux" else ["-m"]) + [exe]).splitlines()
    for wanted, before, after in (("mem_reserved", 12, 6),):
        for i, l in enumerate(names):
            if l.split()[-1:] == [u + wanted]:
                section("around " + wanted, "\n".join(names[max(0, i - before):i + after]))
    if arch != "linux":
        section("tools", sh("clang --version; ld -v 2>&1 | head -3; otool -l %s | grep -A 9 sectname | grep -E 'sectname|addr|size|offset|align|flags'" % exe, shell=True))

    def debugger():
        d = folder("debugger", build)
        script = os.path.join(d, "script")
        with open(script, "w") as f:
            f.write("run\nbt 30\nregister read\ndisassemble -c 6\nup\nframe variable\nprocess kill\nquit\n")
        cmd = ["lldb", "--batch", "-s", script, "--", os.path.join(d, "gauntlet_dl")] + ARGS
        return sh((["sudo", "-n", "-E"] if arch != "linux" else []) + cmd, cwd=d, env=dict(env, HOME=d)) + end(d)

    def overruns():
        made = sh([sys.executable, os.path.join(ROOT, "port", "build_unix.py"), "--find-overruns"] + (["--mac", arch] if arch != "linux" else []) + sdl, 600, cwd=ROOT)
        if not os.path.exists(os.path.join(build + "-overruns", "gauntlet_dl")):
            return made
        d = folder("overruns", build + "-overruns")
        said = sh([os.path.join(d, "gauntlet_dl")] + ARGS, cwd=d, env=dict(env, HOME=d, ASAN_OPTIONS="halt_on_error=0:detect_leaks=0:handle_segv=0:handle_abort=0"))
        return made + "\n".join(l for l in said.splitlines() if re.search(r"ERROR|^(READ|WRITE)|^ +#[0-6] |is located|FATAL|SUMMARY|found", l)) + end(d)
    if arch != "linux":
        sh(["sudo", "-n", "DevToolsSecurity", "-enable"])
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        a, b = pool.submit(debugger), pool.submit(overruns)
        section("under the debugger", a.result())
        section("overruns", b.result())


main()
