#!/usr/bin/env python3

###
# Generates build files for the project.
# This file also includes the project configuration,
# such as compiler flags and the object matching status.
#
# Usage:
#   python3 configure.py
#   ninja
#
# Append --help to see available options.
###

import argparse
import sys
from pathlib import Path
from typing import Any, Dict, List

from tools.project import (
    Object,
    ProgressCategory,
    ProjectConfig,
    calculate_progress,
    generate_build,
    is_windows,
)

# Game versions
DEFAULT_VERSION = 0
VERSIONS = [
    "GUNE5D",  # 0
]

parser = argparse.ArgumentParser()
parser.add_argument(
    "mode",
    choices=["configure", "progress"],
    default="configure",
    help="script mode (default: configure)",
    nargs="?",
)
parser.add_argument(
    "-v",
    "--version",
    choices=VERSIONS,
    type=str.upper,
    default=VERSIONS[DEFAULT_VERSION],
    help="version to build",
)
parser.add_argument(
    "--build-dir",
    metavar="DIR",
    type=Path,
    default=Path("build"),
    help="base build directory (default: build)",
)
parser.add_argument(
    "--binutils",
    metavar="BINARY",
    type=Path,
    help="path to binutils (optional)",
)
parser.add_argument(
    "--compilers",
    metavar="DIR",
    type=Path,
    help="path to compilers (optional)",
)
parser.add_argument(
    "--map",
    action="store_true",
    help="generate map file(s)",
)
parser.add_argument(
    "--debug",
    action="store_true",
    help="build with debug info (non-matching)",
)
if not is_windows():
    parser.add_argument(
        "--wrapper",
        metavar="BINARY",
        type=Path,
        help="path to wibo or wine (optional)",
    )
parser.add_argument(
    "--dtk",
    metavar="BINARY | DIR",
    type=Path,
    help="path to decomp-toolkit binary or source (optional)",
)
parser.add_argument(
    "--objdiff",
    metavar="BINARY | DIR",
    type=Path,
    help="path to objdiff-cli binary or source (optional)",
)
parser.add_argument(
    "--sjiswrap",
    metavar="EXE",
    type=Path,
    help="path to sjiswrap.exe (optional)",
)
parser.add_argument(
    "--ninja",
    metavar="BINARY",
    type=Path,
    help="path to ninja binary (optional)",
)
parser.add_argument(
    "--verbose",
    action="store_true",
    help="print verbose output",
)
parser.add_argument(
    "--non-matching",
    dest="non_matching",
    action="store_true",
    help="builds equivalent (but non-matching) or modded objects",
)
parser.add_argument(
    "--warn",
    dest="warn",
    type=str,
    choices=["all", "off", "error"],
    help="how to handle warnings",
)
parser.add_argument(
    "--no-progress",
    dest="progress",
    action="store_false",
    help="disable progress calculation",
)
args = parser.parse_args()

config = ProjectConfig()
config.version = str(args.version)
version_num = VERSIONS.index(config.version)

# Apply arguments
config.build_dir = args.build_dir
config.dtk_path = args.dtk
config.objdiff_path = args.objdiff
config.binutils_path = args.binutils
config.compilers_path = args.compilers
config.generate_map = args.map
config.non_matching = args.non_matching
config.sjiswrap_path = args.sjiswrap
config.ninja_path = args.ninja
config.progress = args.progress
if not is_windows():
    config.wrapper = args.wrapper
# Don't build asm unless we're --non-matching
if not config.non_matching:
    config.asm_dir = None

# Tool versions
config.binutils_tag = "2.42-2"
config.compilers_tag = "20251118"
config.dtk_tag = "v1.8.3"
config.objdiff_tag = "v3.6.1"
config.sjiswrap_tag = "v1.2.2"
config.wibo_tag = "1.0.3"

# Project
config.config_path = Path("config") / config.version / "config.yml"
config.check_sha_path = Path("config") / config.version / "build.sha1"
config.asflags = [
    "-mgekko",
    "--strip-local-absolute",
    "-I include",
    f"-I build/{config.version}/include",
    f"--defsym BUILD_VERSION={version_num}",
]
config.ldflags = [
    "-fp hardware",
    "-nodefaults",
]
if args.debug:
    config.ldflags.append("-g")  # Or -gdwarf-2 for Wii linkers
if args.map:
    config.ldflags.append("-mapunused")
    # config.ldflags.append("-listclosure") # For Wii linkers

# Use for any additional files that should cause a re-configure when modified
config.reconfig_deps = []

# Optional numeric ID for decomp.me preset
# Can be overridden in libraries or objects
config.scratch_preset_id = None

# Base flags, common to most GC/Wii games.
# Generally leave untouched, with overrides added below.
cflags_base = [
    "-nodefaults",
    "-proc gekko",
    "-align powerpc",
    "-enum int",
    "-fp hardware",
    "-Cpp_exceptions off",
    "-O4,p",
    "-inline auto",
    '-pragma "cats off"',
    '-pragma "warn_notinlined off"',
    "-maxerrors 1",
    "-nosyspath",
    "-RTTI off",
    "-fp_contract on",
    "-str reuse",
    "-multibyte",  # For Wii compilers, replace with `-enc SJIS`
    "-i include",
    f"-i build/{config.version}/include",
    f"-DBUILD_VERSION={version_num}",
    f"-DVERSION_{config.version}",
]

# Debug flags
if args.debug:
    # Or -sym dwarf-2 for Wii compilers
    cflags_base.extend(["-sym on", "-DDEBUG=1"])
else:
    cflags_base.append("-DNDEBUG=1")

# Warning flags
if args.warn == "all":
    cflags_base.append("-W all")
elif args.warn == "off":
    cflags_base.append("-W off")
elif args.warn == "error":
    cflags_base.append("-W error")

# Metrowerks library flags
cflags_runtime = [
    *cflags_base,
    "-use_lmw_stmw on",
    "-str reuse,pool,readonly",
    "-gccinc",
    "-common off",
    "-inline auto",
]

# MetroTRK flags (TRK_MINNOW_DOLPHIN): no auto-inlining, built with GC/1.1p1
cflags_trk = [
    *[f for f in cflags_base if f != "-inline auto"],
    "-use_lmw_stmw on",
    "-rostr",
    "-common off",
    "-char signed",
    "-pool off",
    "-sdata 0",
    "-sdata2 0",
]

# Dolphin SI/EXI flags
cflags_inline1 = [
    "-inline auto,level=1" if flag == "-inline auto" else flag for flag in cflags_base
]

# Metrowerks runtime as the SDK built it (no -gccinc: GC/1.2.5 rejects it)
cflags_msl = [
    *cflags_base,
    "-use_lmw_stmw on",
    "-str reuse,pool,readonly",
    "-common off",
    "-inline auto",
]

# Runtime C++ exception support (ExceptionPPC.cpp)
cflags_msl_cpp = [
    *cflags_msl,
    "-Cpp_exceptions on",
    "-RTTI on",
    "-str reuse,nopool",
]

# Game library code built like the Dolphin demo libraries: -O4 without ,p, C++ exceptions on
cflags_demo = [
    *[("-O4" if flag == "-O4,p" else flag) for flag in cflags_base],
    "-Cpp_exceptions on",
    "-str reuse,readonly",
]

# Enemy's recovered logic10_attacking -> get_face_ang chain is expanded at
# both retail call sites. Default auto leaves two calls; level=2 restores those
# expansions. This is stock MWCC inlining.
cflags_enemy = [
    "-inline auto,level=2" if flag == "-inline auto" else flag
    for flag in cflags_demo
]

# REL flags
cflags_rel = [
    *cflags_base,
    "-sdata 0",
    "-sdata2 0",
]

config.linker_version = "GC/1.2.5"
config.shift_jis = False


# Helper function for Dolphin libraries
def DolphinLib(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
    return {
        "lib": lib_name,
        "mw_version": "GC/1.2.5n",
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": objects,
    }


# Helper function for REL script objects
def Rel(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
    return {
        "lib": lib_name,
        "mw_version": "GC/1.3.2",
        "cflags": cflags_rel,
        "progress_category": "game",
        "objects": objects,
    }


Matching = True                   # Object matches and should be linked
NonMatching = False               # Object does not match and should not be linked
Equivalent = config.non_matching  # Object should be linked when configured with --non-matching


# Object is only matching for specific versions
def MatchingFor(*versions):
    return config.version in versions


config.warn_missing_config = True
config.warn_missing_source = False
config.libs = [
    {
        "lib": "game",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "game",
        "objects": [
            Object(Matching, "game/world/worldcol.c", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "game/anim/anim.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/anim/anim_play.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/anim/atree.c", cflags=[*cflags_base, "-O4,s", "-Cpp_exceptions on", "-str reuse,readonly", "-inline auto,deferred"]),
            Object(Matching, "game/ui/attract.c", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "game/audio/sndfx.c", cflags=[("-inline deferred" if f == "-inline auto" else f) for f in cflags_demo]),  # deferred codegen: functions come out in reverse source order
            Object(Matching, "game/g3d/auxanim.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/ui/auxscreen.c", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "game/boss/boss.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto,deferred", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/boss/bosscam.c", cflags=cflags_demo),
            Object(Matching, "game/ui/btext.c", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "game/world/btricol.c", cflags=[*cflags_base, "-Cpp_exceptions on", "-O4,s"]),
            Object(Matching, "game/world/camera.c", cflags=cflags_demo),
            Object(Matching, "game/game/clock.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/game/combat.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/game/controls.c", mw_version="GC/1.2.5", cflags=cflags_demo),
            Object(Matching, "game/enemy/critter.c", mw_version="GC/1.2.5", cflags=[*cflags_demo, "-inline auto,deferred"]),
            Object(Matching, "game/sys/dbmodes.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/audio/soundmgr.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c", "-pragma \"dont_inline on\""]),
            Object(Matching, "game/world/dyngrid.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/enemy/enemy.c", mw_version="GC/1.2.5", cflags=cflags_enemy),
            Object(Matching, "game/game/gamedefs.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/game/gamemain.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-inline", "auto,deferred", "-lang=c"]),
            Object(Matching, "game/world/gauntworld.c", mw_version="GC/1.2.5", cflags=[*cflags_base, "-Cpp_exceptions on", "-str reuse,readonly", "-common off", "-O4,s", "-pragma \"opt_strength_reduction off\""]),
            Object(Matching, "game/world/glue.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/world/hiscore.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/world/items.c", cflags=[*cflags_demo, "-inline auto,deferred"]),
            Object(Matching, "game/sys/main.c", cflags=cflags_demo),
            Object(Matching, "game/sys/memcard.c", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "game/ui/screensaver.c", cflags=[*cflags_demo, "-inline auto,deferred"]),
            Object(Matching, "game/world/newcam.c", cflags=cflags_demo),
            Object(Matching, "game/ui/options.c", cflags=cflags_demo),
            Object(Matching, "auto/text_80074598.c"),
            Object(Matching, "game/game/player.c", cflags=cflags_demo),
            Object(Matching, "game/game/pmotion.c", cflags=cflags_demo),
            Object(Matching, "game/sys/psx2.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/sys/rfont.c", cflags=cflags_demo),
            Object(Matching, "game/ui/select.c", cflags=[*cflags_demo, "-inline noauto,deferred", "-pragma \"opt_propagation off\""]),
            Object(Matching, "game/sfx/sfx.c", cflags=[*cflags_base, "-Cpp_exceptions on", "-str reuse,readonly", "-pragma \"inline_depth(4)\""]),
            Object(Matching, "game/sound/sounds.c", cflags=cflags_demo),
            Object(Matching, "auto/text_800A1864.c", cflags=cflags_demo),
            Object(Matching, "game/world/tower.c", cflags=[*cflags_base, "-str reuse,readonly", "-Cpp_exceptions on", "-O4,s"]),
            Object(Matching, "game/ui/message.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/sys/version.c", cflags=cflags_demo),
            Object(Matching, "game/pb/pb_diag.c", mw_version="GC/1.2.5", cflags=cflags_demo),
            Object(Matching, "game/world/world.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/anim/action.c", cflags=[*cflags_base, "-Cpp_exceptions on", "-pragma \"readonly_strings on\"", "-O4,s"]),
            Object(Matching, "game/g3d/g3dMath3D.cpp", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c++"]),
            Object(Matching, "game/ps2/fakelib.c", cflags=[*cflags_base, "-pragma \"opt_loop_invariants off\"", "-pragma \"readonly_strings on\""]),
            Object(Matching, "zlib/zutil.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/inffast.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/inftrees.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/mb/mb_blit.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c++", "-sym", "on"]),
            Object(Matching, "game/mb/mb_font.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/mb/mb_lights.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/mb/mb_main.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c++"]),
            Object(Matching, "game/mb/mb_model.c", mw_version="GC/1.2.5", cflags=[*cflags_demo, "-inline auto,deferred"]),
            Object(Matching, "game/mb/mb_objects.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/mb/mb_stats.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c++"]),
            Object(Matching, "game/mb/mb_struct.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/mb/mb_tree.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/ps2/ml_error.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/ps2/ml_fmath.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/sys/ml_mem.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/ps2/ml_text.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/ps2/ml_timer.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_winglobals.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_error.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_frame.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_global.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_irqhandle.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_mem.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_model.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_objects.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_objregs.cpp", mw_version="GC/1.2.5", cflags=[*cflags_demo, "-lang=c++"]),
            Object(Matching, "game/pb/pb_texture.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pbutils.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_window.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/crt/vsprintf.c", cflags=[*cflags_base, "-Cpp_exceptions on", "-O4,s", "-pragma \"readonly_strings on\""]),
            Object(Matching, "zlib/adler32.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/g3d/gcontrolpads.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/mb/mb_particle.c", mw_version="GC/1.2.5", cflags=[*cflags_demo, "-common off"]),
            Object(Matching, "game/audio/dcs.c", mw_version="GC/1.2.5", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "game/audio/mempool.c", mw_version="GC/1.2.5", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "game/audio/adstream.c", mw_version="GC/1.2.5", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "game/g3d/g3dpad.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/movie/movieplayer.cpp", cflags=[*cflags_demo, "-RTTI on", "-sym on"]),
            Object(Matching, "game/movie/moviestream.cpp", cflags=[*cflags_demo, "-RTTI on"]),
            Object(Matching, "game/movie/codec.cpp", cflags=[*cflags_demo, "-RTTI on", "-inline deferred"]),
            Object(Matching, "game/sys/cardutil.c", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "game/sys/sysservice.c", cflags=[*cflags_base, "-Cpp_exceptions on", "-O4,s"]),
            Object(Matching, "game/mb/mb_poly.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/sys/staticdata.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "Runtime.PPCEABI.H/__va_arg.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-lang=c"]),
            Object(Matching, "Runtime.PPCEABI.H/global_destructor_chain.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-lang=c"]),
            Object(Matching, "Runtime.PPCEABI.H/New.cpp", mw_version="GC/1.2.5", cflags=cflags_msl_cpp),
            Object(Matching, "Runtime.PPCEABI.H/NMWException.cpp", mw_version="GC/1.2.5", cflags=cflags_msl_cpp),
            # extab_padding: MWCC leaves the 2 pad bytes of __unexpected's
            # ex_catchblock_32 action (extab 0x8000872E) uninitialized; retail has
            # 01 05 there, wibo-hosted GC/1.2.5 emits 00 00 (1.3+ emit FF 7F).
            # dtk's "extab clean" build step fills that compiler padding.
            Object(Matching, "Runtime.PPCEABI.H/ExceptionPPC.cpp", mw_version="GC/1.2.5", cflags=cflags_msl_cpp, extab_padding=[0x01, 0x05]),
            Object(Matching, "Runtime.PPCEABI.H/runtime.c", mw_version="GC/1.2.5", cflags=cflags_msl),
            Object(Matching, "Runtime.PPCEABI.H/__init_cpp_exceptions.cpp", mw_version="GC/1.2.5", cflags=cflags_msl),
            Object(Matching, "MSL/abort_exit.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/ansi_files.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/ansi_fp.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/bsearch.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/buffer_io.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/critical_regions.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/ctype.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/direct_io.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/mbstring.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/mem.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/mem_funcs.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/misc_io.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/printf.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/qsort.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/signal.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/strfind.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/string.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/time.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/uart_console_io.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/wchar_io.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/get_time.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/w_fabs.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_ldexp.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/e_rem_pio2.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_fpclassify.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/k_cos.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/k_rem_pio2.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/k_sin.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/k_tan.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_atan.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_copysign.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_cos.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_floor.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_frexp.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_scalbn.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_modf.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_sin.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/s_tan.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/atanf.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "MSL/sincos.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "game/world/dynobjgrid.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/world/lights.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/sfx/psfx.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/sys/recorder.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/shop/shop.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/game/timing.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/infblock.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/infcodes.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/inflate.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/infutil.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/mb/mb_camera.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/mb/mb_util.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/mb/mb_window.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/ps2/ml_ffsincos.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/pb/pb_tree.cpp", mw_version="GC/1.2.5n", cflags=[*cflags_demo, "-inline noauto"]),
            Object(Matching, "zlib/uncompr.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "dolphin/demo/DEMOInit.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/ps2/mathfunc.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/audio/buffile.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "game/audio/dcsdrv.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
        ],
    },
    {
        "lib": "TRK_MINNOW_DOLPHIN",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/mem_TRK.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/ppc/Generic/__exception.s"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/mainloop.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/nubevent.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/nubinit.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/msg.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/msgbuf.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/serpoll.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/usr_put.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/dispatch.c", mw_version="GC/1.1p1", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-rostr", "-str", "reuse", "-common", "off", "-char", "signed", "-pool", "off", "-sdata", "0", "-sdata2", "0", "-lang=c"]),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/msghndlr.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/support.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/mutex_TRK.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/notify.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/ppc/Generic/flush_cache.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/ppc/Generic/targimpl.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Os/dolphin/dolphin_trk.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/ppc/Generic/mpc_7xx_603e.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Portable/main_TRK.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Os/dolphin/dolphin_trk_glue.c", mw_version="GC/1.1p1", cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/Os/dolphin/targcont.c", mw_version="GC/1.1p1", cflags=cflags_trk),
        ],
    },
    {
        "lib": "dolphin_vi",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/vi/vi.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
        ],
    },
    {
        "lib": "dolphin_ar",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/ar/ar.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/ar/arq.c", mw_version="GC/1.2.5n", cflags=cflags_base),
        ],
    },
    {
        "lib": "dolphin_ax",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/ax/AX.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/ax/AXAlloc.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/ax", "-lang=c"]),
            Object(Matching, "dolphin/ax/AXAux.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/ax", "-lang=c"]),
            Object(Matching, "dolphin/ax/AXCL.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/ax/AXOut.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/ax/AXSPB.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/ax/AXVPB.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/ax/DSPCode.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/ax/AXProf.c", mw_version="GC/1.2.5n", cflags=cflags_base),
        ],
    },
    {
        "lib": "dolphin_base",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/base/PPCArch.c", mw_version="GC/1.2.5n", cflags=cflags_base),
        ],
    },
    {
        "lib": "dolphin_card",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/card/CARDBios.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/card", "-lang=c"]),
            Object(Matching, "dolphin/card/CARDUnlock.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/card/CARDRdwr.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/card/CARDBlock.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/card", "-lang=c"]),
            Object(Matching, "dolphin/card/CARDDir.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/card", "-lang=c"]),
            Object(Matching, "dolphin/card/CARDCheck.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/card/CARDMount.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/card/CARDFormat.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/card", "-lang=c"]),
            Object(Matching, "dolphin/card/CARDOpen.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/card/CARDCreate.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/card/CARDRead.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/card/CARDWrite.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/card", "-lang=c"]),
            Object(Matching, "dolphin/card/CARDDelete.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/card/CARDStat.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/card/CARDRename.c", mw_version="GC/1.2.5n", cflags=cflags_base),
        ],
    },
    {
        "lib": "dolphin_db",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/db/db.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/db/odenotstub.c", mw_version="GC/1.2.5", cflags=cflags_base),
            Object(Matching, "dolphin/db/AmcExi2Stubs.c", mw_version="GC/1.2.5", cflags=cflags_base),
            Object(Matching, "dolphin/db/odemustubs.c", mw_version="GC/1.2.5", cflags=cflags_base),
        ],
    },
    {
        "lib": "game_g3d",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "game",
        "objects": [
            Object(Matching, "game/g3d/gpads.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "game/g3d/sndvoice.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
        ],
    },
    {
        "lib": "dolphin_dsp",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/dsp/dsp.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/dsp", "-lang=c"]),
            Object(Matching, "dolphin/dsp/dsp_debug.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/dsp/dsp_task.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/dsp", "-lang=c"]),
        ],
    },
    {
        "lib": "dolphin_dvd",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/dvd/dvdlow.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/dvd/dvdfs.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/dvd/dvd.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/dvd/dvdqueue.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/dvd/dvderror.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/dvd/fstload.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
        ],
    },
    {
        "lib": "game_sys",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "game",
        "objects": [
            Object(Matching, "game/sys/registry.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "game/sys/gutil.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "game/sys/texPalette.c", mw_version="GC/1.2.5n", cflags=cflags_base),
        ],
    },
    {
        "lib": "dolphin_gx",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/gx/GXInit.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/gx/GXFifo.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/gx", "-lang=c"]),
            Object(Matching, "dolphin/gx/GXAttr.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/gx", "-lang=c"]),
            Object(Matching, "dolphin/gx/GXMisc.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/gx", "-lang=c"]),
            Object(Matching, "dolphin/gx/GXGeometry.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/gx/GXFrameBuf.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/gx", "-lang=c"]),
            Object(Matching, "dolphin/gx/GXLighting.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/gx/GXTexture.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/gx/GXBump.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/gx/GXTev.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/gx", "-lang=c"]),
            Object(Matching, "dolphin/gx/GXPixel.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/gx/GXStubs.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/gx/GXTransform.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-i", "src/dolphin/gx", "-lang=c"]),
            Object(Matching, "dolphin/gx/GXPerf.c", mw_version="GC/1.2.5n", cflags=cflags_base),
        ],
    },
    {
        "lib": "dolphin_mtx",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/mtx/mtx.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/mtx/mtxvec.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/mtx/mtx44.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/mtx/vec.c", mw_version="GC/1.2.5n", cflags=cflags_base),
        ],
    },
    {
        "lib": "dolphin_os",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/os/__start.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OS.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/os/OSAlarm.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSAlloc.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/os/OSArena.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSAudioSystem.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSCache.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/os/OSContext.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSError.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSFont.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/os/OSInterrupt.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSLink.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSMemory.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/os/OSMutex.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSReboot.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/os/OSReset.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSResetSW.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/os/OSRtc.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSSync.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSThread.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/os/OSTime.c", mw_version="GC/1.2.5n", cflags=cflags_base),
        ],
    },
    {
        "lib": "Runtime",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "Runtime/__mem.c", mw_version="GC/1.2.5", cflags=cflags_base),
            Object(Matching, "Runtime.PPCEABI.H/__ppc_eabi_init.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-lang=c"]),
        ],
    },
    {
        "lib": "dolphin_pad",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/pad/PADClamp.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "dolphin/pad/Pad.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
        ],
    },
    {
        "lib": "dolphin_ai",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/ai/ai.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
        ],
    },
    {
        "lib": "dolphin_si",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/si/SIBios.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto,level=1", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-lang=c"]),
            Object(Matching, "dolphin/si/SISamplingRate.c", mw_version="GC/1.2.5n", cflags=cflags_inline1),
        ],
    },
    {
        "lib": "dolphin_exi",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "dolphin/exi/EXIBios.c", mw_version="GC/1.2.5n", cflags=cflags_inline1),
            Object(Matching, "dolphin/exi/EXIUart.c", mw_version="GC/1.2.5n", cflags=cflags_inline1),
        ],
    },
]


# Optional callback to adjust link order. This can be used to add, remove, or reorder objects.
# This is called once per module, with the module ID and the current link order.
#
# For example, this adds "dummy.c" to the end of the DOL link order if configured with --non-matching.
# "dummy.c" *must* be configured as a Matching (or Equivalent) object in order to be linked.
def link_order_callback(module_id: int, objects: List[str]) -> List[str]:
    # Don't modify the link order for matching builds
    if not config.non_matching:
        return objects
    if module_id == 0:  # DOL
        return objects + ["dummy.c"]
    return objects


# Uncomment to enable the link order callback.
# config.link_order_callback = link_order_callback


# Optional extra categories for progress tracking
# Adjust as desired for your project
config.progress_categories = [
    ProgressCategory("game", "Game Code"),
    ProgressCategory("sdk", "SDK Code"),
]
config.progress_each_module = args.verbose
# Optional extra arguments to `objdiff-cli report generate`
config.progress_report_args = [
    # Marks relocations as mismatching if the target value is different
    # Default is "functionRelocDiffs=none", which is most lenient
    # "--config functionRelocDiffs=data_value",
]

if args.mode == "configure":
    # Write build.ninja and objdiff.json
    generate_build(config)
elif args.mode == "progress":
    # Print progress information
    calculate_progress(config)
else:
    sys.exit("Unknown mode: " + args.mode)
