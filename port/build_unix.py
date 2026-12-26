"""Build the native Linux or Mac version from the same source as the Windows one.

The game's code and port/host, port/sdk are the files Windows gets too; port/unix has the few Windows functions they use,
on top of SDL2 and the C library. Needs clang and lld; SDL2's headers. Pointers take 8 bytes as in the main Windows build.
The three pictures and fonts of main.dol are not built in: port/unix/unix_setup.c reads them at the start from the player's own
copy, so the program holds no game data.

usage: python3 port/build_unix.py [--sysroot DIR] [-j N] [--clean]                     on Linux
       python port/build_unix.py --toolchain <llvm-mingw> --sysroot DIR --sdl DIR      on Windows, for Linux: the compiler of the
                                                                     Windows build makes Linux programs too
       python3 port/build_unix.py --mac arm64 --sdl DIR [-j N] [--clean]                on a Mac (or x86_64), with Xcode's tools;
                                                                     DIR holds SDL2's headers (as DIR/SDL.h)
       python3 port/build_unix.py --mac arm64 --zig DIR      on Linux: only to see that it compiles and links. DIR is the
                                                                     folder of the "ziglang" package, which has the headers
Output: build/linux (or build/mac/arm64, ...)/gauntlet_dl, with prompts.png and the font beside it; errors in build.log there."""
import argparse, concurrent.futures, glob, os, plistlib, re, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_pc, ptr32

ROOT = build_pc.ROOT
UNIX_DIR = "port/unix"


def marked_copy(out):
    """The source with the one change it needs here: `long` has 32 bits on the GameCube and on Windows, but 64 on Linux and
    Mac, so it becomes `int` (`long long` stays). Files that stay the same are left alone, so only changes are rebuilt."""
    seen = set()
    for top in ["include", "port/include"] + build_pc.GAME_DIRS + build_pc.PORT_DIRS:
        for base, _, files in os.walk(os.path.join(ROOT, top)):
            for f in files:
                path = os.path.join(base, f)
                rel = os.path.relpath(path, ROOT).replace("\\", "/")
                with open(path, encoding="latin-1", newline="") as h:
                    text = h.read().replace("\r\n", "\n")
                if f.endswith((".c", ".cpp", ".h", ".inc")):
                    text = re.sub(r"\blong\b(?:\s+long\b)?", lambda m: m.group(0) if m.group(0) != "long" else "int", text)
                    text = re.sub(r"\bint int\b", "int", text)
                to = os.path.join(out, rel)
                seen.add(rel)
                if os.path.exists(to):
                    with open(to, encoding="latin-1", newline="") as h:
                        if h.read() == text:
                            continue
                os.makedirs(os.path.dirname(to), exist_ok=True)
                with open(to, "w", encoding="latin-1", newline="") as h:
                    h.write(text)
    for base, _, files in os.walk(out):
        for f in files:
            if os.path.relpath(os.path.join(base, f), out).replace("\\", "/") not in seen:
                os.remove(os.path.join(base, f))


def elf_order(t):
    """Two things the Windows linker is told that this one can't be: a GC_ORDERED group (types.h) becomes one section whose
    parts stand in their order, and text the game writes into (CodeWarrior kept it writable) goes to writable memory."""
    groups, out = {}, []
    for line in t.split("\n"):
        g = re.search(r'section "\.(bss|data)\$(\w*?)(\d\d)"', line) if line.startswith("@") else None
        if g:
            line = line.replace(g.group(0), 'section ".%s.%s"' % (g.group(1), g.group(2)))
            key = g.group(1) + g.group(2)
            if key not in groups:
                groups[key] = (len(out), [])
                out.append(None)
            groups[key][1].append((g.group(3), line))
            continue
        if re.match(r"@\.str[\w.]* = private unnamed_addr constant ", line):
            line = line.replace("private unnamed_addr constant", "private global", 1).replace(", align", ', section ".data.gdlstr", align', 1)
        out.append(line)
    for at, lines in groups.values():
        out[at] = "\n".join(x for _, x in sorted(lines))
    return "\n".join(out)


def macho_order(t):
    """The same for a Mac. Its zeroed globals also go to different places for `static` and shared ones; here they stay together
    in the order of the file, as everywhere else."""
    out = []
    for line in elf_order(t).split("\n"):
        if line.startswith("@") and not re.match(r"@llvm\.", line):
            line = re.sub(r'section "\.(bss|data)\.(\w+)"', lambda g: 'section "__DATA,__%s_%s%s"' % (g.group(1)[0], g.group(2)[:12], ",zerofill" if g.group(1) == "bss" else ""), line)
            if ' section "' not in line and " global " in line and " external " not in line and re.search(r" (?:zeroinitializer|null|false|0|0\.0+e\+00|undef), align ", line):
                line = re.sub(r", align (?=\d+)", ', section "__DATA,__gdl_bss,zerofill", align ', line, count=1)
        out.append(line)
    return "\n".join(out)


def apart(t, mac):
    """--find-overruns: room between the game's zeroed variables, so that writing past one shows. The filled ones stay together:
    the game reads several of its tables through their neighbour on purpose, and so do those with a section of their own."""
    lines = []
    for line in t.split("\n"):
        if line.startswith("@") and " global " in line and " external " not in line and "no_sanitize_address" not in line and \
                (' section "' in line or not re.search(r" (?:zeroinitializer|null|false|0|0\.0+e\+00|undef), align ", line)):
            if mac:
                line = re.sub(r'section "\.(bss|data)\.(\w+)"', lambda g: 'section "__DATA,__%s_%s%s"' % (g.group(1)[0], g.group(2)[:12], ",zerofill" if g.group(1) == "bss" else ""), line)
            line = re.sub(r", (?=(?:section \"[^\"]*\", )?align \d+)", ", no_sanitize_address, ", line, count=1)
        lines.append(line)
    return "\n".join(lines)


def mac_link(a, out, exe, more):
    """The linker's command on a Mac. With --zig there is no Mac to run it on: the parts of the OpenGL library that the game uses
    are then named in a list made here, so that everything else that is missing shows."""
    if not a.zig:
        info = os.path.join(out, "Info.plist")          # inside the program: it isn't an app of its own
        with open(info, "wb") as f:
            plistlib.dump({"CFBundleIdentifier": "io.github.leonhart11.gauntletdl." + os.path.basename(exe).lower().replace("_", "-"), "CFBundleName": "Gauntlet Dark Legacy",
                           "NSHighResolutionCapable": True}, f)
        return ["clang++", "-target", a.mac + "-apple-macos11", "-o", exe, "-Wl,-map," + exe + ".map"] + \
               ([] if os.path.basename(exe) == "GauntletLauncher" else ["-Wl,-sectcreate,__TEXT,__info_plist," + info]) + more
    names = set()
    for f in glob.glob(os.path.join(out, "obj", "*gfx_gl.c.o")):
        names |= set(re.findall(r"U (_gl[A-Z]\w+)", subprocess.run(["llvm-nm", f], capture_output=True, text=True).stdout))
    folder = os.path.join(out, "stub", "OpenGL.framework")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "OpenGL.tbd"), "w") as f:
        f.write("--- !tapi-tbd\ntbd-version: 4\ntargets: [ %s-macos ]\ninstall-name: '/System/Library/Frameworks/OpenGL.framework/Versions/A/OpenGL'\n"
                "exports:\n  - targets: [ %s-macos ]\n    symbols: [ %s ]\n...\n" % (a.mac, a.mac, ", ".join(sorted(names))))
    return [os.path.join(a.zig, "zig"), "c++", "-target", {"arm64": "aarch64"}.get(a.mac, a.mac) + "-macos.11.0", "-g", "-F", os.path.dirname(folder), "-o", exe] + more


def mac_moved(exe, objs):
    """variables whose neighbours in the finished program aren't those of their object file"""
    def symbols(path):
        text = subprocess.run([shutil.which("llvm-nm") or "nm", "-n", "-m", path], capture_output=True, text=True, check=True).stdout
        return [(int(m[1], 16), m[2], m[3]) for m in re.finditer(r"^([0-9a-f]+) \((__DATA,\w+)\) .*?(\S+)$", text, re.M)]
    where, moved = {}, []
    for at, _, name in symbols(exe):
        where.setdefault(name, []).append(at)
    for obj in objs:
        if "src_code" not in obj and "src_gc" not in obj:
            continue
        rows = symbols(obj)
        for (at, section, name), (nxt, section2, other) in zip(rows, rows[1:]):
            if section == section2 and at != nxt and len(where.get(name, [])) == 1 and len(where.get(other, [])) == 1 and 0 < nxt - at < 4096 and where[other][0] - where[name][0] != nxt - at:
                moved.append("%s: %s, %s: %d apart, now %d" % (os.path.basename(obj), name, other, nxt - at, where[other][0] - where[name][0]))
    return moved


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sysroot", help="an older Linux's headers and libraries, so the program also runs there")
    ap.add_argument("--toolchain", default=os.environ.get("GDL_LLVM_MINGW") if os.name == "nt" else None, help="on Windows: the llvm-mingw folder")
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--clean", action="store_true")
    ap.add_argument("--launcher", action="store_true", help="build the launcher too: build/linux/GauntletLauncher")
    ap.add_argument("--arch", choices=["arm64"], help="on Linux: for ARM processors, into build/linux-arm64 (with unix_sysroot.py <folder> arm64)")
    ap.add_argument("--mac", choices=["arm64", "x86_64"], help="build for macOS 11 or newer, Apple Silicon or Intel")
    ap.add_argument("--sdl", help="SDL2's headers, when they aren't in one of the usual places")
    ap.add_argument("--zig", help="--mac away from a Mac: the folder of the ziglang package")
    ap.add_argument("--find-overruns", action="store_true", help="for looking for mistakes: into build/<name>-overruns, says where the game writes past the end "
                    "of something (AddressSanitizer; start it with ASAN_OPTIONS=halt_on_error=0:detect_leaks=0:handle_segv=0)")
    ap.add_argument("--warn", action="store_true", help="show the compiler's warnings about calls that don't fit")
    a = ap.parse_args()
    if os.name == "nt" and not (a.toolchain and a.sysroot and a.sdl):
        sys.exit("on Windows this needs --toolchain, --sysroot and --sdl")
    if a.toolchain:
        os.environ["PATH"] = os.path.join(os.path.abspath(a.toolchain), "bin") + os.pathsep + os.environ["PATH"]
    name = "mac/" + a.mac if a.mac else "linux-arm64" if a.arch else "linux"
    name += "-overruns" if a.find_overruns else ""
    find = ["-fsanitize=address", "-fsanitize-recover=address"] if a.find_overruns else []
    out = os.path.join(ROOT, "build", *name.split("/"))
    if a.clean:
        shutil.rmtree(out, ignore_errors=True)
    objdir, src_root, inc = (os.path.join(out, d) for d in ("obj", "src", "include"))
    os.makedirs(objdir, exist_ok=True)
    os.makedirs(os.path.join(inc, "assets"), exist_ok=True)
    for asset in ("static_model", "static_anim", "default_font"):        # filled in at the start (unix_setup.c)
        open(os.path.join(inc, "assets", asset + ".inc"), "a").close()
    with open(os.path.join(ROOT, "port", "version.txt")) as f:
        text = '#define GAME_VERSION "%s"\n' % re.sub(r"[^\w.+-]", "", f.read())
    header = os.path.join(inc, "game_version.h")
    if not os.path.exists(header) or open(header).read() != text:
        with open(header, "w") as f:
            f.write(text)
    # SDL2's headers come from this computer, also with --sysroot: the library is only opened when the program runs
    if not os.path.exists(os.path.join(inc, "SDL2", "SDL.h")):
        for folder in ([a.sdl] if a.sdl else []) + ["/usr/include/SDL2", "/usr/local/include/SDL2"] + glob.glob("/usr/include/*-linux-gnu/SDL2"):
            if os.path.isdir(folder):
                shutil.copytree(folder, os.path.join(inc, "SDL2"), dirs_exist_ok=True)
                if a.sdl:
                    break
    marked_copy(src_root)
    root = (["--sysroot=" + a.sysroot] if a.sysroot else []) + (["-target", "aarch64-linux-gnu"] if a.arch else ["-target", "x86_64-linux-gnu"] if a.toolchain else [])
    base, cxx = root + ["-fPIE", "-pthread"], []
    order, link = elf_order, ["-fuse-ld=lld", "-pie"]
    if a.mac:
        order, link = macho_order, []
        root = ["-target", a.mac + "-apple-macos11"]
        if a.zig:
            root += ["-nostdlibinc", "-isystem", os.path.join(a.zig, "lib", "libc", "include", "any-macos-any")]
        base = root
        cxx = ["-nostdinc++", "-isystem", os.path.join(a.zig, "lib", "libcxx", "include"), "-isystem", os.path.join(a.zig, "lib", "libcxxabi", "include"),
               "-D_LIBCPP_HARDENING_MODE_DEFAULT=_LIBCPP_HARDENING_MODE_NONE", "-D_LIBCPP_ABI_VERSION=1", "-D_LIBCPP_ABI_NAMESPACE=__1",
               "-D_LIBCPP_HAS_THREADS=1", "-D_LIBCPP_HAS_MONOTONIC_CLOCK=1", "-D_LIBCPP_HAS_FILESYSTEM=1", "-D_LIBCPP_HAS_VENDOR_AVAILABILITY_ANNOTATIONS=0"] if a.zig else []
    hide = ["-fvisibility=hidden"]       # a game function called like one of a system library must not take its place there
    own = os.path.join(ROOT, UNIX_DIR)
    hide += find
    incs = (["-I" + os.path.join(own, "mac")] if a.mac else []) + ["-I" + os.path.join(own, "include"), "-I" + os.path.join(src_root, "port", "include"), "-I" + inc,
            "-idirafter", os.path.join(src_root, "include")]
    flags = [f for f in build_pc.FLAGS if f not in ("-include", "pc_prelude.h")] + ["-include", "unix_prelude.h", "-include", "pc_prelude.h"]
    if a.warn:
        flags.remove("-w")
        flags += ["-Wno-everything", "-Wdeprecated-non-prototype", "-Wimplicit-function-declaration", "-Wint-to-pointer-cast", "-Wpointer-to-int-cast"]
    defines = build_pc.DEFINES + ["-DPC_PTR8"]
    if a.mac:       # Apple's compiler has two defaults of its own: C variables without a value go to a pool that the linker sorts by
        # name, and strcpy and its like stop the program at the end of a field, where the game goes on into the next one on purpose
        flags += ["-fno-common", "-U_FORTIFY_SOURCE", "-D_FORTIFY_SOURCE=0"]

    def run(cmd, cwd):
        return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)

    def job(src):
        obj = os.path.join(objdir, src.replace("/", "_") + ".o")
        dep = obj[:-2] + ".d"
        mine = src.startswith(UNIX_DIR)
        cwd = ROOT if mine else src_root
        if not needs(os.path.join(cwd, src), obj, dep, cwd):
            return src, obj, None
        if mine:
            r = run(["clang", "-std=gnu11", "-O2", "-g", "-fno-omit-frame-pointer", "-Wall", "-Wno-unused-parameter", "-MMD", "-MF", dep, "-MT", "obj"] + base + hide +
                    ["-I" + os.path.join(own, "include"), "-I" + own, "-I" + inc, "-I" + os.path.join(inc, "SDL2"), "-c", src, "-o", obj], cwd)
            return src, obj, r.stderr if r.returncode or r.stderr else None
        cpp = src.endswith(".cpp") or src in build_pc.CXX_AS_C
        cmd = (["clang++", "-std=gnu++11", "-fno-exceptions", "-fno-rtti"] + (["-x", "c++"] if src.endswith(".c") else []) if cpp else ["clang", "-std=gnu99"])
        ir = obj[:-2] + ".ll"
        if src.startswith("src/"):      # the game's files ask for "pointers of 8 bytes, float results in their own registers" with this name
            cmd = cmd + ["-D_WIN64=1"]
        r = run(cmd + (cxx if cpp else []) + ["-S", "-emit-llvm", "-Xclang", "-disable-llvm-passes", "-fno-discard-value-names", "-MD", "-MF", dep, "-MT", "obj"] +
                base + hide + flags + defines + incs + [src, "-o", ir], cwd)
        if r.returncode:
            return src, obj, r.stderr or "failed"
        if a.warn and r.stderr:
            print(r.stderr)
        with open(ir, encoding="utf-8", newline="") as h:
            text = h.read()
        if src.startswith("src/"):
            text = (order if not find else elf_order)(ptr32.natural_order(text.replace('section "__DATA,.', 'section ".')))
            if find:
                text = apart(text, a.mac)
        with open(ir, "w", encoding="utf-8", newline="") as h:
            h.write(text)
        if a.mac:       # without this line the linker may put every variable elsewhere, also those that must stay neighbours
            asm = obj[:-2] + ".s"
            r = run(["clang", "-S", "-O1", "-w"] + base + find + [ir, "-o", asm], cwd)
            if not r.returncode:
                with open(asm, encoding="latin-1", newline="") as h:
                    text = h.read()
                with open(asm, "w", encoding="latin-1", newline="") as h:
                    h.write(text.replace(".subsections_via_symbols", ""))
                r = run(["clang", "-c", "-w"] + base + [asm, "-o", obj], cwd)
        else:
            r = run(["clang", "-c", "-O1", "-w"] + base + find + [ir, "-o", obj], cwd)
        if not r.returncode:
            os.remove(ir)
        return src, obj, (r.stderr or "failed") if r.returncode else None

    def needs(src, obj, dep, cwd):
        if not os.path.exists(obj) or not os.path.exists(dep):
            return True
        t = os.path.getmtime(obj)
        if max(os.path.getmtime(f) for f in (__file__, build_pc.__file__, ptr32.__file__)) > t:
            return True
        with open(dep) as f:
            text = f.read().replace("\\\n", " ")
        for path in re.split(r"(?<!\\)\s+", text.split(": ", 1)[1].strip()):
            path = os.path.join(cwd, path.replace("\\ ", " "))
            if not os.path.exists(path) or os.path.getmtime(path) > t:
                return True
        return False

    t0 = time.time()
    srcs = build_pc.sources() + sorted(UNIX_DIR + "/" + f for f in os.listdir(own) if f.endswith(".c"))
    with concurrent.futures.ThreadPoolExecutor(a.j) as ex:
        results = list(ex.map(job, srcs))
    failed = [(s, e) for s, _, e in results if e]
    log = open(os.path.join(out, "build.log"), "w")
    for s, e in failed:
        log.write("== %s\n%s\n" % (s, e))
    if failed:
        log.close()
        print("compile failed: %d of %d files (details in build/%s/build.log)" % (len(failed), len(srcs), name))
        for s, e in failed[:8]:
            print("  " + next((l for l in e.splitlines() if "error" in l), e.splitlines()[0])[:200])
        sys.exit(1)
    exe = os.path.join(out, "gauntlet_dl")
    objs = [o for _, o, _ in results]
    if a.mac:       # the first file's constructor comes first on a Mac: the program's own start (win_core.c)
        objs.sort(key=lambda o: "win_core" not in o)
        r = run(mac_link(a, out, exe, find + ["-framework", "OpenGL"] + ([] if a.zig else ["-Wl,-no_order_data"])) + objs, ROOT)
        if r.returncode and not a.zig:          # an option that newer linkers may not know any more
            r = run(mac_link(a, out, exe, find + ["-framework", "OpenGL"]) + objs, ROOT)
        if not r.returncode:
            moved = mac_moved(exe, objs)
            if moved:
                print("The linker moved variables that must stay neighbours: %d, such as\n  %s" % (len(moved), "\n  ".join(moved[:20])))
    else:
        r = run(["clang++", "-fuse-ld=lld", "-pie", "-o", exe] + root + find + ["-pthread"] + objs +
                ["-static-libstdc++", "-static-libgcc", "-lGL", "-ldl", "-lm", "-Wl,--build-id", "-Wl,--error-limit=0", "-Wl,-Map=" + exe + ".map"], ROOT)
    log.write(r.stderr)
    log.close()
    if r.returncode:
        print("link failed (details in build/%s/build.log)" % name)
        print("\n".join(r.stderr.splitlines()[:30]))
        sys.exit(1)
    shutil.copyfile(os.path.join(ROOT, "port", "assets", "prompts.png"), os.path.join(out, "prompts.png"))
    shutil.copyfile(os.path.join(ROOT, "launcher", "fonts", "Inter-Bold.ttf"), os.path.join(out, "Inter-Bold.ttf"))
    print("built build/%s/gauntlet_dl (%d files, %.1f s)" % (name, len(srcs), time.time() - t0))

    if a.launcher:          # the same file is the Mac's (its name is from before)
        lsrc = os.path.join(ROOT, "launcher", "src")
        names = [f for f in sorted(os.listdir(lsrc)) if f.endswith(".c") and f not in ("plat_win32.c", "plat_headless.c")]
        names += [f for f in ("../../port/host/padart.c",) if os.path.exists(os.path.join(lsrc, f))]     # the controller pictures, shared with the game
        with open(os.path.join(ROOT, "port", "version.txt")) as f:
            version = re.sub(r"[^\w.+-]", "", f.read())
        exe = os.path.join(out, "GauntletLauncher")
        cc = ["clang", "-std=gnu11", "-O2", "-g", "-Wall", "-Wno-misleading-indentation", "-Wno-parentheses", "-Wno-unknown-warning-option",
              "-ffile-prefix-map=" + ROOT + os.sep + "=", "-DLAUNCHER_LINUX", '-DLAUNCHER_VERSION="%s"' % version, "-I" + inc, "-I" + os.path.join(inc, "SDL2")] + base
        if a.mac:
            lobjs = [os.path.join(out, "launcher-" + os.path.basename(f) + ".o") for f in names]
            for f, o in zip(names, lobjs):
                r = run(cc + ["-c", os.path.join(lsrc, f), "-o", o], ROOT)
                if r.returncode:
                    break
                sys.stdout.write(r.stderr)
            else:
                r = run(mac_link(a, out, exe, []) + lobjs, ROOT)
        else:
            r = run(cc + link + [os.path.join(lsrc, f) for f in names] + ["-ldl", "-lm", "-Wl,--build-id", "-o", exe], ROOT)
        if r.stderr:
            print(r.stderr[:6000])
        if r.returncode:
            sys.exit(1)
        print("built build/%s/GauntletLauncher" % name)


if __name__ == "__main__":
    main()
