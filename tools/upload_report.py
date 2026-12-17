#!/usr/bin/env python3

###
# Uploads the objdiff progress report of the current commit to ByteMatch
# (https://bytematch.dev/TechLovin/gauntlet-dark-legacy-gune5d). CI cannot build
# the report, since the build needs the original main.dol, so it is sent from here.
#
# Usage:
#   BYTEMATCH_TOKEN=bm_... python3 tools/upload_report.py
#
# The token is the project's upload token from https://bytematch.dev (manage page).
# Builds build/GUNE5D/report.json with ninja first. Refuses to upload a dirty tree
# or a commit that is not on origin/main, so every report matches pushed source.
###

import argparse
import gzip
import json
import os
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request

script_dir = os.path.dirname(os.path.realpath(__file__))
root_dir = os.path.abspath(os.path.join(script_dir, ".."))

PROJECT = "TechLovin/gauntlet-dark-legacy-gune5d"
SITE = "https://bytematch.dev"


def git(*args: str) -> str:
    return subprocess.check_output(["git", *args], cwd=root_dir, text=True).strip()


def main() -> int:
    parser = argparse.ArgumentParser(description="Upload the progress report to ByteMatch.")
    parser.add_argument("--version", default="GUNE5D", help="game version (default: %(default)s)")
    parser.add_argument("--remote-branch", default="origin/main", help="branch the commit must be on (default: %(default)s)")
    parser.add_argument("--no-build", action="store_true", help="upload the existing report without running ninja")
    parser.add_argument("--dry-run", action="store_true", help="do every check, but don't upload")
    args = parser.parse_args()

    token = os.environ.get("BYTEMATCH_TOKEN")
    if not token and not args.dry_run:
        sys.exit("Set BYTEMATCH_TOKEN to the project's upload token.")

    if git("status", "--porcelain", "--untracked-files=no"):
        sys.exit("The working tree has changes: commit them, so the report matches a commit.")
    commit = git("rev-parse", "HEAD")
    subprocess.run(["git", "fetch", "--quiet", *args.remote_branch.split("/", 1)], cwd=root_dir, check=True)
    if subprocess.run(["git", "merge-base", "--is-ancestor", commit, args.remote_branch], cwd=root_dir).returncode:
        sys.exit(f"{commit[:9]} is not on {args.remote_branch}: push it first.")

    report_path = os.path.join("build", args.version, "report.json")
    if not args.no_build:
        # Builds and verifies main.dol too; a failed build stops here.
        subprocess.run(["ninja", report_path], cwd=root_dir, check=True)
    with open(os.path.join(root_dir, report_path), "rb") as f:
        data = f.read()
    measures = json.loads(data).get("measures", {})

    query = urllib.parse.urlencode(
        {
            "version": args.version,
            "commit": commit,
            "commit_message": git("log", "-1", "--format=%s"),
            "commit_timestamp": git("log", "-1", "--format=%cI"),
        }
    )
    url = f"{SITE}/api/v1/projects/{PROJECT}/reports?{query}"
    print(
        f"{commit[:9]} {args.version}: code {measures.get('matched_code_percent', 0):.2f}%, "
        f"data {measures.get('matched_data_percent', 0):.2f}% matched"
    )
    if args.dry_run:
        print(f"Dry run, not uploading to {url.split('?')[0]}")
        return 0

    request = urllib.request.Request(
        url,
        data=gzip.compress(data),
        method="POST",
        headers={
            "Authorization": f"Bearer {token}",
            "Content-Type": "application/json",
            "Content-Encoding": "gzip",
        },
    )
    try:
        with urllib.request.urlopen(request, timeout=300) as response:
            print(response.read().decode())
    except urllib.error.HTTPError as e:
        sys.exit(f"Upload failed: HTTP {e.code}: {e.read().decode(errors='replace')}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
