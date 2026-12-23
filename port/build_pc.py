"""Build the native PC version of Gauntlet Dark Legacy (32-bit Windows) from this repository's source.

The GameCube build (configure.py, ninja) is not touched: this compiles the game's own source with clang for
i686-w64-mingw32, defines PLATFORM_PC (and NON_MATCHING), leaves out the Nintendo SDK and CodeWarrior runtime
sources and links port/sdk in their place.

usage: python port/build_pc.py [--toolchain <llvm-mingw folder>] [--dol <main.dol>] [-j N] [--clean]
  --toolchain  llvm-mingw (with the i686 target); default: $GDL_LLVM_MINGW
  --dol        main.dol for the three embedded assets; default: orig/GUNE5D/sys/main.dol
Output: build/pc/gauntlet_dl.exe; objects in build/pc/obj (only changed files are rebuilt); errors in
build/pc/build.log."""
import argparse, concurrent.futures, os, re, shutil, subprocess, sys, time

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
OUT = os.path.join(ROOT, "build", "pc")
GAME_DIRS = ["src/code", "src/gc", "src/shell3d", "src/zlib"]
PORT_DIRS = ["port/sdk", "port/host"]
CXX_AS_C = {"src/code/mb/mb_blit.c", "src/code/mb/mb_stats.c"}   # .c units the original compiled as C++ (configure.py)

DEFINES = ["-DPLATFORM_PC", "-DNON_MATCHING", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1"]
# close to CodeWarrior's behaviour: signed char (-char signed), no strict aliasing, wrapping ints, no fused multiply-add
FLAGS = ["-O1", "-g", "-fno-omit-frame-pointer", "-w", "-fsigned-char", "-fno-strict-aliasing", "-fwrapv", "-ffp-contract=off", "-fms-extensions",
         "-ferror-limit=20",
         # CodeWarrior accepted these mismatches; newer clang makes them errors
         "-Wno-error=incompatible-pointer-types", "-Wno-error=incompatible-function-pointer-types", "-Wno-error=int-conversion", "-include", "pc_prelude.h"]


def sources():
    out = []
    for d in GAME_DIRS + PORT_DIRS:
        full = os.path.join(ROOT, d)
        for base, _, files in os.walk(full):
            for f in files:
                if f.endswith((".c", ".cpp")):
                    out.append(os.path.relpath(os.path.join(base, f), ROOT).replace("\\", "/"))
    return sorted(out)


def tool(tc, name):
    p = os.path.join(tc, "bin", "i686-w64-mingw32-" + name)
    return p + ".exe" if os.name == "nt" else p


def needs_build(src, obj, dep):
    if not os.path.exists(obj) or not os.path.exists(dep):
        return True
    t = os.path.getmtime(obj)
    if os.path.getmtime(os.path.abspath(__file__)) > t:   # the flags and defines are in this file
        return True
    with open(dep) as f:
        text = f.read().replace("\\\n", " ")
    if ": " not in text:   # ": " so a drive letter (C:) is not taken for the end of the target
        return True
    for path in re.split(r"(?<!\\)\s+", text.split(": ", 1)[1].strip()):   # a space in a path is written "\ "
        path = os.path.join(ROOT, path.replace("\\ ", " "))
        if not os.path.exists(path) or os.path.getmtime(path) > t:
            return True
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--toolchain", default=os.environ.get("GDL_LLVM_MINGW"))
    ap.add_argument("--dol", default=os.path.join(ROOT, "orig", "GUNE5D", "sys", "main.dol"))
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--clean", action="store_true")
    a = ap.parse_args()
    if not a.toolchain or not os.path.exists(tool(a.toolchain, "clang")):
        sys.exit("llvm-mingw with the i686 target not found: pass --toolchain or set GDL_LLVM_MINGW")
    if a.clean and os.path.exists(OUT):
        shutil.rmtree(OUT)
    inc = os.path.join(OUT, "include")
    model, extract = os.path.join(inc, "assets", "static_model.inc"), os.path.join(ROOT, "port", "extract_static.py")
    if not os.path.exists(model) or os.path.getmtime(extract) > os.path.getmtime(model):
        subprocess.run([sys.executable, extract, a.dol, inc], check=True)
    with open(os.path.join(ROOT, "port", "version.txt")) as f:
        text = '#define GAME_VERSION "%s"\n' % re.sub(r"[^\w.+-]", "", f.read())
    header = os.path.join(inc, "game_version.h")
    if not os.path.exists(header) or open(header).read() != text:   # left alone when it is the same, so nothing is rebuilt
        with open(header, "w") as f:
            f.write(text)
    objdir = os.path.join(OUT, "obj")
    os.makedirs(objdir, exist_ok=True)
    # objects from before the header lists included include/ (-MMD left it out) are all rebuilt once
    stamp = os.path.join(objdir, "deps-v2")
    if not os.path.exists(stamp):
        for f in os.listdir(objdir):
            if f.endswith(".d"):
                os.remove(os.path.join(objdir, f))
        open(stamp, "w").close()
    cc, cxx = tool(a.toolchain, "clang"), tool(a.toolchain, "clang++")
    incs = ["-I" + os.path.join(ROOT, "port", "include"), "-I" + inc, "-idirafter", os.path.join(ROOT, "include")]

    def job(src):
        obj = os.path.join(objdir, src.replace("/", "_") + ".o")
        dep = obj[:-2] + ".d"
        if not needs_build(os.path.join(ROOT, src), obj, dep):
            return src, obj, None
        cpp = src.endswith(".cpp") or src in CXX_AS_C
        cmd = ([cxx, "-std=gnu++11", "-fno-exceptions", "-fno-rtti"] + (["-x", "c++"] if src.endswith(".c") else [])
               if cpp else [cc, "-std=gnu99"])
        cmd += ["-c", "-MD", "-MF", dep] + FLAGS + DEFINES + incs + [src, "-o", obj]
        r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
        return src, obj, (r.stderr or "failed") if r.returncode else None

    t0 = time.time()
    srcs = sources()
    with concurrent.futures.ThreadPoolExecutor(a.j) as ex:
        results = list(ex.map(job, srcs))
    failed = [(s, e) for s, _, e in results if e]
    log = open(os.path.join(OUT, "build.log"), "w")
    for s, e in failed:
        log.write("== %s\n%s\n" % (s, e))
    if failed:
        log.close()
        print("compile failed: %d of %d files (details in build/pc/build.log)" % (len(failed), len(srcs)))
        for s, e in failed[:5]:
            first = next((l for l in e.splitlines() if "error" in l), e.splitlines()[0] if e else "")
            print("  " + first[:200])
        sys.exit(1)
    exe = os.path.join(OUT, "gauntlet_dl.exe")
    # not --large-address-aware: the game keeps pointers in 31 bits in places (fakelib.c streams), so it stays below 2 GB
    r = subprocess.run([cxx, "-o", exe] + [o for _, o, _ in results] + ["-static", "-mwindows", "-lwinmm", "-lopengl32", "-lgdi32", "-lole32", "-lshell32", "-luuid", "-lwindowscodecs", "-lws2_32", "-lwinhttp",
                        # CodeWarrior kept string literals writable and the game writes into some (psx2.c fed_upper)
                        "-Xlinker", "-Xlink=-section:.rdata,RW", "-Wl,-Map=" + exe[:-4] + ".map"],
                       cwd=ROOT, capture_output=True, text=True)
    log.write(r.stderr)
    log.close()
    if r.returncode:
        print("link failed (details in build/pc/build.log)")
        print("\n".join(r.stderr.splitlines()[:5]))
        sys.exit(1)
    # the button prompt pictures (port/tools/gen_prompt_art.py) go beside the program
    art = os.path.join(ROOT, "port", "assets", "prompts.png")
    if os.path.exists(art):
        shutil.copyfile(art, os.path.join(OUT, "prompts.png"))
    print("built %s (%d files, %.1f s)" % (os.path.relpath(exe, ROOT), len(srcs), time.time() - t0))


if __name__ == "__main__":
    main()
