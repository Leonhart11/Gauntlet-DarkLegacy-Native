"""Pack the native Linux version, with and without the launcher, into dist/:

  GauntletDL-Native-v<version>-linux-x64.tar.gz            the launcher, and the game program its setup puts in place
  GauntletDL-Native-v<version>-linux-x64-no-launcher.tar.gz   only the game program, as for a Steam Deck

The program holds nothing of the disc (build_unix.py, unix_setup.c), so unlike GauntletDL.exe it can be in a release. The first
name is the one the launcher's update looks for (launcher/setup/update.py): never rename or repack a published file.

usage: python3 port/tools/package_linux.py --sysroot <folder made by unix_sysroot.py> [--out DIR] [--name-end=-test1]
       on Windows also --toolchain <llvm-mingw folder> --sdl <SDL2's headers>"""
import argparse, io, os, re, shutil, struct, subprocess, sys, tarfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def icon():
    """the largest picture of the launcher's icon, a PNG as it is"""
    with open(os.path.join(ROOT, "launcher", "src", "gauntlet.ico"), "rb") as f:
        d = f.read()
    n = struct.unpack("<H", d[4:6])[0]
    size, at = max(struct.unpack("<II", d[6 + 16 * i + 8:6 + 16 * i + 16]) for i in range(n) if d[struct.unpack("<I", d[6 + 16 * i + 12:6 + 16 * i + 16])[0]:][:4] == b"\x89PNG")
    return d[at:at + size]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sysroot", required=True)
    ap.add_argument("--toolchain", help="on Windows: the llvm-mingw folder")
    ap.add_argument("--sdl", help="SDL2's headers, when they aren't in one of the usual places")
    ap.add_argument("-j", type=int)
    ap.add_argument("--out", default=os.path.join(ROOT, "dist"))
    ap.add_argument("--name-end", default="", help="for test packages")
    ap.add_argument("--no-build", action="store_true")
    a = ap.parse_args()
    if not a.no_build:
        subprocess.run([sys.executable, os.path.join(ROOT, "port", "build_unix.py"), "--sysroot", a.sysroot, "--launcher"] +
                       [x for n in ("toolchain", "sdl", "j") if getattr(a, n) for x in (("-" if n == "j" else "--") + n, str(getattr(a, n)))], check=True)
    strip = os.path.join(a.toolchain, "bin", "llvm-strip") if a.toolchain else "strip"
    build = os.path.join(ROOT, "build", "linux")
    stage = os.path.join(build, "package")
    shutil.rmtree(stage, ignore_errors=True)
    os.makedirs(stage)
    os.makedirs(a.out, exist_ok=True)
    programs = {}
    for name in ("gauntlet_dl", "GauntletLauncher"):
        to = os.path.join(stage, name)
        subprocess.run([strip, "-o", to, os.path.join(build, name)], check=True)
        with open(to, "rb") as f:
            programs[name] = f.read()
        if any(p.encode() in programs[name] for p in (ROOT, os.path.expanduser("~"))):
            sys.exit("%s names a folder of this computer" % name)
        old = max(tuple(int(x) for x in v.split(".")) for v in re.findall(r"\0GLIBC_(\d[\d.]*)(?=\0)", programs[name].decode("latin-1")))
        if old > (2, 31):
            sys.exit("%s needs glibc %s: build it with --sysroot" % (name, ".".join(map(str, old))))

    def text(*path):        # LF, however git has it here
        with open(os.path.join(ROOT, *path), "rb") as f:
            return f.read().replace(b"\r\n", b"\n")

    def raw(*path):
        with open(os.path.join(ROOT, *path), "rb") as f:
            return f.read()

    version = text("port", "version.txt").strip().decode()
    base = "GauntletDL-Native-v%s-linux-x64" % version
    game = {"gauntlet_dl": programs["gauntlet_dl"], "prompts.png": raw("port", "assets", "prompts.png"), "Inter-Bold.ttf": raw("launcher", "fonts", "Inter-Bold.ttf")}
    alone = dict(game)
    alone["Inter-LICENSE.txt"] = text("launcher", "fonts", "Inter-LICENSE.txt")
    alone["README.txt"] = text("port", "release", "README-LINUX.txt")
    full = {"program/" + n: d for n, d in game.items()}
    full["program/version.txt"] = version.encode()
    full["GauntletLauncher"] = programs["GauntletLauncher"]
    full["setup/update.py"] = text("launcher", "setup", "update.py")
    for f in sorted(os.listdir(os.path.join(ROOT, "launcher", "fonts"))):
        full["fonts/" + f] = raw("launcher", "fonts", f) if f.endswith(".ttf") else text("launcher", "fonts", f)
    full["fonts/icon.png"] = icon()
    full["README.txt"] = text("port", "release", "README-LINUX-LAUNCHER.txt")
    for files, end in ((full, ""), (alone, "-no-launcher")):
        folder = base + end + a.name_end
        path = os.path.join(a.out, folder + ".tar.gz")
        if os.path.exists(path):
            sys.exit(path + " already exists. Delete or rename it, or change port/version.txt.")
        with tarfile.open(path, "w:gz") as t:
            for name in sorted(files):
                i = tarfile.TarInfo(folder + "/" + name)
                i.size, i.mtime = len(files[name]), int(os.path.getmtime(os.path.join(build, "gauntlet_dl")))
                i.mode = 0o755 if files[name][:4] == b"\x7fELF" else 0o644
                t.addfile(i, io.BytesIO(files[name]))
        print("%s  %d bytes" % (path, os.path.getsize(path)))
    shutil.rmtree(stage)


if __name__ == "__main__":
    main()
