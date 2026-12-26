"""Pack the Mac version, for Apple Silicon and Intel in one, into dist/. Runs on a Mac (GitHub's: .github/workflows/mac.yml):

  GauntletDL-Native-v<version>-macos.zip      Gauntlet Dark Legacy.app (the launcher, the game program its setup puts in place,
                                              and SDL2) and README.txt

The program holds nothing of the disc (build_unix.py, unix_setup.c). The app has no paid Apple signature, only an "ad-hoc" one,
so a Mac asks before it opens it the first time; README-MAC.txt says how. SDL2 is the project's own file, checked and unchanged.

usage: python3 port/tools/package_mac.py --sdl-dmg SDL2-2.32.10.dmg [--no-build] [--out DIR] [--name-end=-test1]
       python3 port/tools/package_mac.py --sdl-dmg SDL2-2.32.10.dmg --headers DIR      only SDL2's headers, for --sdl"""
import argparse, hashlib, os, plistlib, re, shutil, struct, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SDL_DMG = "4a7ac31640d70214e848f994be8a12849c0f97918a7e6c2e27a40036166d1a7f"        # SDL2-2.32.10.dmg of github.com/libsdl-org/SDL
APP = "Gauntlet Dark Legacy.app"
ARCHS = ("arm64", "x86_64")


def run(*cmd):
    subprocess.run(cmd, check=True)


def sdl(dmg, to):
    """the framework out of the disk image"""
    with open(dmg, "rb") as f:
        if hashlib.sha256(f.read()).hexdigest() != SDL_DMG:
            sys.exit(dmg + " is not the file it should be")
    mount = tempfile.mkdtemp()
    run("hdiutil", "attach", "-quiet", "-nobrowse", "-readonly", "-mountpoint", mount, dmg)
    try:
        run("ditto", os.path.join(mount, "SDL2.framework"), to)
    finally:
        run("hdiutil", "detach", "-quiet", mount)


def icon():
    """the launcher's pictures as a Mac keeps them: the PNG ones, as they are"""
    with open(os.path.join(ROOT, "launcher", "src", "gauntlet.ico"), "rb") as f:
        d = f.read()
    kinds, parts = {16: b"icp4", 32: b"icp5", 64: b"icp6", 128: b"ic07", 256: b"ic08", 512: b"ic09"}, b""
    largest = b""
    for i in range(struct.unpack("<H", d[4:6])[0]):
        size, at = struct.unpack("<II", d[6 + 16 * i + 8:6 + 16 * i + 16])
        png = d[at:at + size]
        if png[:4] == b"\x89PNG":
            width = struct.unpack(">I", png[16:20])[0]
            largest = max(largest, png, key=len)
            if width in kinds:
                parts += kinds[width] + struct.pack(">I", size + 8) + png
    return largest, b"icns" + struct.pack(">I", len(parts) + 8) + parts


def text(*path):        # LF, however git has it here
    with open(os.path.join(ROOT, *path), "rb") as f:
        return f.read().replace(b"\r\n", b"\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sdl-dmg", required=True)
    ap.add_argument("--headers")
    ap.add_argument("--out", default=os.path.join(ROOT, "dist"))
    ap.add_argument("--name-end", default="", help="for test packages")
    ap.add_argument("--no-build", action="store_true", help="build/mac/arm64 and build/mac/x86_64 are there already, with their launchers")
    a = ap.parse_args()
    if sys.platform != "darwin":
        sys.exit("This needs a Mac")
    work = tempfile.mkdtemp()
    framework = os.path.join(work, "SDL2.framework")
    sdl(a.sdl_dmg, framework)
    headers = os.path.join(framework, "Versions", "A", "Headers")
    if a.headers:
        shutil.copytree(headers, a.headers, dirs_exist_ok=True)
        return
    if not a.no_build:
        for arch in ARCHS:
            run(sys.executable, os.path.join(ROOT, "port", "build_unix.py"), "--mac", arch, "--launcher", "--sdl", headers)

    version = text("port", "version.txt").strip().decode()
    folder = "GauntletDL-Native-v%s-macos%s" % (version, a.name_end)
    archive = os.path.join(a.out, folder + ".zip")
    if os.path.exists(archive):
        sys.exit(archive + " already exists. Delete or rename it, or change port/version.txt.")
    stage = os.path.join(work, folder)
    app = os.path.join(stage, APP)
    res = os.path.join(app, "Contents", "Resources")
    for d in ("fonts", os.path.join("program", "lib")):
        os.makedirs(os.path.join(res, d))
    os.makedirs(os.path.join(app, "Contents", "MacOS"))
    os.makedirs(a.out, exist_ok=True)

    launcher, game = os.path.join(app, "Contents", "MacOS", "GauntletLauncher"), os.path.join(res, "program", "gauntlet_dl")
    for name, to in (("GauntletLauncher", launcher), ("gauntlet_dl", game)):
        run("lipo", "-create", "-output", to, *[os.path.join(ROOT, "build", "mac", arch, name) for arch in ARCHS])
        run("strip", "-S", to)          # function names stay: a crash report is of use then
    library = os.path.join(res, "program", "lib", "libSDL2-2.0.0.dylib")
    shutil.copyfile(os.path.join(framework, "Versions", "A", "SDL2"), library)

    def put(path, data):
        with open(path, "wb") as f:
            f.write(data)
    for f in sorted(os.listdir(os.path.join(ROOT, "launcher", "fonts"))):
        shutil.copyfile(os.path.join(ROOT, "launcher", "fonts", f), os.path.join(res, "fonts", f))
    shutil.copyfile(os.path.join(ROOT, "port", "assets", "prompts.png"), os.path.join(res, "program", "prompts.png"))
    shutil.copyfile(os.path.join(ROOT, "launcher", "fonts", "Inter-Bold.ttf"), os.path.join(res, "program", "Inter-Bold.ttf"))
    put(os.path.join(res, "program", "version.txt"), version.encode())
    png, icns = icon()
    put(os.path.join(res, "fonts", "icon.png"), png)
    put(os.path.join(res, "gauntlet.icns"), icns)
    put(os.path.join(stage, "README.txt"), text("port", "release", "README-MAC.txt"))
    reading = "Your disc image is read from there, once, to copy the game's files."
    numbers = re.match(r"[\d.]+", version).group(0)
    with open(os.path.join(app, "Contents", "Info.plist"), "wb") as f:
        plistlib.dump({
            "CFBundleIdentifier": "io.github.leonhart11.gauntletdl", "CFBundleName": "Gauntlet Dark Legacy", "CFBundleDisplayName": "Gauntlet Dark Legacy",
            "CFBundleExecutable": "GauntletLauncher", "CFBundleIconFile": "gauntlet", "CFBundlePackageType": "APPL", "CFBundleInfoDictionaryVersion": "6.0",
            "CFBundleShortVersionString": numbers, "CFBundleVersion": numbers, "LSMinimumSystemVersion": "11.0", "LSApplicationCategoryType": "public.app-category.games",
            "NSHighResolutionCapable": True, "NSSupportsAutomaticGraphicsSwitching": True,
            "NSDownloadsFolderUsageDescription": reading, "NSDesktopFolderUsageDescription": reading, "NSDocumentsFolderUsageDescription": reading,
            "NSRemovableVolumesUsageDescription": reading, "NSNetworkVolumesUsageDescription": reading}, f)
    run("xattr", "-cr", app)
    for f in (library, game, app):      # from the inside out
        run("codesign", "--force", "--sign", "-", f)
    run("codesign", "--verify", "--deep", "--strict", app)
    for f in (library, game, launcher):
        run("lipo", f, "-verify_arch", *ARCHS)
    run("ditto", "-c", "-k", "--norsrc", "--keepParent", stage, archive)
    shutil.rmtree(work)
    print("%s  %d bytes" % (archive, os.path.getsize(archive)))


if __name__ == "__main__":
    main()
