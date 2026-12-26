"""Build the native PC version of Gauntlet Dark Legacy (64-bit Windows; two older programs with --pointers 4 and --bits 32) from this repository's source.

The GameCube build (configure.py, ninja) is not touched: this compiles the game's own source with clang for
x86_64-w64-mingw32, defines PLATFORM_PC (and NON_MATCHING), leaves out the Nintendo SDK and CodeWarrior runtime
sources and links port/sdk in their place.

usage: python port/build_pc.py [--toolchain <llvm-mingw folder>] [--dol <main.dol>] [-j N] [--clean] [--pointers 8|4] [--bits 64|32]
  --toolchain  llvm-mingw (with the x86_64 target; i686 for --bits 32); default: $GDL_LLVM_MINGW
  --dol        main.dol for the three embedded assets; default: orig/GUNE5D/sys/main.dol
  --pointers   8 (default): the true 64-bit program, stored pointers take 8 bytes (PC_PTR8): from the source as it is.
               4: the older 64-bit program, output in build/pc4: from a marked copy of the source, build/pc4/src, in which
               they take 4 bytes, so all the game points at has to stay below 2 GB (port/ptr32.py says how it works).
  --bits 32    the older 32-bit program, output in build/pc32.
Files, saves and online messages are the same in all three.
Output: build/pc/gauntlet_dl.exe; objects in build/pc/obj (only changed files are rebuilt); errors in
build/pc/build.log."""
import argparse, concurrent.futures, os, re, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # setup.ps1 runs this with python -I, which leaves it out
import ptr32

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


def tool(tc, name, bits=32):
    p = os.path.join(tc, "bin", ("x86_64" if bits == 64 else "i686") + "-w64-mingw32-" + name)
    return p + ".exe" if os.name == "nt" else p


def needs_build(src, obj, dep):
    if not os.path.exists(obj) or not os.path.exists(dep):
        return True
    t = os.path.getmtime(obj)
    if max(os.path.getmtime(f) for f in (__file__, ptr32.__file__)) > t:   # the flags and defines are in this file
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


def marked_copy(out):
    """the source for --pointers 4: the game's pointers marked as 4 bytes; files that stay the same are left alone"""
    texts = {}
    for top in ["include", "port/include"] + GAME_DIRS + PORT_DIRS:
        for base, _, files in os.walk(os.path.join(ROOT, top)):
            for f in files:
                path = os.path.join(base, f)
                with open(path, encoding="latin-1", newline="") as h:
                    texts[os.path.relpath(path, ROOT).replace("\\", "/")] = h.read().replace("\r\n", "\n")      # ptr32.py reads lines that end in \n
    names = ptr32.pointer_types(texts.values())
    for path, text in texts.items():
        if path.endswith((".c", ".cpp", ".h", ".inc")) and not path.startswith("port/include/"):
            text = ptr32.mark(text, names, path.startswith("port/") and not path.endswith(".h"))
        to = os.path.join(out, path)
        if os.path.exists(to):
            with open(to, encoding="latin-1", newline="") as h:
                if h.read() == text:
                    continue
        os.makedirs(os.path.dirname(to), exist_ok=True)
        with open(to, "w", encoding="latin-1", newline="") as h:
            h.write(text)
    for base, _, files in os.walk(out):        # files that are gone from the source
        for f in files:
            if os.path.relpath(os.path.join(base, f), out).replace("\\", "/") not in texts:
                os.remove(os.path.join(base, f))


def main():
    global OUT
    ap = argparse.ArgumentParser()
    ap.add_argument("--toolchain", default=os.environ.get("GDL_LLVM_MINGW"))
    ap.add_argument("--dol", default=os.path.join(ROOT, "orig", "GUNE5D", "sys", "main.dol"))
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--clean", action="store_true")
    ap.add_argument("--bits", type=int, choices=(64, 32), default=64)
    ap.add_argument("--pointers", type=int, choices=(8, 4))
    a = ap.parse_args()
    if a.bits == 32 and a.pointers == 8:
        sys.exit("--pointers 8 is a 64-bit build")
    ptr8 = a.bits == 64 and a.pointers != 4
    if a.bits == 32:
        OUT += "32"
    elif not ptr8:
        OUT += "4"
    if not a.toolchain or not os.path.exists(tool(a.toolchain, "clang", a.bits)):
        sys.exit("llvm-mingw with the x86_64 (--bits 32: i686) target not found: pass --toolchain or set GDL_LLVM_MINGW")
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
    kind = os.path.join(objdir, "pointers-8" if ptr8 else "bits-%d" % a.bits)
    if not os.path.exists(kind):       # build/pc held objects of the older programs before
        shutil.rmtree(objdir)
        os.makedirs(objdir)
        open(kind, "w").close()
    # objects from before the header lists included include/ (-MMD left it out) are all rebuilt once
    stamp = os.path.join(objdir, "deps-v2")
    if not os.path.exists(stamp):
        for f in os.listdir(objdir):
            if f.endswith(".d"):
                os.remove(os.path.join(objdir, f))
        open(stamp, "w").close()
    cc, cxx = tool(a.toolchain, "clang", a.bits), tool(a.toolchain, "clang++", a.bits)
    root = ROOT
    if ptr8:
        shutil.rmtree(os.path.join(OUT, "src"), ignore_errors=True)     # the marked copy the older program was made from
    elif a.bits == 64:
        root = os.path.join(OUT, "src")
        marked_copy(root)
    incs = ["-I" + os.path.join(root, "port", "include"), "-I" + inc, "-idirafter", os.path.join(root, "include")]

    defines = DEFINES + (["-DPC_PTR8"] if ptr8 else [])

    def job(src):
        obj = os.path.join(objdir, src.replace("/", "_") + ".o")
        dep = obj[:-2] + ".d"
        if not needs_build(os.path.join(root, src), obj, dep):
            return src, obj, None
        cpp = src.endswith(".cpp") or src in CXX_AS_C
        cmd = ([cxx, "-std=gnu++11", "-fno-exceptions", "-fno-rtti"] + (["-x", "c++"] if src.endswith(".c") else [])
               if cpp else [cc, "-std=gnu99"])
        if a.bits == 64:       # by way of clang's own text form, where ptr32.fix_ir can help it
            ir = obj[:-2] + ".ll"
            r = subprocess.run(cmd + ["-S", "-emit-llvm", "-Xclang", "-disable-llvm-passes", "-fno-discard-value-names", "-MD", "-MF", dep, "-MT", "obj"] + FLAGS + defines + incs + [src, "-o", ir],
                               cwd=root, capture_output=True, text=True)
            if r.returncode == 0:
                with open(ir, encoding="utf-8", newline="") as h:
                    text = h.read() if ptr8 else ptr32.fix_ir(h.read())
                if src.startswith("src/"):
                    text = ptr32.natural_order(text) if ptr8 else ptr32.same_order(text)
                if not ptr8:
                    text = ptr32.check(text, src)
                with open(ir, "w", encoding="utf-8", newline="") as h:
                    h.write(text)
                r = subprocess.run([cc, "-c", "-O1", "-w", ir, "-o", obj], cwd=root, capture_output=True, text=True)
                os.remove(ir)
            return src, obj, (r.stderr or "failed") if r.returncode else None
        cmd += ["-c", "-MD", "-MF", dep] + FLAGS + defines + incs + [src, "-o", obj]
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
        print("compile failed: %d of %d files (details in %s/build.log)" % (len(failed), len(srcs), os.path.relpath(OUT, ROOT)))
        for s, e in failed[:5]:
            first = next((l for l in e.splitlines() if "error" in l), e.splitlines()[0] if e else "")
            print("  " + first[:200])
        sys.exit(1)
    exe = os.path.join(OUT, "gauntlet_dl.exe")
    # 32-bit: not --large-address-aware, the game keeps pointers in 31 bits in places (fakelib.c streams), so it stays below 2 GB
    # --pointers 4 has the whole address space; only the program (at a fixed address), the game's heap and the stacks of its
    # threads stay below 2 GB (port/host/lowmem.c, which also holds the entry point). In the true 64-bit program nothing has to
    low = ["-Wl,--image-base,0x400000"] + ["-Wl,-Xlink=-%s:no" % x for x in ("dynamicbase", "highentropyva")] + ["-Wl,-e,pc_entry"] if a.bits == 64 and not ptr8 else []
    r = subprocess.run([cxx, "-o", exe] + low + [o for _, o, _ in results] + ["-static", "-mwindows", "-lwinmm", "-lopengl32", "-lgdi32", "-lole32", "-lshell32", "-luuid", "-lwindowscodecs", "-lws2_32", "-lwinhttp",
                        # CodeWarrior kept string literals writable and the game writes into some (psx2.c fed_upper)
                        "-Xlinker", "-Xlink=-section:.rdata,RW", "-Wl,-Map=" + exe[:-4] + ".map"],
                       cwd=ROOT, capture_output=True, text=True)
    log.write(r.stderr)
    log.close()
    if r.returncode:
        print("link failed (details in %s/build.log)" % os.path.relpath(OUT, ROOT))
        print("\n".join(r.stderr.splitlines()[:5]))
        sys.exit(1)
    # the button prompt pictures (port/tools/gen_prompt_art.py) go beside the program
    art = os.path.join(ROOT, "port", "assets", "prompts.png")
    if os.path.exists(art):
        shutil.copyfile(art, os.path.join(OUT, "prompts.png"))
    print("built %s (%d files, %.1f s)" % (os.path.relpath(exe, ROOT), len(srcs), time.time() - t0))


if __name__ == "__main__":
    main()
