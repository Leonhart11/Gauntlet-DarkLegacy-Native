"""Gauntlet Dark Legacy, native Linux version: updates this release's own files from the project's GitHub releases.

The launcher runs it, then restarts and lets the setup put the new game program into the game folder. The same steps and rules
as update.ps1 on Windows; keep the two alike.
  --check     prints "new: <version>" or "none"
  --install   downloads the newest release, checks it, and swaps it in. The old files stay in update/old until the next update.
  --recover   takes back a swap that was cut off (a crash, a power cut); the launcher runs it at its start when it is needed
Only the files and folders that are part of a release are replaced: not the game folder (saves, .ini files, the disc's files)
and not the launcher's gldata folder. Nothing about this computer or its user is sent.
Progress lines are "[ 42%] text", problems "error: text"."""
import argparse, hashlib, json, os, re, shutil, sys, tarfile, urllib.request

# The repository by its number (it stays the same when the project is renamed), then by name.
FEEDS = ("https://api.github.com/repositories/1505071794/releases?per_page=30",
         "https://api.github.com/repos/Leonhart11/Gauntlet-DarkLegacy-Native/releases?per_page=30")
FROM = "https://github.com/"                                            # downloads must come from here
KEEP = ("gldata", "update", "GauntletDL-Native", "game", "save", "setup-files")   # never part of a release
VERSION = "program/version.txt"
NEEDED = ("GauntletLauncher", "fonts", "setup/update.py", "program/gauntlet_dl", "program/prompts.png", VERSION)


class Failed(Exception):
    pass


def pct(p, text):
    print("[%3d%%] %s" % (p, text), flush=True)


def rank(v):
    """"1.2.3-beta4" as something that sorts; a finished version comes after its betas, a "-test" copy just before its own version; None for anything else"""
    m = re.fullmatch(r"(\d{1,4})\.(\d{1,4})\.(\d{1,4})(?:-beta(\d{1,4}))?(-test)?", v)
    return m and tuple(int(x) if x is not None else 9999 for x in m.groups()[:4]) + (0 if m[5] else 1,)


def get(url, timeout=30):
    return urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "GauntletLauncher"}), timeout=timeout)


def read(path):
    with open(path, encoding="utf-8-sig") as f:
        return f.read()


class Swap:
    def __init__(self, root):
        self.root, self.up = root, os.path.join(root, "update")
        self.new, self.old = os.path.join(self.up, "new"), os.path.join(self.up, "old")
        self.journal = os.path.join(self.up, "swap.txt")    # there while files are being swapped: "1 name" (replaced) or "0 name" (added)

    def undo(self):
        """Puts every old file back. Safe to repeat: what is still in new/ was not swapped in. True when the old version is whole
        again (or the new one already was)."""
        if os.path.isdir(self.new) and os.listdir(self.new):
            ok = True
            for line in reversed(read(self.journal).splitlines()):
                had, name = line[:1] == "1", line[2:]
                here, new, old = (os.path.join(d, name) for d in (self.root, self.new, self.old))
                try:
                    if os.path.lexists(here) and not os.path.lexists(new):
                        os.rename(here, new)
                    if had and os.path.lexists(old):
                        os.rename(old, here)
                except OSError:
                    ok = False
            if not ok:
                return False
        os.remove(self.journal)
        return True

    def run(self, names):
        text = "".join("%d %s\n" % (os.path.lexists(os.path.join(self.root, n)), n) for n in names)
        with open(self.journal, "w", encoding="utf-8") as f:
            f.write(text)
            f.flush()
            os.fsync(f.fileno())
        try:
            for n in names:
                here = os.path.join(self.root, n)
                if os.path.lexists(here):
                    os.rename(here, os.path.join(self.old, n))
                os.rename(os.path.join(self.new, n), here)
        except OSError as e:
            if self.undo():
                raise Failed("The old version was kept, because a file could not be replaced: %s" % e)
            raise Failed("A file could not be replaced: %s. Close the launcher and start it again to get the old version back." % e)
        os.remove(self.journal)


def newest(mine):
    """the highest version, not GitHub's "latest": that one skips pre-releases. A finished version is not moved to a beta."""
    for feed in FEEDS:
        try:
            with get(feed) as r:
                releases = json.load(r)
            break
        except (OSError, ValueError):
            pass
    else:
        raise Failed("Couldn't reach GitHub to look for updates. Check the internet connection and try again later.")
    best, best_rank = None, rank(mine)
    for r in releases:
        v = re.sub("^v", "", r.get("tag_name") or "")
        k = rank(v)
        if r.get("draft") or not k or ("-" not in mine and (r.get("prerelease") or "-" in v)):
            continue
        for a in r.get("assets", []):
            if a["name"] == "GauntletDL-Native-v%s-linux-x64.tar.gz" % v and a["state"] == "uploaded" and (not best_rank or k > best_rank):
                best, best_rank = (v, a), k
    return best


def unpack(archive, to):
    """Folders and plain files only, and none outside `to`."""
    with tarfile.open(archive, "r:gz") as t:
        for m in t.getmembers():
            parts = m.name.split("/")
            if m.name.startswith("/") or ".." in parts or not (m.isdir() or m.isfile()):
                raise Failed("The new version holds something it should not (%s). Nothing was changed." % m.name)
            path = os.path.join(to, *parts)
            if m.isdir():
                os.makedirs(path, exist_ok=True)
                continue
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with t.extractfile(m) as f, open(path, "wb") as o:
                shutil.copyfileobj(f, o)
            os.chmod(path, 0o755 if m.mode & 0o100 else 0o644)


def install(root, swap, version, asset):
    url, digest = asset["browser_download_url"], re.fullmatch("sha256:([0-9a-f]{64})", asset.get("digest") or "")
    if not url.startswith(FROM):
        raise Failed("The download is not on GitHub.")
    if not digest:
        raise Failed("GitHub gave no checksum for the download. Download the new version by hand.")
    shutil.rmtree(swap.up, ignore_errors=True)
    os.makedirs(os.path.join(swap.up, "unpacked"))
    os.makedirs(swap.old)
    pct(10, "Downloading version %s (%.1f MB)" % (version, asset["size"] / 1e6))
    archive, sha = os.path.join(swap.up, "release.tar.gz"), hashlib.sha256()
    try:
        with get(url) as r, open(archive, "wb") as f:
            while True:
                b = r.read(1 << 16)
                if not b:
                    break
                sha.update(b)
                f.write(b)
    except OSError:
        raise Failed("The download failed. Nothing was changed. Check the internet connection and try again.")
    if sha.hexdigest() != digest.group(1):
        raise Failed("The download is damaged. Nothing was changed. Try again.")
    pct(50, "Unpacking")
    unpack(archive, os.path.join(swap.up, "unpacked"))
    src = os.path.join(swap.up, "unpacked", "GauntletDL-Native-v%s-linux-x64" % version)
    if not all(os.path.exists(os.path.join(src, n)) for n in NEEDED):
        raise Failed("The new version is incomplete. Nothing was changed.")
    if read(os.path.join(src, VERSION)).strip() != version:
        raise Failed("The new version is mislabeled. Nothing was changed.")
    # the launcher comes last, so a swap that is cut off leaves the old one, which takes it back
    names = sorted(os.listdir(src), key=lambda n: (n == "GauntletLauncher", n))
    for n in names:
        if n in KEEP:
            raise Failed("The new version holds a folder it should not (%s). Nothing was changed." % n)
        for base, dirs, files in os.walk(os.path.join(root, n)):
            if "save" in dirs or any(f.lower().endswith((".iso", ".gcm", ".ciso")) for f in files):
                raise Failed("Your game or disc is inside the launcher's own folder %s, which an update replaces. Move it out first. Nothing was changed." % n)
    pct(80, "Replacing the old files")
    os.rename(src, swap.new)
    shutil.copyfile(os.path.abspath(__file__), os.path.join(swap.up, "update.py"))      # for --recover: setup/ is one of the folders swapped
    swap.run(names)
    os.remove(archive)
    shutil.rmtree(os.path.join(swap.up, "unpacked"), ignore_errors=True)
    shutil.rmtree(swap.new, ignore_errors=True)
    pct(100, "Updated to " + version)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    for name in ("check", "install", "recover"):
        ap.add_argument("--" + name, "-" + name.capitalize(), action="store_true")      # the launcher asks as it asks update.ps1
    a = ap.parse_args()
    root = os.path.abspath(a.root)
    swap = Swap(root)
    if os.path.exists(swap.journal) and (a.recover or a.install) and not swap.undo():
        raise Failed("An update was cut off and could not be taken back yet. Close other programs that use this folder and start the launcher again.")
    if a.recover:
        return
    if not os.path.exists(os.path.join(root, VERSION)) or os.path.exists(os.path.join(root, ".git")):
        raise Failed("This launcher is not in an unpacked release, so it cannot update itself.")
    best = newest(read(os.path.join(root, VERSION)).strip())
    if not best:
        print("none")
    elif not a.install:
        print("new: " + best[0])
    else:
        install(root, swap, *best)


if __name__ == "__main__":
    try:
        main()
    except Failed as e:
        print("error: %s" % e)
        sys.exit(1)
    except Exception as e:
        print("error: %s" % e)
        sys.exit(1)
