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

# Game code. Most game objects use cflags_demo; the others use one of the sets
# below. Each was tested by switching the object to cflags_demo: the comment
# says what changes then. (Every object on these sets also matches with -O4,s
# in place of -O4.)

# Auto-inlining off. Without it, bank.c inlines ShiftSlots into BankUnload
# and changes voiceSetVolPan, mempool.c changes list_verify.
cflags_game_noauto = [*cflags_demo, "-inline noauto"]

# Deferred inlining: functions come out in reverse source order, and some
# expansions change (critter.c CritterBossAI, CritterInit).
cflags_game_deferred = [*cflags_demo, "-inline auto,deferred"]

# Deferred, no auto-inlining. audio.c: AudioReset, AudioTrack4 and
# AudioTrackSet change with auto-inlining; select.c: do_sel_menu and
# do_player_select change.
cflags_game_noauto_deferred = [*cflags_demo, "-inline noauto,deferred"]

# Inline depth 2: enemy.c's logic10_attacking -> get_face_ang chain is
# expanded at both retail call sites (EnemyCollidePlayer, move_logic10).
# Default auto leaves two calls.
cflags_enemy = [*cflags_demo, "-inline auto,level=2"]

# .c files compiled as C++: mb_blit.c (its static initializer's name,
# __sinit_mb_blit_c, shows the original was a .c file) and mb_stats.c (as C,
# MBInitStats compiles differently).
cflags_game_cpp = [*cflags_demo, "-lang=c++"]

# Movie player classes: RTTI on (without it the vtable/typeinfo data differs).
cflags_game_rtti = [*cflags_demo, "-RTTI on"]

# The GC/1.2.5n game objects in game_g3d and game_sys (gpads, sndvoice,
# registry, texPalette, gutil) use cflags_base like the SDK: with cflags_demo
# -O4 changes their code and C++ exceptions add extab (gutil.c alone also
# matches with cflags_demo).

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
            Object(Matching, "code/game/worldcol.c", cflags=cflags_demo),
            Object(Matching, "code/game/anim.c", cflags=cflags_demo),
            Object(Matching, "code/game/anim_play.c", cflags=cflags_demo),
            Object(Matching, "code/game/atree.c", cflags=cflags_game_deferred),
            Object(Matching, "code/game/attract.c", cflags=cflags_demo),
            Object(Matching, "code/game/audio.c", cflags=cflags_game_noauto_deferred),
            Object(Matching, "code/game/auxanim.c", cflags=cflags_demo),
            Object(Matching, "code/game/auxscreen.c", cflags=cflags_demo),
            Object(Matching, "code/game/boss.c", cflags=cflags_game_deferred),
            Object(Matching, "code/game/bosscam.c", cflags=cflags_demo),
            Object(Matching, "code/game/btext.c", cflags=cflags_demo),
            Object(Matching, "code/game/btricol.c", cflags=cflags_demo),
            Object(Matching, "code/game/camera.c", cflags=cflags_demo),
            Object(Matching, "code/game/clock.c", cflags=cflags_demo),
            Object(Matching, "code/game/combat.c", cflags=cflags_demo),
            Object(Matching, "code/game/controls.c", cflags=cflags_demo),
            Object(Matching, "code/game/critter.c", cflags=cflags_game_deferred),
            Object(Matching, "code/game/dbmodes.c", cflags=cflags_demo),
            Object(Matching, "code/game/dcs_ps2.c", cflags=cflags_demo),
            Object(Matching, "code/game/dyngrid.c", cflags=cflags_demo),
            Object(Matching, "code/game/enemy.c", cflags=cflags_enemy),
            Object(Matching, "code/game/gamedefs.c", cflags=cflags_demo),
            Object(Matching, "code/game/gamemain.c", cflags=cflags_game_deferred),
            Object(Matching, "code/game/gauntworld.c", cflags=cflags_demo),
            Object(Matching, "code/game/glue.c", cflags=cflags_demo),
            Object(Matching, "code/game/hiscore.c", cflags=cflags_demo),
            Object(Matching, "code/game/items.c", cflags=cflags_game_deferred),
            Object(Matching, "code/game/main.c", cflags=cflags_demo),
            Object(Matching, "code/game/memcard.c", cflags=cflags_demo),
            Object(Matching, "code/game/menu.c", cflags=cflags_game_deferred),
            Object(Matching, "code/game/message.c", cflags=cflags_game_deferred),
            Object(Matching, "code/game/newcam.c", cflags=cflags_demo),
            Object(Matching, "code/game/options.c", cflags=cflags_demo),
            Object(Matching, "code/game/player.c", cflags=cflags_demo),
            Object(Matching, "code/game/pmotion.c", cflags=cflags_demo),
            Object(Matching, "code/game/psx2.c", cflags=cflags_demo),
            Object(Matching, "code/game/select.c", cflags=[*cflags_game_noauto_deferred, "-opt nopropagation"]),  # without -opt nopropagation: setup_file_entries, do_player_select and three more change
            Object(Matching, "code/game/sfx.c", cflags=[*cflags_demo, "-O4,p", "-inline auto,level=4"]),  # -O4,p: StartBagFX changes without it; level=4: AddPlayerHitCol
            Object(Matching, "code/game/sounds.c", cflags=cflags_demo),
            Object(Matching, "code/game/stats.c", cflags=cflags_demo),
            Object(Matching, "code/game/tower.c", cflags=cflags_demo),
            Object(Matching, "code/game/tutorial.c", cflags=cflags_demo),
            Object(Matching, "code/game/version.c", cflags=cflags_demo),
            Object(Matching, "code/game/view.c", cflags=cflags_demo),
            Object(Matching, "code/game/world.c", cflags=cflags_demo),
            Object(Matching, "code/game/action.c", cflags=cflags_demo),
            Object(Matching, "code/fakeps2/vucode.c", cflags=cflags_demo),
            Object(Matching, "code/fakeps2/fakelib.c", cflags=[*cflags_demo, "-opt noloopinvariants", "-Cpp_exceptions", "on"]),  # noloopinvariants: loop invariants hoisted out of sceOpen, sceClose, sceFileSize without it; Cpp_exceptions on: extab entries for every sce* function with a frame (were 12 per-function exceptions pragmas)
            Object(Matching, "zlib/zutil.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/inffast.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/inftrees.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "code/mb/mb_blit.c", cflags=[*cflags_game_cpp, "-sym on"]),  # original carries .line/.debug; without -sym on the data differs
            Object(Matching, "code/mb/mb_font.c", cflags=cflags_demo),
            Object(Matching, "code/mb/mb_lights.c", cflags=cflags_demo),
            Object(Matching, "code/mb/mb_main.cpp", cflags=cflags_demo),
            Object(Matching, "code/mb/mb_model.c", cflags=cflags_game_deferred),
            Object(Matching, "code/mb/mb_objects.c", cflags=cflags_demo),
            Object(Matching, "code/mb/mb_stats.c", cflags=cflags_game_cpp),
            Object(Matching, "code/mb/mb_struct.c", cflags=cflags_demo),
            Object(Matching, "code/mb/mb_tree.c", cflags=cflags_demo),
            Object(Matching, "code/mb/ml_error.c", cflags=cflags_demo),
            Object(Matching, "code/mb/ml_fmath.c", cflags=cflags_demo),
            Object(Matching, "code/mb/ml_mem.c", cflags=cflags_demo),
            Object(Matching, "code/mb/ml_text.c", cflags=cflags_demo),
            Object(Matching, "code/mb/ml_timer.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_attribute.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_blit.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_diag.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_dma.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_error.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_frame.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_geom.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_global.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_irqhandle.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_mem.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_model.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_objects.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_objregs.cpp", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_render.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_screen.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_stats.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_text.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_texture.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_utils.c", mw_version="GC/1.2.5n", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_window.c", cflags=cflags_demo),
            Object(Matching, "code/mb/vsprintf.c", cflags=cflags_demo),
            Object(Matching, "zlib/adler32.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "shell3d/gcontrolpads.c", mw_version="GC/1.2.5n", cflags=cflags_demo),
            Object(Matching, "code/mb/mb_particle.c", cflags=cflags_demo),
            Object(Matching, "code/iop/bank.c", cflags=cflags_game_noauto),
            Object(Matching, "code/iop/err.c", cflags=cflags_game_noauto),
            Object(Matching, "code/iop/intq.c", cflags=cflags_game_noauto),
            Object(Matching, "code/iop/mempool.c", cflags=cflags_game_noauto),
            Object(Matching, "code/iop/adstream.c", cflags=cflags_demo),
            Object(Matching, "gc/g3dpad.c", cflags=cflags_demo),
            Object(Matching, "gc/MoviePlayer.cpp", cflags=[*cflags_game_rtti, "-sym on"]),  # original carries .line/.debug; without -sym on the code differs
            Object(Matching, "gc/moviestream.cpp", cflags=cflags_game_rtti),
            Object(Matching, "gc/codec.cpp", cflags=[*cflags_game_rtti, "-inline auto,deferred"]),  # deferred: data order differs without it
            Object(Matching, "gc/cardutil.c", cflags=cflags_demo),
            Object(Matching, "gc/sysservice.c", cflags=cflags_demo),
            Object(Matching, "code/mb/mb_poly.c", cflags=cflags_demo),
            Object(Matching, "gc/staticdata.c", cflags=cflags_demo),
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
            Object(Matching, "MSL/trigf.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-i", "src/MSL", "-lang=c"]),
            Object(Matching, "code/game/dynobjgrid.c", cflags=cflags_demo),
            Object(Matching, "code/game/lights.c", cflags=cflags_demo),
            Object(Matching, "code/game/psfx.c", cflags=cflags_demo),
            Object(Matching, "code/game/recorder.c", cflags=cflags_demo),
            Object(Matching, "code/game/rfont.c", cflags=cflags_demo),
            Object(Matching, "code/game/shop.c", cflags=cflags_demo),
            Object(Matching, "code/game/timing.c", cflags=cflags_demo),
            Object(Matching, "zlib/infblock.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/infcodes.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/inflate.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "zlib/infutil.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "code/mb/mb_camera.c", cflags=cflags_demo),
            Object(Matching, "code/mb/mb_util.c", cflags=cflags_demo),
            Object(Matching, "code/mb/mb_window.c", cflags=cflags_demo),
            Object(Matching, "code/mb/ml_ffsincos.c", cflags=cflags_demo),
            Object(Matching, "code/mb/pb_tree.cpp", mw_version="GC/1.2.5n", cflags=cflags_demo),
            Object(Matching, "zlib/uncompr.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "dolphin/demo/DEMOInit.c", mw_version="GC/1.2.5n", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-Cpp_exceptions", "on", "-str", "reuse,readonly", "-lang=c"]),
            Object(Matching, "code/game/mathfunc.c", cflags=cflags_demo),
            Object(Matching, "code/iop/buffile.c", cflags=cflags_demo),
            Object(Matching, "code/iop/dcs.c", cflags=cflags_demo),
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
            Object(Matching, "dolphin/OdemuExi2/DebuggerDriver.c", mw_version="GC/1.2.5", cflags=cflags_base),
            Object(Matching, "dolphin/amcstubs/AmcExi2Stubs.c", mw_version="GC/1.2.5", cflags=cflags_base),
            Object(Matching, "dolphin/odenotstub/odenotstub.c", mw_version="GC/1.2.5", cflags=cflags_base),
        ],
    },
    {
        "lib": "game_g3d",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "game",
        "objects": [
            Object(Matching, "gc/gpads.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "gc/sndvoice.c", mw_version="GC/1.2.5n", cflags=cflags_base),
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
            Object(Matching, "gc/registry.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "gc/gutil.c", mw_version="GC/1.2.5n", cflags=cflags_base),
            Object(Matching, "gc/texPalette.c", mw_version="GC/1.2.5n", cflags=cflags_base),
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
            Object(Matching, "dolphin/os/__ppc_eabi_init.c", mw_version="GC/1.2.5", cflags=["-nodefaults", "-proc", "gekko", "-align", "powerpc", "-enum", "int", "-fp", "hardware", "-Cpp_exceptions", "off", "-O4,p", "-inline", "auto", "-pragma \"cats off\"", "-pragma \"warn_notinlined off\"", "-maxerrors", "1", "-nosyspath", "-RTTI", "off", "-fp_contract", "on", "-str", "reuse", "-multibyte", "-i", "include", "-i", "build/GUNE5D/include", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-use_lmw_stmw", "on", "-str", "reuse,pool,readonly", "-common", "off", "-inline", "auto", "-lang=c"]),
        ],
    },
    {
        "lib": "Runtime",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "Runtime/__mem.c", mw_version="GC/1.2.5", cflags=cflags_base),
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
