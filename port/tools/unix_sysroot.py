"""Makes the --sysroot folder for build_unix.py: headers and libraries of Ubuntu 20.04, so that the program also runs on
older Linux systems (it then needs glibc 2.27 or newer). Downloads about 12 MB from archive.ubuntu.com and checks every package.
usage: python3 port/tools/unix_sysroot.py <folder> [arm64]   (runs on Linux, needs dpkg-deb)
arm64: the same for Linux on ARM processors, for build_unix.py --arch arm64 (from ports.ubuntu.com)"""
import gzip
import hashlib
import os
import re
import shutil
import subprocess
import sys
import urllib.request

SITE = "https://archive.ubuntu.com/ubuntu/"
WANTED = """libc6 libc6-dev linux-libc-dev libgcc-9-dev libstdc++-9-dev libstdc++6 libgcc-s1 libgl1 libgl-dev libglx-dev libglvnd0
libglx0 libopengl0 libopengl-dev libglvnd-dev libx11-6 libx11-dev x11proto-dev""".split()


def get(path):
    for site in (SITE, SITE.replace("https", "http")):      # every package is checked against the index below
        try:
            with urllib.request.urlopen(site + path) as r:
                return r.read()
        except OSError as e:
            error = e
    sys.exit("%s: %s" % (path, error))


def main():
    global SITE
    arch, cpu = "amd64", "x86_64"
    if len(sys.argv) == 3 and sys.argv[2] == "arm64":
        arch, cpu, SITE = "arm64", "aarch64", "https://ports.ubuntu.com/ubuntu-ports/"
        WANTED.extend("libxcb1 libxau6 libxdmcp6 libbsd0".split())      # programs also run with it (check.py --arm)
    elif len(sys.argv) != 2:
        sys.exit(__doc__)
    root = os.path.abspath(sys.argv[1])
    if os.path.exists(root):
        sys.exit(root + " is there already")
    os.makedirs(root)
    found = {}
    for part in ("focal", "focal-updates"):
        for package in gzip.decompress(get("dists/%s/main/binary-%s/Packages.gz" % (part, arch))).decode().split("\n\n"):
            field = dict(re.findall(r"^(Package|Filename|SHA256): (\S+)", package, re.M))
            if field.get("Package") in WANTED:
                found[field["Package"]] = field
    missing = set(WANTED) - set(found)
    if missing:
        sys.exit("not found: " + ", ".join(sorted(missing)))
    for field in found.values():
        data = get(field["Filename"])
        if hashlib.sha256(data).hexdigest() != field["SHA256"]:
            sys.exit("damaged download: " + field["Filename"])
        deb = os.path.join(root, "package.deb")
        with open(deb, "wb") as f:
            f.write(data)
        subprocess.run(["dpkg-deb", "-x", deb, root], check=True, stderr=subprocess.DEVNULL)
        os.remove(deb)
    if not os.path.exists(os.path.join(root, "lib")):
        os.symlink("usr/lib", os.path.join(root, "lib"))
    # links to /lib/... would lead to this computer's own libraries: the real file of the folder takes their place
    for folder in ("lib/%s-linux-gnu" % cpu, "lib64", "usr/lib/%s-linux-gnu" % cpu):
        folder = os.path.join(root, folder)
        if not os.path.isdir(folder):
            continue
        for name in os.listdir(folder):
            path, target = os.path.join(folder, name), None
            if os.path.islink(path):
                target = os.readlink(path)
            elif os.path.isfile(path) and os.path.getsize(path) < 200:      # some unpackers leave the link's text
                with open(path, "rb") as f:
                    target = f.read().decode("latin-1").strip("\0\n ")
            if not target or not target.startswith("/lib"):
                continue
            real = os.path.realpath(root + target)
            if real.startswith(root + os.sep) and os.path.isfile(real) and real != os.path.realpath(path):
                os.remove(path)
                shutil.copy(real, path)
    print("made", root)


if __name__ == "__main__":
    main()
