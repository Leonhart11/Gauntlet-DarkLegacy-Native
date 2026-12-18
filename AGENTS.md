# AGENTS.md: Gauntlet Dark Legacy (GC, GUNE5D) matching decompilation

Machine-oriented operating manual and task specification. Human-readable version: `docs/HANDBOOK.md`.
Metrics are baseline values at the initial commit `eb3366bb1` (main was squashed; the counts match those first measured on the pre-squash commit `6784c106d`). `Status:` lines in §4 record progress since. Recompute with the commands in §7 before relying on any count.

## 0. Invariants (never violate)

| ID | Rule |
|---|---|
| I1 | After every change, `ninja` output must contain `build/GUNE5D/main.dol: OK`. A change that prints `FAILED` is reverted or reworked before anything else. |
| I2 | Never commit `orig/`, `build/`, the DOL, ISO or extracted assets. |
| I3 | No layout changes: struct offsets/sizes, symbol addresses/sizes, section placement stay identical. |
| I4 | Keep `config/GUNE5D/symbols.txt`, `config/GUNE5D/config.yml` (`force_active`) and source names consistent. |
| I5 | Mark uncertain reconstructions `GUESS` in a comment; never present a guess as recovered fact. |
| I6 | `NON_MATCHING` branches may diverge from the original; the default (undefined) branch must match. |
| I7 | One logical change per commit; commit message states evidence for any name. |
| I8 | Do not modify or commit `.decomp.wtf.json` (per-machine decomp.wtf setup; ignored by git). |
| I9 | Prefer an honest `unkXX` over a name without evidence. |

## 1. Environment

| Item | Value |
|---|---|
| Configure | `python configure.py` (downloads tools); decomp.wtf setups pass `--dtk --binutils --compilers --objdiff --sjiswrap --wrapper` paths (decomp.wtf keeps them in the local, untracked `.decomp.wtf.json`) |
| Build + verify | `ninja` → expect `build/GUNE5D/main.dol: OK` |
| Expected SHA-1 | `7cba77aa496eb0fc5ffec60efd9680aa9635d679` (`config/GUNE5D/build.sha1`) |
| Required input | `orig/GUNE5D/sys/main.dol` (user's copy) |
| Per-unit diff | `objdiff` with `objdiff.json`; report `build/GUNE5D/report.json` |
| One unit's compile command | `ninja -t commands build/GUNE5D/src/<path>.o \| tail -1` |
| Disassemble | `build/binutils/powerpc-eabi-objdump -d <obj>` |
| Compilers | game + runtime GC/1.2.5; Dolphin SDK GC/1.2.5n; TRK GC/1.1p1; linker GC/1.2.5 (per-object `mw_version` in `configure.py`) |
| Warnings | MWCC prints warnings only when it recompiles a file; capture the build output of that file. |
| Xbox symbols | Not in this repository; expected in a local checkout at `../gauntlet-dark-legacy-decompilation/research/xbox_symbols/`: `functions_by_module.txt` (functions `F`, data `D`, per original .obj), `xbox_structs.tsv` (`S name size header` then `F offset size field`), headers `game.h misc.h audio.h graphics.h ps2.h util.h` |
| Sibling project | `../gauntlet-dark-legacy-decompilation/`, a separate earlier decompilation, not in this repository (names mostly right; verify) |
| Xbox PDB | `orig/GUNE5D/shell3d.pdb` (user's copy, git-ignored by `orig/*/*`): `/shell3D.pdb` from the Xbox disc's XDVDFS partition (redump image offset 0x18300000), 6,685,696 bytes, SHA-1 `5e9b3379d280517df08874e85adbe2a3bcd81cbc`. Same file the sibling's `research/xbox_symbols/` was made from (`pdb20_dump.py` regenerates `functions_by_module.txt` byte-identical). Tools and limits: §1.1 |
| PS2 build | `orig/GUNE5D/ps2/` (user's copy, git-ignored): the USA PS2 disc image (MODE2/2352 `.bin`). Its `SLUS_200.47` ELF and `DCS.IRX` are unstripped: ECOFF `.mdebug` gives every source file's functions (with sizes) and static/global data, but no locals or types. MIPS code disassembles with `llvm-objdump --triple=mipsel`. Evidence for function order (GC emits a unit's functions reversed), data names and call graphs |

### 1.1 Xbox PDB tools (sibling repo)

PDB 2.00 format (`_ST` CodeView records). The tools are plain Python 3 (standard library only). Run from `../gauntlet-dark-legacy-decompilation/` and always pass `--pdb <this repo>/orig/GUNE5D/shell3d.pdb` (their default is `research/xbox_symbols/shell3D.pdb`, absent there). Checked on 2026-12-17 against this PDB:

| Tool (`tools/gdl/`) | Gives | Notes |
|---|---|---|
| `pdb20_dump.py` | `functions_by_module.txt`: 7405 functions in 436 modules (`G`/`L`) and per-module data (`D`) in source order | No arguments; reads and WRITES fixed paths under `research/xbox_symbols/`. Run it from a scratch dir holding `research/xbox_symbols/shell3D.pdb` (symlink) with `PYTHONPATH=<sibling>/tools/gdl`, never in the sibling checkout |
| `pdb_globals.py [--grep RE] [--publics] [--json] --no-out` | Every `S_GDATA32`/`S_LDATA32` in the DBI's SHARED symbol stream (3629 rows) with type and size | Finds globals that `functions_by_module.txt` (per-module streams only) lacks, e.g. `SandglassBlit` (`void *[4]`), `soft_reset` (`int[4]`), `restore_pos` (`float[4][3]`). A name absent from the module list is not absent from the PDB. Without `--no-out` it writes `build/GUNE5D/pdb_globals.txt` in the sibling checkout |
| `pdb_types.py --struct NAME` / `--index 0xN` / `--grep RE` | Struct/union/enum layout from the TPI stream (offsets, sizes, member names, bitfields; forward refs resolved) | Covers records `xbox_structs.tsv` omits (`Hidden`, `Cheats`); the TSV inserts synthetic `__alignN` fields, this does not |
| `pdb_locals.py --pdb P <module-substring> [fn ...]` | Per-function parameters (`bprel +N`) and locals (`bprel -N`, `register`) with names and type indices | Only names the optimised Xbox build kept; the source for naming F3 frame-pad locals |
| `search_xbox_symbols.py --size/--name/--category` | Search of the dumped headers by size/name | Works on the derived headers, not the PDB |
| `gen_xbox_structs.py` | Regenerates `xbox_structs.tsv` from the headers | The headers (`game.h`, `misc.h`, ...) came from an external pdbripper-style dumper (`tools/split_pdb_header.py` split them by category); that dumper is not in the sibling repo |

Limits (from the tools and confirmed by output): PDB `segment:offset` addresses map to neither the XBE nor the DOL (no OMAP stream); never derive a GC address from them. Match by size, type and accesses; equal size is not identity. Xbox layouts differ from GC (`Player` 0x6140 Xbox vs 0x335C GC), so offsets are corroboration and every one must be checked against GC accesses. Some globals appear twice (an incomplete `T[]` row and the sized row). The PDB has no Ghidra import path in the sibling repo: `tools/gdl/mwcc_p6/ghidra_import.py` annotates the MWCC compiler executable, not the game. `tools/symbol_ripper` handles MWCC-mangled GC names, not the PDB.

DeepWiki's page on this (sibling repo, "8.6 Symbol Recovery from Xbox PDB and Ghidra", indexed at sibling commit `4fdf04`) checked against the code: right that the parsers read PDB 2.0 streams with no Microsoft SDK, that `pdb_types.py` walks the TPI stream (LF_STRUCTURE/CLASS/UNION/ENUM, LF_FIELDLIST, LF_MEMBER_ST 0x1405) and that `pdb_globals.py` walks the DBI shared stream and skips the REFSYM records (S_PROCREF/S_DATAREF names lie outside their record length). Also true: `tools/gdl/provision_worktree.py --pdb-from <checkout>` copies `research/xbox_symbols/shell3D.pdb` between sibling worktrees and refuses to overwrite a different file; the sibling ignores it as `*shell3D.pdb`. Wrong or misleading: `search_xbox_symbols.py` is under `tools/gdl/`, not `tools/`; the "Ghidra integration" (`ghidra_import.py`) and the `mwcc_p6` "P6" profiles (`GC/1.2.5s`/`5sn`, `configure.py --experimental-p6-compiler`) are about patching and annotating the Metrowerks compiler, and have nothing to do with the PDB or game symbols. `split_pdb_header.py`'s input (`misc/Xbox/shell3D.h`, a private pdbripper dump) is in neither repository; the committed headers in `research/xbox_symbols/` are its output.

## 2. Repository map

| Path | Content |
|---|---|
| `src/game/{anim,audio,boss,crt,enemy,g3d,game,mb,movie,pb,ps2,sfx,shop,sound,sys,ui,world}/` | 109 game TUs (106 at baseline, plus `game/stats.c`, formerly `src/auto/text_800A1864.c`, and `audio/err.c`, `audio/intq.c` split out of `mempool.c`/`dcs.c`) |
| `src/dolphin/ src/MSL/ src/Runtime/ src/Runtime.PPCEABI.H/ src/TRK_MINNOW_DOLPHIN/ src/zlib/` | SDK/libs (out of scope for readability tasks) |
| `include/game/<dir>/<tu>.h` | one header per game TU (task H); declares what other TUs use |
| `include/game/*.h` | shared record headers (`atree.h`, `gamemode.h`, `leveldata.h`, `mbnode.h`, `mbobject.h`, `pbwindow.h`, `sndid.h`, `worlddata.h`, `worldinfo.h`, `worldobj.h`, `objgrp.h`, `skinfx.h`, `gcontrolpadmanager.h`). `atree.h` here holds the runtime tree (`anode`, `animinfo`, `atree`, `animseqinfo`); the file-format records (`atreelist`, `animdata`, `atreeheader`, ...) are in `anim/atree.h` |
| `config/GUNE5D/symbols.txt` | `name = .section:0xADDR; // type:function|object size:0xN [scope:local] [data:...]` |
| `config/GUNE5D/splits.txt` | per-TU section ranges |
| `config/GUNE5D/config.yml` | dtk config, `extract:` assets, `force_active:` symbol list |
| `configure.py` | object list, per-object `mw_version` and `cflags` |

## 3. Pitfalls (known failure modes)

| ID | Pitfall | Mitigation |
|---|---|---|
| P1 | Whole-word rename hits struct fields/params/locals with the same spelling | Inspect `git diff`; revert non-symbol hits |
| P2 | Renaming a symbol listed in `config.yml` `force_active` drops it at link | Update `force_active` in the same commit |
| P3 | Field names (`unk_10`) repeat across structs | Rename per declaration; fix uses from compiler errors; never sed file-wide |
| P4 | `extern` with wrong/unknown array size changes small-data (r13/r2) addressing | Copy exact type and size from the definition. Exception: an array of 8 bytes or less that other TUs address absolutely must stay unsized in the header (`ThermoBlit`, `heart_rate`); if the owner then changes, include the header after its own sized declaration (`gamemain.c`) |
| P5 | Missing/different prototype changes float argument promotion and call codegen | Build after each header inclusion; resolve per call site |
| P6 | Adding/removing `const`/`volatile` changes codegen | Use casts at use sites when only a warning is the goal |
| P7 | Making an inline body visible in a header can inline where the original did not | No new `inline` bodies in headers |
| P8 | Two TUs with same static name | `scope:local` in `symbols.txt` |
| P9 | MWCC .bss order depends on definition/first-use order; .sdata vs .sbss on initialiser | Do not move or reorder global definitions |
| P10 | C/C++ mix | Headers used from `.cpp` need `extern "C"` guards; C++ symbols are mangled in `symbols.txt` |
| P11 | decomp.wtf stores per-function source in its DB | Direct file edits make it stale; resync/reimport before using decomp.wtf on those functions |
| P12 | Removing an unreferenced static helper can drop its string literals from .rodata | Keep the stand-in bodies of dead-stripped helpers (`ml_error.c`, `pb_objects.c`) |
| P13 | Per-object byte compare gives false mismatches: `mb_blit.o` and `movieplayer.o` carry `.line`/`.debug`, which shift when any source line is added or removed; anonymous `@N` label names renumber when a function gains or loses a compiler temporary | Compare objects excluding `.line`/`.debug` and with `@N` names normalized; `main.dol: OK` decides |
| P14 | Deleting a pragma `reset` so two neighbouring `off` regions merge compiles the same | That only widens the region; don't count it as a removal |
| P15 | Parameter order sets argument evaluation order at call sites, even where register assignment is the same (a float is in f1 wherever it stands) | When callers disagree with a definition, use the order the callers evaluate in and reorder the definition |
| P16 | Callers pass more arguments than the definition takes, and adding the parameter grows the frame | The definition's padding locals stand in for the missing parameter: add it and shrink the pad (usually 4 bytes per parameter). Worked for `saveLoad`, `pbDrawObject`, `AdsPutBuffer` and 4 others; not for `BankLoad` |
| P17 | A `void` function whose callers read a result | It usually returns its last call's value, still in r3: give it the return type |
| P18 | The build accepts implicitly declared functions, so a matching build does not prove a prototype is redundant | When deleting prototypes, also compile with `-requireprotos` and check that no new "has no prototype" error appears |
| P19 | Byte arithmetic on a global that gained a real type scales by the struct size without any warning | Cast first: `(u8 *)p + N`, or use the field |

## 4. Work items

Status: `open` unless the item has a `Status:` line. Each item: Goal / Scope / Procedure / Done when / Verify.

### R. Readability

#### R1 Declarations in .c files → module headers
- Baseline: 4987 `extern` lines + 2980 file-scope prototypes in `src/game`; 551 of 1929 extern-declared names declared in >1 file; 88/106 game TUs lack a header. Top: `world/camera.c` 1082, `world/items.c` 536, `game/player.c` 471, `game/gamemain.c` 280, `sfx/sfx.c` 258.
- Implemented by task H.
- Status: 77 `extern` lines left (376 at the end of H, 298 before the `extern` cleanup); see H.

#### R2 View structs
- Baseline: 176 struct types named `*View*`; 411 address-suffixed identifiers (excl. `lbl_`/`fn_`) in game code.
- Procedure per view: identify real type (same base pointer source, offsets match real struct fields) → replace type, map fields → build. If hash fails, revert to view, rename `<RealType>View_<Purpose>`, add comment `/* view of <RealType>; real type changes codegen: <reason> */`.
- Done when: no address-suffixed type names; every remaining view has the comment.
- Status: done. View types 158 → 7 (counting typedef names; the baseline counted struct tags only); no address-suffixed type names. The ones left are commented: `CameraStateView`, `PsysDataView`, `TowerStaticsView`, `WorldStaticsView` and `BTextPoolView` are complete layouts of consecutive variables that the original addresses from the first one; `ScratchView` (`gauntworld.c`) does the same for one function; `CodecVtblView` lets `Open`/`Update` pass the second argument (`li r5,0`) that `VQCodec`'s one-parameter methods (mangled names in `symbols.txt`) cannot take. `TimerSampleView` was removed in the comment pass (C1).
- `*pbg` (was `gWinGlobals`) has one type, `PBGLOBAL` (`game/pbwindow.h`), with its frame, blit, model and texture blocks; the 15 private copies are gone. Not settled: `PBGLOBAL_ATTRIBUTE`, whose light arrays overlap between `mb_lights.c`, `pb_attribute.c` and `pb_objregs.cpp`.
- Lessons: most views convert field by field. Where the typed form changed the code: keep `(T *)((u8 *)base + off) + i` instead of `&arr[i]`; drop a local that only existed to hold the view pointer (it costs a stack slot); compare signedness (`cmpwi`/`cmplwi`) with the real field, which may be the one that is wrong.
- Left for R3/R5: 193 address-suffixed function and variable names.

#### R3 Address-named inline helpers
- Baseline: 243 `fn_XXXXXXXX_*` names; top `player.c` 58, `sfx.c` 54, `memcard.c` 27, `items.c` 21.
- Procedure: name by behaviour; prefer Xbox function with identical body (Xbox `functions_by_module.txt`, same module). Renames only.
- Done when: `grep -rhoE '\bfn_[0-9A-F]{8}\w*' src/game | sort -u` is empty.
- Status: done (240 → 0). About 40 take the name of the Xbox function they are an inlined copy of (by body; a few by position and size, said so in the commit message), e.g. `StartFXSub_*`, `SfxSetPhysics_*` in `sfx.c`, `use_key`, `make_skiplist`, `AnimFixPos`. Copies of a function that the same file also defines carry a `Copy` suffix. Afterwards 195 `static inline` functions with no caller were deleted (`64ab92e92`); every object stayed identical.

#### R4 Raw offset access
- Baseline: 151 derefs of form `*(T *)((u8 *)p + N)`; 147 `M2C_*` macro uses. Top: `camera.c` 44.
- Procedure: type the base pointer; use field; build.
- Done when: both counts 0 or each remaining has a comment explaining the codegen reason.
- Status: done. Raw `*(T *)((u8 *)p + N)` 150 → 8, `M2C_*` 138 → 0; the wider `*(T *)(var + N)` form (not in the baseline) 1108 → 50. Each one left has a comment: the typed form changes the code, or the type is not recovered (`psd`, `PBGLOBAL_ATTRIBUTE`). The `PF`/`F`/`CAM_F32`/`FX_POOL_F32` offset macros and the `offsetof` sums in `select.c` and `pb_frame.c` are gone.
- Types recovered on the way: `Player` holds `struct atree atree`, `mikey_obj_atree`, `OBJGRP mikey_objgrp`, `skinfx` and `struct mbnode *` nodes; `skinfx` (`game/skinfx.h`) and `OBJGRP` (`game/objgrp.h`) are defined once; `coltri`, `GRIDROW`, `GRIDENTRY` (`worldinfo.h`) and `animseqinfo` (`atree.h`) with Xbox names; GS register bitfields in `pb_frame.c`; the firework and flame `PsysDescrip` presets decoded. `PsysFlat`, `PsysNode`, `PlayerCam`, `OptMenuLayout`, `P_SAVE_*` copies removed.
- Lessons: old comments claiming "a typed pointer changes codegen" were often wrong (`InitWorldInfo`, `do_player_select`); test them. Where a mix matches, it is usually a signedness or a field width (`camera_data` halfwords are signed, `motion_state` read unsigned). A large function that resists can still take a named-field macro (`CAM0` in `InitCamera`).

#### R5 Unknown names
- Baseline: 210 unknown field uses (`pb_objregs.cpp` 71, `mb_blit.c` 40, `gpads.c` 28, `buffile.c` 16, `movieplayer.cpp` 13); 66 `lbl_` referenced in code; 3206 `lbl_` objects in `symbols.txt` (mostly compiler literals; out of scope).
- Procedure: evidence-only naming (I9).
- Status: decompiler temporaries (`temp_rN`, `var_rN`, `new_var`, `spXX` locals, about 90 variables in 28 files) all named (`75c925bf7`). `pb_objregs.cpp`'s `DoRegs` takes every field name from Xbox `OBJECTINFO` (`cf2211c1a`). The unknown-field regex in §7 also counts real names (`.f32` union members, `->fd` file descriptors); what is left (`GPADSTATE`, `ObjRegsWork`, `TexShiftCtx`, a few `unk_`) has no Xbox counterpart (GameCube pad layer, PS2 scratch blocks) and keeps `unkXX` names. Second pass (`686b2e202`, `bfd23759c`, `47d4f3a05`, `d27b7e017`): `argN` parameter names 6,795 uses → 17 (left where the argument is ignored or its meaning cannot be told); address-suffixed names 167 → 0 (Xbox names by module order and size where they exist: `SfxSkipItem`, `do_got_it`, `gendir`, `CameraSupervisor`, `att_rotate_camera`, `InitGameTimers`, `default_names`, `do_shopping`, `item_is_powerup`/`player_owns_item`/`player_has_powerup`, `PlayerCheckFloor`; `PlayerCollideEnemies`/`Items` were crossed and are swapped; inlined copies take a `Copy` suffix); referenced `lbl_` 55 → 31 (Xbox data names in `items.c`, `sfx.c`, `options.c`; the rest are only zeroed or written, with no Xbox counterpart).
- Third pass, name audit against the Xbox PDB and the PS2 build (`b7912af96`..`b29505c0b`): the PS2 disc's `SLUS_200.47` is unstripped (ECOFF `.mdebug`: every PS2 source file's functions with sizes and its static and global data, no locals or types). Rules used: a function name moves only with body, size, call and caller evidence (GC emits a unit's functions in reverse PS2/Xbox order); a global takes a PS2/Xbox name when the GC functions using it are the same set as the PS2 users; parameters and locals take PDB names only where count, kind and use agree. About 60 functions carried a neighbour's or a partner's name and were fixed (e.g. `critter.c` 8, `message.c` inventory panels 5, `items.c` `AddItem`/`AddItemSub`/`PlaceItem`, `world.c` `FindWORLDOBJ`/`FindWorldObject` and `CreateWorldNode`/`NewWorldObject`, `pbGetTime`/`pbGetCPUTime`, `MBTreeSetZMod`/`ZsortAdd`, `MBWorldSphereVisible`/`3`, `AudioPlayerPoison`/`SeverePain`, the boot chain `InitDolphinHardware` → `main_init` → `game_init_once` → `game_init_data` → `ResetModels`); about 500 globals and statics took PS2/Xbox names (`players`, `enemies`, `world_data`, `level_data`, `Cam`, `BossType`, `game_mode`, `Time`, ...); parameters and locals in well over 1,000 functions take PDB names; types `worldcol`, `struct newcam`, `worldobj`, `DYNOBJ`, `WORLDPSYS`, `anodeinfo`, `anode` fields `node`/`initpos`/`data`/`offset`. Left: locals that do not pair one to one with the Xbox ones (listed in the agents' notes), `sCurWorldIndex` vs `world_data_idx`, `gMBPsysRoot` (PS2 users match `MBPsysDeletedNodes`), `worldcol` fields `mtx`/`hitScore`/`obj` (Xbox `mat`/`sqdist`/`wobj`), `AddTransmitter`'s PS2 body (one `addi` scheduled earlier in one caller). Referenced `lbl_` 31 → 5, `argN` 17 → 4.

#### R6 History comments and banners
- Baseline: 976 banners `/* ===== auto/text_XXXXXXXX.c ===== */` or `/* ===== <old file> ===== */`; ~528 process-note hits (regex in §7).
- Procedure: delete banners; rewrite or delete process notes; KEEP notes that state a matching constraint on the current code.
- Done when: banner count 0.
- Status: done. Banners 0 (`8da6ede26`); process notes (provenance lines, "merged from N units", decomp-toolkit banners, claim/status blocks, dated approvals) deleted in the comment pass (C1) unless they state a constraint that still holds.

#### R7 Alias and dead macros
- Baseline: 31 `#define A B` name aliases where B is an identifier (top `pmotion.c` 8, `dyngrid.c` 8), excluding legitimate `va_*` built-in maps in `crt/vsprintf.c`; `#define ASM asm` in 14 files with 0 uses.
- Procedure: substitute alias uses with the target name; delete define. Delete unused `ASM` defines.
- Status: done (`8da6ede26`). 24 aliases substituted, all `ASM` defines removed; `sfx.c`'s `sEffectAnimA/B` became `gWadGenHitFx`/`gWadGenDieFx` under R5. The §7 regex still counts 5 defines that stay on purpose: `pb_window.c` maps 3 C names to mangled C++ symbols; `#define __abs abs` in `enemy.c`/`g3dpad.c` is the non-MWCC fallback in an `#else`, not an alias.

#### R8 Padding arrays
- Baseline: 1119 `pad`-named arrays (structs + locals). Struct pads: name from Xbox struct when available. Locals: task F3.
- Status: struct pass done (`afe0ec7e8`, `bd8c749a3`, `5c7876271`, `52a5dacf2`). Pad/unknown fields inside struct and union bodies 416 → 66 (counting `pad`, `unk`, `gap`, `spare`, `reserved`, `field` names; some are Xbox's or MWCC's own names). Left: alignment pads; Xbox's own `pad`/`dummy`/`reserved` fields; blocks nothing reads whose layout is unknown (`pb_frame.c` draw/clear templates, `PBGLOBAL_TEXTURE` ends, `PBObjDebug pad40`); GC-only blocks with no evidence (`GPADSTATE`, `g3dpad.c` tail, movie `unk*`, `StreamEntry.unk1`, `REGLIST.unk00`); `camera.c`'s `CameraLevelScratch` (frame slots, F3). Layout checked per struct (clang record layouts or MWCC `sizeof`/`offsetof` checks), since the build does not catch an offset change in fields nothing reads. Settled on the way: `PBGLOBAL_ATTRIBUTE` is one definition (`pbwindow.h`, Xbox light types; GC offset = Xbox − 0x28); `sfx.c`'s 120 per-kind views became `Effect`, `EffectPage` (its .bss: `EffectHeaders`, `GenDieEffects`, `GenHitEffects`, `Effects`) and `SfxData` (its .data); one `MBTexModelHeader`, `CARDStat`, `CardDirEntry`; `Critter`/`Player` position fields are Xbox `float[4]`. Wrong names fixed: `PsysModuleGlobals.disabled` → `debug`, `BlitGsAlpha` → `sceGsAlpha` `A/B/C/D`, options.c `TextObj.z` → `MBTextMsg.seq`, Critter `freezetex`/`freezetime`/`blindtime`, Player `col_radius`/`col_height`.
- Follow-ups done (`4a5f06e93`..`499ad0654`): one MODELHEADER/ROMOBJECT/ROMTEX/OBJDEF/TEXDEF/SUBOBJECT set in `mb/mb_model.h` (Xbox PDB names; reads through the field's address are kept where a plain read changes the code, commented); one `WORLDPSYS` (`preset` must be signed); `psfx.c` uses `psfx.h`'s `plyr_*` (Xbox `int`/typed pointers); `worldcol.c` uses the shared world types and `types.h` (the C1 claim came from `WORLDINFO.gridnumx/gridnumz`, now `int` as in the PDB); one `OPTMENU` (`ui/options.h`); `Item.atree` and `OPTMENU.icontree` are `struct atree`; `DamageAltEffects` split into its five PDB tables. Save record: `level_masks[4]` is Xbox `rune_attempt1/2`, `legend_attempt1/2`; `rune_stones`/`rune_stones2` are `shards`/`runes` (PS2 `PlayerGiveShard` stores the first halfword), `rune_near` is `legend_items`; `PlayerGive/HasRune` and `PlayerGive/HasShard` carried each other's names (PS2 bodies, limits and callers). `completion1`/`completion2` are Xbox `garg_items`/`crystals` (`f13ec63b7`: PDB offsets, PS2 `PlayerNumGargItems`/`PlayerNumCrystals` and inventory panel, GC tower.c uses). Left: `g3d/auxanim.c` keeps its own view of `MBRomTexture`.

### H. Module headers (implements R1)

- Target layout: `include/game/<dir>/<tu>.h` for each `src/game/<dir>/<tu>.{c,cpp}`; shared basics in `include/game/types.h`.
- Existing `include/game/*.h` move into subdirectories; leave a forwarding header at the old path until all includes are updated.
- Header content: non-static function prototypes (with parameter names), non-static global `extern`s (exact type and size from the definition), interface structs/enums/constants. No statics, no pragmas, no new inline bodies, `extern "C"` guards if any includer is C++.
- Struct ownership: module that allocates/frees the type, or whose Xbox .obj/header declares it. Known: `Player`→`game/player.h`; `Critter`,`CritterHeader`→`enemy/critter.h`; `Camera`→`world/camera.h`; `Effect`,`EffectHeader`→`sfx/sfx.h`; movie types→`movie/movie.h` (exists); `camera_data`,`bosscam_data`→`world/worlddata.h` (exists).
- Procedure per module M:
  1. List exported symbols: non-static definitions in M.
  2. Find every declaration of them elsewhere: `grep -rnwE '<names>' src/game include | grep -E 'extern|\);'`.
  3. Write header from definitions; `#include` it in M; build (catches header/definition mismatch).
  4. For each other TU: delete its copies of M's declarations, add `#include`, build. On hash failure: the TU's copy differed in type/size/prototype → keep a cast at the call site or record `/* original called this as ... */`.
  5. Commit per module.
- Order: `ps2/*`, `sys/ml_mem`, `sys/*`, `mb/*`, `pb/*`, `g3d/*`, `anim/*`, `audio/*`, `sound/*`, `world/*`, `enemy/*`, `sfx/*`, `game/*`, `boss/*`, `shop/*`, `movie/*`, `ui/*`, `game/gamemain`.
- Done when: `grep -rcE '^\s*extern\b' src/game` totals only intra-module/linker-symbol cases each with a comment; every game TU includes its own header; each struct defined once.
- Status: every module in the order above has its header, and all 109 game TUs include their own (`g3d/g3dMath3D.h` last, `da79c75c5`: C linkage under mangled names, reference parameters for C++ and untyped pointers for C or `G3DMATH3D_C_VIEW` units, since MWCC rejects both views in one C++ unit). `extern` lines 4987 → 376 at the end of H (about 265 SDK/MSL or linker symbols, 106 another game TU's, 6 of the same file); 305 now. The split below is from the end of H and was not recounted.
- Cross-TU declarations: 171 left including prototypes, each block with a comment saying why. Groups: `src/auto` units; TUs that need another prototype than the header's (`critter.c`, `sfx.c`, `worldcol.c`, `btricol.c`, `view.c`, `fakelib.c`, `sounds.c`).
- Same-file `extern`s: done. The 6 left are needed (`.bss`/`.sbss` order, `ThermoBlit` size, `DoTransporter`'s extra argument) and commented.
- `extern` cleanup (`3e22165a4`..`9611ca1b4`): 298 → 77 lines. `include/game/libc.h` declares the C library, math and MWCC intrinsic calls as the game makes them (`sin`/`cos`/`atan2`/`acosf`/`floorf` take float; MSL's double prototypes change the calls); merged files repeated the same blocks up to six times. Every object identical after each pass; no new missing prototypes under `-requireprotos`. What is left, each commented: `extern "C"`/`"C++"` blocks and definitions in C++ units; same-file `extern`s used before the definition (P9); sized `ThermoBlit` (P4); linker/SDK globals (`DemoHeap`, `__OSCurrHeap`, `__float_nan`/`__float_huge`); C views of C++ objects (`gPadManager`). File-scope prototypes kept on purpose: SDK functions with no header in `include/dolphin` (OS, GX beyond GXEnum/GXStruct, DC, AR/ARQ, AI, AX, DEMO, MTX, CARD, `DVDCheckDisk`; files declare them differently, e.g. `GXSetZMode` four ways, so a shared header needs testing per caller); runtime helpers (`__cvt_*`, `__sin`/`__cos`, `__atan`); game prototypes that differ from the owner on purpose: `critter.c`'s own `ml_mem`/`ml_fmath` block (`MBSetupWad` u8, `SlowNormalVector` f64, `YawMat3` argument order), `sfx.c`'s (3-argument `Round`, angle-first `WYawMat3`/`WPitchMat3`, `mbnode` arguments), `btricol.c` `SlowNormalVector` f32, `atree.c` `AudioSetListenerPos` returning `void *`, `sounds.c` u16 `AudioSFX*`, `pmotion.c` `DoTransporter`, `BankLoad`, `pbFatalErrorf`, `pbTexLoaded`, `fakelib.c` `G3D*`. Leads: `ml_fmath.c` builds the same with `f32 SlowNormalVector`; an `include/dolphin` OS/GX header would remove most of the remaining SDK prototypes.
- Open: the SDK headers above. Forwarding headers: all removed (`d7714f934`).

### F. Faithfulness

#### F1 Pragmas
- Baseline (game code): 3829 pragma lines; 2107 `push`/`pop`; 1722 directives: `optimize_for_size` 470 on / 237 reset; `exceptions on` 366; `opt_propagation` 107 off / 90 reset; `scheduling` 110; `opt_lifetimes` 83; `dont_inline` 62; `opt_common_subs` 60; `peephole` 40; `auto_inline` 19; `opt_strength_reduction` 18; `readonly_strings` 15; `cplusplus` 10; `opt_loop_invariants` 8; `inline_depth` 6; `force_active` 4; `optimization_level` 4; `use_lmw_stmw` 3; `pool_data` 2; `always_inline` 1; `defer_codegen` 1. `push` 1057 vs `pop` 1050: 7 unbalanced pushes (find and fix first). Top files: `sound/sounds.c` 316, `game/player.c` 302, `sys/registry.c` 213, `sfx/sfx.c` 211, `world/camera.c` 197, `mb/mb_particle.c` 194, `world/items.c` 162.
- Pass 1 (mechanical, per file): for each `#pragma push … #pragma pop` block and each standalone pragma, delete → rebuild that unit → keep deletion iff `main.dol: OK`. Order: `exceptions on` in C files first, then settings equal to the file's cflags.
- Pass 2: if all functions in a file still need the same setting, move it to the object's cflags in `configure.py`; verify.
- Pass 3: per remaining function-scoped pragma, search for source that matches without it; else keep with comment `/* needs <pragma>: <reason or "no pragma-free source found"> */`.
- Report: per file, pragma lines before/after.
- Status: passes 1–3 done (`471fe9397`, `e56fcdc55`, `721f35cb3`, `abdb8c977`, `0eaf38c96`, `173f4d3ba`, `cc06c8625`, `16b111c4b`). Pushes balanced. Pragma lines 3829 → 257 (241 after F3 and the second F1/F3 round, 211 after `fakelib.c`, 205 after the fifth F3 round); 91 settings remain, each with a `/* needs <pragma>: <effect> ; no pragma-free source found */` comment. Mostly `optimize_for_size on` (stmw/lmw or `_savefpr` prologues), `dont_inline`/`auto_inline`, and `opt_propagation`/`opt_lifetimes` register or frame differences. Pass 2 moved settings into cflags for 10 objects; 4 of those came from a single function (`dcs_ps2.c` `dont_inline`, `sfx.c` `inline_depth(4)`, `select.c` `opt_propagation off`, `gauntworld.c` `opt_strength_reduction off`): revisited under F2: `dcs_ps2.c`'s became `#pragma auto_inline off` before `mput_reset` (`a5201fed2`), `gauntworld.c`'s was not needed, `select.c`'s stays a flag (it covered the whole file), `sfx.c`'s is `-inline auto,level=4` (the original likely had a pragma around `AddPlayerHitCol` only). `DrawScrollListText` matches without its pragma (`7b94603ef`). `fakelib.c`'s 12 `exceptions on` pragmas became `-Cpp_exceptions on` in its cflags: its functions without the pragma emit no extab either way (`f3eb780fa`). Near misses left: `msg_width` (one `add` operand order; ~35 spellings tried, folding the calls into the sum is far worse), `ObjectMenu` (the hoisted 0x1000000 in r25 is reused after the loop).

#### F2 Per-file cflags
- Baseline: 106 game objects use 23 distinct `cflags=` expressions (6 distinct inline lists, `cflags_demo` ± `-inline noauto`/`-inline auto,deferred`, `cflags_base`, `cflags_enemy`, default).
- Procedure: compute minimal set cover; for each outlier test the majority flags; record reasons in a comment by the object.
- Status: done (`94ac847d8`). 24 distinct flag sets (from the compile commands) → 14. The hard-coded lists were `cflags_demo` spelled out; 19 outliers matched with `cflags_demo` unchanged. The rest use named sets defined next to `cflags_demo` (`cflags_game_noauto`, `_deferred`, `_noauto_deferred`, `_cpp`, `_rtti`, `cflags_enemy`), each commented with what changes without it; `sfx.c`, `select.c`, `fakelib.c` keep commented one-off additions; the GC/1.2.5n game objects keep `cflags_base`. MWCC accepts an unknown `-opt` option silently: each one used was shown to change the object when removed. `fakelib.c` also takes `-Cpp_exceptions on` instead of per-function pragmas (`f3eb780fa`).

#### F3 Stack-padding locals
- Baseline: ~304 pad/unused/dummy locals in function bodies (top `critter.c` 41, `enemy.c` 31, `ml_fmath.c` 20, `player.c` 19, `camera.c` 18, `items.c` 15).
- Procedure: try restoring inlined helpers (Xbox function list of the same module shows candidates); else a missing unused parameter (P16: compare the argument count at the call sites); else real temporaries; keep pad only with comment.
- Status: first pass 316 → 311: every padding local that is only declared was deleted on its own and the object compared; just 2 could go, so the rest all hold frame space. P16 fixed five functions (`CritterCollideWorld/Players/Enemies`, `pbCameraUpdate`, `init_psx2`: callers pass one more argument; restoring it removed or shrank the pad) (`4f807a685`). No other padded function has callers passing extra arguments. Convention instead of a comment on each: a local named `pad`/`unused`/`dummy`/`scratch` is frame space verified necessary. Per-function pass (`65ad47419`..`9457b2643`): about 106 padding locals removed and many more shrunk, plus 7 `opt_propagation` pragmas in `ml_fmath.c`/`mb_window.c`; MWCC `-w unusedvar` now reports 300 unused locals in game code (pads and real unused variables; top `enemy.c` 27, `camera.c` 27, `critter.c` 15, `items.c` 15, `player.c` 13, `memcard.c` 13). What the pads were:
  - Scalar groups the original kept as arrays (`dx/dy/dz` → `d[3]`, `sx/sy` → `scr[2]`): MWCC keeps an array's frame slot after moving its elements into registers, scalars get none. Often several groupings or positions match; choose by meaning, element assignment order can matter.
  - A pad directly above an `f32 v[3]` is its fourth element (`f32 v[4]`, PS2 qword vectors).
  - Inlined helpers whose locals take slots: Xbox functions with no GC symbol (`sinfyb`/`cosfyb`, `DynGridX/Z`, `MBNewPolyNode`, `test_location`, `move_logic11`, `CalcMaxObjSize`), a result local set in several branches then returned, value parameters fed from memory loads, a volatile result (MSL `sqrtf` idiom). Pointer parameters, constant arguments, plain copies and arrays inside an inline take none.
  - In `-inline auto` files a `*Copy` inline can be a plain call to the real function.
  - When the frame is right but operands or registers swap: try index spellings (`(m + 4)[i]` vs `m[4 + i]`) and element assignment order before statement order.
  Second round (`32eb39c95`, `a5201fed2`, `185f87973`, `b8ec96715`): 300 → 281. New: a repeated block written as a `static inline` whose result local is the pad (`audIOP`, was `sndSendCmd`); an inline with an `f64` value parameter takes 8 bytes; a function defined later in the file can be inlined as a `*Copy` above its caller (`CalcTargetDirCopy`); inline locals land at the bottom of the frame, so they cannot fill a gap between two declared locals; several copies of one inline in a function share a slot.
  Third round (`42dce36ab`, `08df51c84`, `e49087795`, `622611a6d`), using the PDB's per-function locals and the PS2 build: 283 → 265 (the round started at 283, two more than the second round's count). New: an Xbox/PS2 function with no GC symbol written as an inline under its own name (`_fbOpen`, `_streamStop`, `set_help_displayed`, `GetVectorNormalXZ`, `LimitTranslate`/`LimitDist`/`CamUpdate`, the last three found by disassembling the PS2 `UpdateCam`); PDB arrays where GC kept scalars or a pad (`trans`, `tpos`, `ppos`/`dpos`, `TopRight`/`BotRight`/`BotLeft`); 4x4 matrices where the code only uses 3x4 (`mathfunc.c`, `mb_poly.c`); an inline's f32 value parameter takes a slot even if never read (`sinfyb`/`cosfyb`: 8 bytes per call). PS2 MIPS disassembly: `llvm-objdump -d --triple=mipsel --start-address=… --stop-address=… SLUS_200.47` shows which helpers a GC function inlined, in order. Closest near misses: `LineLineDist` without its pad parameters (frame and all slots right but two inline copies 4 bytes low, one register rotation), `MoveCam_walk` (one register swap), `beginSaveTransaction` (one instruction), `EnemyCollideWalls` inlined 3 times in `enemy.c` (frames right, arrays 4–12 bytes off; up to 5 pads). `do_player_select` has 60 bytes of untouched locals (names shadowed by `#define`s) and was not attempted.
  Fourth round (`fbff3934b`, `1a1842bab`, `ee899b03b`, `b1404b09b`): 265 → 258. `EnemyCollideWalls` solved in `do_enemy_collide` (the missing 4 bytes came from an open-coded `blocked10` the PS2 build calls there); `screen_limitation` (Xbox `get_screen_pos` body as an inline); `find_closest_item` (Xbox `GetItemPos`, `tpos`); `beginSaveTransaction`; `CritterNodePlayerCollide` (`npos[4]` once a word-for-word `CritterDamagePlayerCopy` freed a local). Lessons: the PS2 call list names a function's inlines reliably, but in `camera.c` most padding is the caller's own locals (`move_camera` with every PS2 inline written out is 64 bytes short); in `select.c` (`-inline noauto,deferred`) no inline local takes a slot at all; a constant argument to an inline sometimes takes a slot, sometimes not. Closest left: `LineLineDist` (all slots right, one 3-FPR rotation in one copy; `/home/darrell/Decomp/wt/scratch/f3q/q1.c`), `MoveCam_walk` (one register swap), `PlayerItemCollision` (slots right, 6 lines), `CamLimitPlayerDpos` (`xpt` 4 bytes low), `do_enemy_move` (inline `npos` 12 bytes low), `CritterTranslate` (16 bytes short). Its naming leads are applied (see the fifth round).
  Fifth round (`8a2bd3682`, `1cee25398`, `fd733c33b`, `061798ded`): 258 → 247. `LineLineDist` matches in its Xbox 7-parameter form (PS2 calls `Det3Vectors` twice and `PointLineDist` 4 times; the last register rotation went by declaring the inline's scalars `ez, ey, ex`); `move_logic05/06/20` and `enemy_attack_control` follow the PS2 call lists (`sinf`/`cosf` inlines over `sin`/`cos`, as MSL's math.h has them; `DeadEndCopy`; `FoundSuicideBomber`), which also removed 3 `opt_propagation off` pragmas; `ProcessItems` (Xbox `ipos`/`idir`, `GetItemDir`); `PlayerGetTarget` (`sinfyb`/`cosfyb`); `shop_show_lv` (`tbuf` is `char[0x20]` in the PDB). Lessons: a function's own `opt_propagation off` pragma can stand in for missing inlines; declaration order inside an inline matters as much as in the caller; `-g` plus `dtk dwarf dump` lists every local's frame slot of the current source at once. Some pads were in the original too: the PS2 compiler keeps stack space for an unused array, and untouched PS2 frame areas of exactly the pad's size exist for `PlayerUnsetParent` (64), `write_health_and_items` (32), `do_players` (64), `InitEffects` (256); keep those (check script `/home/darrell/Decomp/wt/scratch/f3u/ps2frame.sh`). Exact matches NOT applied because they need helpers with no PDB/PS2 backing: `MoveCam_walk` (two differently spelled pointer inlines), `GetPlayerViewDist` (nested inline or an invented copy local). Naming leads from the fourth and fifth rounds applied (`09c105967`): `ControlsUpdate`/`ReadControls` were swapped; `ModifyPlayerDpos` → `GetAttackDir` and `PlayerMotion_ClipDpos` → `ModifyPlayerDpos`; `check_vacancy` → `trans_enemy`; `ItemVisible` → `show_item`; `sel_set_inactive` → `reset_sel_menu`; `init_player_change` → `player_selected`; the inline `TrapTime` → `GetActiveTime(activetime, deftime)` (the inline that carried that name is now `ItemToggleTime`).
  Near misses for the rest are in the agents' notes (not in the repo).

#### F4 volatile
- Baseline: 275 in game code; 76 inside function bodies; 37 `(volatile T *)` casts. Top `camera.c` 41, `dcs_ps2.c` 21, `mb_blit.c` 18.
- Keep: hardware registers, IRQ/thread-shared state. Remove/rework: locals and casts used to force loads/stores.
- Status: inside functions, 101 → 68 (`3984b24cf`); every removal left the objects identical. `volatile` in game code overall: 275 → 97. Kept on purpose: `pbLoad` (interrupt-driven timer), the GX FIFO `0xCC008000`, `_resp` (audio thread), and the `volatile f32` result local of the inlined Newton sqrt helpers (the MSL `sqrtf` idiom; removing it changes the code). The remaining `Time`/`SafeRockIdx` volatile reads and byte-swap unions change the code without it and are commented. File-scope `volatile` reviewed with the `extern` cleanup: `caption_delay` and `sPoolSem` lost it (identical); kept, commented, because `main.dol` fails without: `joy_port_busy` (`serve_mtap` spins on it), `gAdsArqDone`, `dcsAramBusy`, `dcsSampleBusy`, `gLockThid`, `SwapBuf`, `pb_error_die_mode`, `pb_swap_ok`, `pb_swapping`; `texPalette.c`'s `__OSCurrHeap` keeps the SDK's `volatile` (identical either way); GX FIFO declarations are hardware.

#### F5 Compiler-shaped code
- Baseline: 28 `(void)expr;` statements, 11 `do { } while (0)` non-macro blocks; others found by reading.
- Status: `(void)` statements 51 → 36 (`06ab40bec`), 34 by grep now; each remaining one changes code or data order when removed and has a comment. All `do { } while (0)` left are macro bodies. Decompiler temporaries named under R5. Other compiler-shaped code (found by reading) remains open.

#### F6 GUESS items
- Baseline: 17 lines in 13 files. The C1 pass turned unprovable statements into `GUESS` (23 → 72) and the R5/F3 work added 8 (80).
- Procedure: check against Xbox module function/data order and the Xbox PDB; resolve, or rewrite to claim only what is proven.
- Status: done, 0 lines (`5efae5e6c`, `59dcf03a5`, `8fd18d5ad`, `1b2e7730f`). The Xbox PDB (`shell3d.pdb`, VC6 PDB 2.00, local copy only; llvm-pdbutil cannot read this format, so a small parser dumps it to text) gives every Xbox function's signature with parameter and local names, each module's static data and the global data with types; the retail Xbox `default.xbe` (a later build than the PDB) confirmed bodies by strings and byte patterns. Wrong names fixed by them: `critter.c` globals (`CritterInsts`, `CritterETypes`, `CritterHeader`, `CritterMem`, `SafeRockItemIdx`), `stats.c` (`StatCloseAll`, `StatInitFlags`, `StartSessionFlag`, `StartGameFlag`), `AuxLevels`/`AuxEdges`, `attract_advance`, `TimerHashBlits`, `pb_do_poslights`, `getConeDir`, `aux_update`/`audIOP`, `aud_stream_rewind`, `aud_remove_bank`; `rpc_string` is 0x400; `ScrollTextListNum` and `CalcMaxObjSize` take their Xbox parameters. What neither source can settle (GC-only data and helpers, bodies of functions dead-stripped from the DOL, two spellings that build the same) now has a descriptive name and a comment stating only what is shown; the stand-in bodies say so.
- First round (`04323547a`..`41ff6896d`): 80 → 52 lines. Settled by Xbox module order, sizes (GC PowerPC ≈ 1.0–1.6× the x86 size; GC often emits a unit's functions reversed), bodies and call flow, and by PDB names the sibling project quotes. The same audit found many names that carried no GUESS but were wrong, now fixed: nine shifted `critter.c` functions; `world.c` (`InitWorlds`/`ResetWorlds`/`NewWorld`, `StartWorldLoad`/`LoadWorldDone`); `player.c` (`init_players`/`reset_players`, `PlayerUsePowerup`); `psfx.c`, `pmotion.c`, `controls.c`, `atree.c`, `items.c`, `shop.c`, `newcam.c`, `tower.c`; `bank.c` is Xbox BANK.OBJ (`BankLoad`, `readVags`, `samplePlayOnVoice`, …), `audio.c` AUDIO.OBJ, `dcs_ps2.c` DCS_PS2.OBJ (`aud_*` by request number); `tutorial.c` TUTORIAL.OBJ (`DoHelp`/`NewHelp`/`InitHelp`), `view.c` VIEW.OBJ (`MainMenu`, `ObjectMenu`, …), 15 `mb_blit.c` functions; module static data names (`functions_by_module.txt` D lines give order and spacing). Functions moved to their module's TU: `SetAmbientSpecial` → `lights.c`, `ExitMenu` → `view.c`. What is left is undecidable by the build and the Xbox lists (names of GC-only data, inline helper names, which of two equivalent spellings). The Xbox PDB itself (global data names, `pdb_globals.py`; local names, `pdb_locals.py`) may settle several; it is now at `orig/GUNE5D/shell3d.pdb` (§1.1), not yet applied.
- Earlier: resolved (`85d113c7f`): `ml_error.c`'s two unreferenced helpers are Xbox `__matherror` and `breakpoint` (bodies still GUESS); `pb_objects.c`'s `pbObjectBsearch`/`printSelObj` are Xbox names (bodies GUESS). The rest are real unknowns the Xbox lists don't settle: names/types/sizes of unreferenced buffers (`bank.c`, `dcs.c`, `dcs_ps2.c`, `memcard.c`, `pb_frame.c`, `pb_global.c`, `pb_window.c`), ownership guesses (`controls.c`, `dcs.c`), `staticdata` names, `lights.c` constants, the `bosscam.c` helper, and unused parameters callers pass (`btext.c`, `gamemain.c`, `items.c`; the sibling project disagrees with itself on these).

#### F7 File names
- `src/auto/text_80074598.c`, `src/auto/text_800A1864.c`; guessed: `sys/staticdata.c`, `movie/codec.cpp`, `mb/mb_stats.c`. Match functions to Xbox `functions_by_module.txt` modules.
- Status: done as far as the evidence goes. `text_80074598.c` was the last function of `options.c` (`init_prefs`, Xbox OPTIONS.OBJ) and the first of `player.c` (`PlayerAttacking`, Xbox PLAYER.OBJ), adjacent in both link orders: merged (`0e22e23fc`). `text_800A1864.c` is `game/stats.c` by link position (Xbox SOUNDS, STATS, TIMING, TOWER) and its two flag objects; which `Stat*` functions it holds stays GUESS (`3b393353e`). `mb_stats.c` is confirmed (owns `pixelsDrawn`, an Xbox MB_STATS.OBJ name). `staticdata.c` (GC-only embedded assets) and `codec.cpp` (Xbox has WMV, no VQ codec) have no Xbox counterpart; their names stay descriptive.
- Link order: within each library group the GC link order is the case-insensitive alphabetical order of the original Xbox object names (the Xbox map lists each group reversed); it holds for about 40 TUs. By it, 8 files were renamed to their original object names (`06a1fc47b`..`679d057dc`): `screensaver.c` → `message.c` (MESSAGE), `message.c` → `tutorial.c` (TUTORIAL), `pb_diag.c` → `view.c` (VIEW), `dcs.c` → `bank.c` (BANK), `dcsdrv.c` → `dcs.c` (DCS), `sndfx.c` → `audio.c` (AUDIO), `soundmgr.c` → `dcs_ps2.c` (DCS_PS2), `pb_winglobals.c` → `pb_attribute.c` (PB_ATTRIBUTE, which also holds what Xbox keeps in PB_BLIT, PB_DIAG and PB_DMA). Older commit messages use the old names. Unexplained: `worldcol.c` links first and `action.c` last in the game group, `adstream.c` last in audio, `mb_particle`/`mb_poly`/`mathfunc` outside their groups, and the movie TUs (nothing supports the name `codec`). ERR and INTQ were split out as `audio/err.c`, `audio/intq.c` (`2a10762c0`).

#### F8 ExceptionPPC
- `config.yml` `extab_padding` supplies 2 bytes in `Runtime.PPCEABI.H/ExceptionPPC.cpp`. Low priority.
- Status: settled. The two bytes (`configure.py` `extab_padding=[0x01, 0x05]`, extab 0x8000872E) are uninitialised compiler padding inside a catch block, not a linker fill; source cannot express them. Linked with this setting since `32f1fd6b4`, by the maintainer's decision.

### C. Comments

#### C1 Comment validation
- Baseline (`6a3afa940`): 7261 comments in `src/game` + `include/game` (586 K characters), 2628 of them bare struct offsets.
- Procedure: every comment judged right or wrong from evidence (code, disassembly, `symbols.txt`, `splits.txt`, `configure.py`, Xbox symbol lists, disc files); right → kept, wrong → corrected or deleted; constraint claims ("needs pragma", "typed form changes the code", pads, section/order) tested by making the change and building; unprovable statements rewritten to what is known with the open part marked `GUESS`.
- Status: done for all 237 files (12 file groups, commits `98cca7956`..`41a055d17`, plus `40cc78e0c`, `e27b01fd5`). Comments 7261 → 6283 (399 K characters); `GUESS` lines 23 → 72. Struct-offset comments: 2800 checked by script against clang's record layout, the rest by hand. Several hundred constraint claims tested: most held and now say what changes; those that failed left simpler code (typed fields, removed views/macros/pragmas, `sizeof` strides, real return types). No new missing prototypes under `-requireprotos` (28 → 21; 20 after the R5/F3 work).
- Findings outside comments: fixed after the pass (`a62aa05e9`..`e7d918702`).
  - `symbols.txt` synced with the linked ELF (`dtk dol apply` output merged by hand, not wholesale): 724 size/scope fixes, 305 names added, 123 `lbl_` given their source names; objdiff matched data 25.1% → 41.9%. Covers the `PlayerModelData`, `create_player_blits`, `psd`, `sort_objects`, `sPendingNodes`/`rpc_tx_mbuf` and `Effects` findings.
  - Renames by Xbox position and body: `WorldLoadModelStart`/`Done` swapped; `EffectInfo` (Xbox meaning) / `EffectHeaders`; `MBPsysSetEAngle`, `setAngle`, `MBPsysSetPTime`; `MBScreenToWorld`; dyngrid item/enemy pairs swapped (Xbox DYNGRID order and `struct DYNGRID`); `mempool.c` is Xbox ERR + INTQ + MEMPOOL (`ErrorDie`, `spuInt*`, `spuSetKOFF`, `pool_*`, `ap`); `sceGsSetDefDBuffDc`.
  - Calls: `FileBufOpen` gets `AdsOpen`'s descriptor; `tower.c` passes `HintMenu` the `wobj` already in r3. `BankLoad` stays one-parameter: the second grows its frame 0x40 → 0x48.
  - Duplicates: `sFlags` low-word names dropped (`AuxLevels`/`AuxEdges` are 8-byte objects); `animdata` and `atreeheader` defined once (`anim/atree.h`, Xbox field names; `AtreeDefinition` and the `view.c`, `critter.c`, `atree.c`, `sfx.c` copies gone); one `include/__va_arg.h`; forwarding headers removed. Kept with a reason: `gcontrolpads.c`'s copy of `gcontrolpadmanager::Initialize` (a C unit cannot call the C++ method); `worldcol.c`'s own primitive typedefs (`s32` as `signed int`; 105 `WorldCollide` instructions change otherwise); `vsprintf.c`'s own va declarations.
- Tools (not in the repo): offset checker and per-file comment lister were scratch scripts; rerun the offset check by dumping clang record layouts (`-Xclang -fdump-record-layouts-complete`) and matching each `/* 0xNN */` field comment.

### D. Documentation
- D1 Engine architecture: §6 of this file and `docs/HANDBOOK.md` §6. Update when subsystems are clarified.
- D2 Contributor guide: `docs/HANDBOOK.md` §2.

## 5. Recommended execution order and parallelism

Done: R2, R3, R4, R6, R7, R8 (struct fields), F1, F2, F6, F7, F8, C1; H's headers (all 109). What is open, roughly in order:
1. F3 remainder (247 unused locals by `-w unusedvar`; most of `camera.c` and `bosscam.c` are the callers' own locals; several pads are original, see the fifth round) and the two F1 near misses.
2. H open point (SDK prototypes with no `include/dolphin` header) and R5 leftovers (4 `argN`, 5 referenced `lbl_`).
3. F5 by reading. The name audit's leftovers (R5 third pass).
4. objdiff data (`e2a29a205`, `9b59d3c99`): 99.63% (game 99.61%, SDK 100%). objdiff counts a data section only when all of it matches. What is left is not a source difference: 14 game units' `extab`/`extabindex` carry entries for functions dead-stripped from the DOL (`DispChannelInfo`, `SkorneSpewItems`, `CritterReleasePlayer`, `__matherror`/`breakpoint`, `pbObjectBsearch`/`printSelObj`, …; their bodies must stay for their string literals, P12), which the DOL-derived target objects cannot contain; `movieplayer.cpp`'s weak `__dl__`/`__dla__` sit at another index position; `ExceptionPPC` is F8. A `#pragma exceptions off` around each dead function would make the tables match but is not original source. New splits: end each section where its data ends, not on the next unit's alignment boundary.

Parallel safety: assign disjoint TU sets. Shared headers have a single owner per batch. Merge with
3-way apply; rebuild and verify after every merge.

## 6. Engine architecture (reference)

Narrative version: `docs/HANDBOOK.md` §6. Line numbers are as of commit `eb3366bb1`; later cleanups shifted many, so locate by function name. `(inferred)` = not directly shown by code.

### 6.1 Prefixes
`ml*` Midway support lib (mem/file/error/text/timer/math) · `MB*`/`mb_*` model/blit/scene layer · `MBOX_*` model table (`mb_model.c`) · `pb*` render backend (only GX user besides blits/movies/boot) · `sce*` PS2 SDK shims (`ps2/fakelib.c`) · `G3D*` GC helpers (pads, math classes, AX voices) · `dcs*` DCS sound driver (ex-PS2 IOP module `dcs.irx`).

### 6.2 Boot (`sys/main.c` `main` :315)
`InitDolphinHardware` (:209: `DEMOInit`, spin on `DVDOpen("check.txt")`, 2D GX state, `ARInit/ARQInit/AIInit/AXInit`, `sndVoiceInit`) → `mbInitControlPads`, `padInit` → `main_init` (:509: `default_options`, `ResetClock`, `InitMemHandler`, `init_psx2` [IOP stubs + real `IOPInitSound`], `AdsAllocBuffer`, `pbLoadPalettes`, `InitErrors`, `text_init`, `MBInit`, `LoadModel("static")`, `FontInitDefault`, `LoadAudioData`, `InitControls`, `LockModels(0)`) → Sony splash → `game_init_once` (gamemain.c:2002) → `OptionsSetup`, `FontInit` → `game_init_data` (gamemain.c:2042; pdata, player models, weapons, powerups, `GauntInitWorldData`) → `LockModels(1)` → `init_attract_mode(-1)`.

### 6.3 Frame loop (`main.c` :367–462)
`pbPulseTime` → `srand` → `ClockOncePerFrame` → `LoadVU1GameLogic` (empty) → `PlayerControls` (→`ControlsUpdate`→`joyGetStatus`→`joyReadPad`→`scePadRead` shim and `sysResetService`→`PADRead`; then `ReadControls`, edge detection) → `CheckFingerLoModes` (empty) → `ScreenSaver` (also pumps `LoadGauntWorldDone(0,0)`) → `DoOptions` → `AudioQueUpdate`, `AudioPoll(1)` → [diag: `MainMenu`, `DebugCamUpdate`] / `DoLighting(0)` → `game_main` → camera (`TriggerCamUpdate` | `MBCameraUpdate` | `BossCameraUpdate`/`do_camera` | `StdCamUpdate`) → `UpdateCompass` → `MBEndFrame` → `serve_io`.
`MBEndFrame` (`mb/mb_main.c` :282): `DEMOSwapBuffers` (present previous) → busy-wait `sSeconds - LastFrame < 0x22` (34 ms ⇒ ≤ ~29.4 fps) → `pbSetupFrame`, `pbWinSetup`, `MBPsysStartFrame` → `pbResetTextures` → `pbTreeTraverse` (`pb/pb_tree.cpp` :161) → `pbRenderNode` by node type {2 model, 3 alpha marker, 4 clear, 7/8/9 sorted/dist/psys lists, 10 poly, 13 blits, 14 psys, 15 text} → `DEMODoneRender`. `SetMaxFPS` only stores.

### 6.4 Game modes (`include/game/gamemode.h`; `game_main` gamemain.c:1164)
Attract `0x8000|n`: CREDITS 0, TITLEMOVIE 1, MOVIE 2, INSTRUCT 3, SCREEN2D 4, CONTEST 5, DEMO 6, HSTABLE 7, FLYBY 8, TITLESCREEN 9, VIEWMENU A. Game `0x4000|n`: PLAYER_SELECT B, ROUND_START C, WORLD_SELECT D, GAMEMOVIE E, MAPSCREEN F, PLAY 10, VICTORY 11, SHOP 12, LEVEL_ADVANCE 13, OVER 14, ENDING 15, STATS 16, GWIZ_SPEECH 17.
Transitions set `game_mode` in: `new_attract_mode`/`init_attract_mode` (attract.c), `init_player_select` (select.c:1288), `init_shop` (shop.c:1157), `init_gamemovie` (auxscreen.c:655), `init_mapscreen` (auxscreen.c:959; starts next level load), `init_next_level` (gamemain.c:1838 → MG_ROUND_START → MG_PLAY).
MG_PLAY per frame: `world_update` (gauntworld.c), `do_items` (items.c), `do_enemies`, `enemy_update` (enemy.c), `do_players` (player.c), `ProcessEffects` (sfx.c). Exit routing by `skip_wave`, boss type, tower rules.
Worlds (`worlddatas[14]`, gauntworld.c:147): 1 castle A, 2 mount B, 3 desert C, 4 forest D, 5 temple E, 6 hell F, 7 town G, 8 battle H, 9 ice I, 10 dream J, 11 sky K, 13 tower L (hub), 12 secret S, 0 test T. Wave id = `(world<<8)|level`; tower = 0xD00.

### 6.5 Layers and GX access
game (`game world enemy boss sfx ui shop sound`) → `mb` (`MBOX_NewObject`, `MBOX_NewBlit`, `MBTreeSet*`, fonts, psys) → `pb` (`pbTreeTraverse`→`pbRenderNode`→`MBSetupObject`→`pbDrawObject` pb_objects.c:122→`pbSetDORegs` pb_objregs.cpp:1038→`sDrawGeom` :695→`sFlushSubVertBuffer` :466 `GXBegin(tri strip)`) → Dolphin GX/DEMO.
Direct GX callers (count): pb_objregs.cpp 58, sys/main.c 51, mb_blit.c 41, pb_texture.c 22, movieplayer.cpp 15, mb_poly.c 4, mb_particle.c 4, mb_main.c 2, moviestream.cpp 1.
Geometry = PS2 VIF-style packets (tags 0x69/0x6A pos, 0x6D/0x66 uv; inferred VIF UNPACK codes), CPU-lit, immediate-mode strips.
PS2 shims (`ps2/fakelib.c`): `sceOpen/sceRead` → DVD, single `StreamEntry` slot, 0x4000 window; `sceFileSize/Exists`; `scePadRead` builds DS2 report from G3D pad state; `sceGs*`, SIF, semaphores = stubs. Sound: `aud_*` (dcs_ps2.c) → `IOPHandleAudioRequest` → `IOPWorkerThread` (dcs.c:111) → ARAM (`ARQPostRequest`) + AX (`samplePlayOnVoice` bank.c:1264).
Endianness: all data LE; swapped in place by loaders (`SetupModel`, `sSetupWorldHeader`, `SetupAtreeList`, `MBSetupWad`).

### 6.6 Memory (`sys/ml_mem.c`)
`InitMemHandler` (:358) takes ~all of `DemoHeap`. `AllocMem` = bump from low end, 16-byte rounding, no free. Lock stack 8 slots: `LockMem(n)` / `FreeUnlockedMem(n)`; used slots 0 boot/static, 1 persistent game data, 2 current level; mirrored by `MBOX_LockModels`, `MBLockFonts`, `AtreeListLock`. `AllocHiMem` = top-down temporary, 128-byte aligned, released together by `ResetAllocTot`/file completion; single user (`StartFileRead` fatal if `alloctot != 0`). Pools: atree nodes/anims (`AtreeAlloc` atree.c:1157), `Effects[64]` (sfx.c), 25 `enemies`, 21 model slots, ARAM block pool (`audio/mempool.c`, ARAM 0x4000..0x9DC000), pb scratch (`pb_mem.c`). ARAM top 0x310000 = memcard swap.

### 6.7 Loading call chains
- Path: `get_path` (ml_mem.c): `/gauntlet/<dir>/<name>` + `.ps2` if no extension and not `WAD*`. Sync: `MLMReadFile`, `AllocFile`, `FileSize`, `FileExists`. Async: `StartFileRead` → `serve_io` → `do_threaded_io`, 0x8000 bytes/frame, single `finfo_list[0]`.
- Level: `GauntInitWorldData` (all `wdata/*.wad` at boot) · `LoadWorldData(wave)` (gauntworld.c:1591; chunks WRLD LEVL ENMY CAMS AUDS SNDS MAPS BCAM → `world_data`, `level_data`) · `LoadGauntWorldStart` (:629; `levels/level<name>`, `StartWorldLoad` reserves model+`worlds`+`anim`, enemy/critter reservations, `InitItems`, `LockModels(2)`) · `LoadGauntWorldDone` (:480) state machine {0 model BG start, 1 wait, 2 `LoadWorldDone` (worlds), 3/4 anim, 10–14 per enemy type (`GetEnemyDir` → `monsters/...`), 20/21 critters, 100 done}; pumped by map screen, title, screen2d, select, `ScreenSaver`; blocking wrapper `GauntLoadWorld`. Then `InitWorldInfo` (world.c:1433), `NewWorldObject`/`CreateWorldNode`, `GauntWorldInit` (gauntworld.c:1029); `init_next_level` also `AllocMBMem`, `SetupDynGrid`, `CreateDynobjGrid`, `InitCamera`, `load_player_geo`, `BGMusicStart`.
- Model: `LoadModel(name, &anim, texmods, slot)` (world/glue.c:48) → `MBOX_LoadModelFixed` (mb_model.c:647: alloc from `FileSize(objects.ngc/textures.ngc)`, read, `SetupModel` :499, `pbSetupTexture` pb_texture.c:474) + optional `anim` → `SetupAtreeList`. BG: `MBOX_BGLoadModelStart/Done` (:715) states 0–3, one model at a time. Max 21 models. Instancing: `MBOX_NewObject` → `MBOX_ReallyFindObject` (bsearch OBJDEF names; returns `(model<<16)|obj`; fallback `AAANULLOBJ`) → `MBNewObject` (mb_objects.c:429; `mbnode` 0x80). Unload: `MBOX_ResetUnlockedModels(n)`.
- Texture: `pbSetupTextures` (pb_texture.c:260): format high nibble palette type (1–2 → 4-bit, 3–4 → 8-bit; palettes 0x20/0x40/0x200/0x400 bytes precede pixels), type 0 → 16-bit; → `GX_TF_C4/C8` + RGB5A3 TLUT, or RGB5A3. TLUT regions per draw in `pbLoadTex` (LRU). Lightmaps `pbLoadLightMaps`. Name lookup `MBOX_FindTexture` (TEXDEF bsearch).
- Sound: `LoadAudioData` (audio.c:1049) · `AudioLoadBank` (:918) → `aud_load_bank` → `BankLoad` (bank.c:605) → `BankReadHeader` (:1391), `readCalls`, `readVags` (:696; stage in `AllocHiMem`, upload to ARAM). Limits 16 banks, 2048 samples, 12 channels. Play: `AudioSFX/PlayEx/...` (audio.c:1514) → AX. Streams: `AudioStreamStart`→`AudioStreamPlay` (audio.c:869) → `AdsNew/AdsOpen` (dcs.c:376) → `adsMoveFileToRaw/RawToCooked/CookedToSpu` (adstream.c:187–412), buffer 0x40000.
- Movie: `PlayVQMovie(name)` (movieplayer.cpp:1624, blocking) → `MoviePlayer::Open` (:1429; `Gauntlet/VQMovies/<name>.avi`, fallback `KnotVQ.avi`, width must be 512) → `VQCodec` → RGB565 texture → full-screen quad.
- Save: `sys/memcard.c` + `sys/cardutil.c` (worker thread). Pages 0x310000 bytes of high memory to ARAM top during card access.

### 6.8 File formats (all LE; offsets relocated on load)
| File | Layout | Code |
|---|---|---|
| WAD / text ROM | +0 u32 TOC offset, +4 u32 count; entry 0x10 `{u32 tag(4CC), u32 off, u32 size, u32 pad}` | ml_mem.c:145–217 |
| `wdata/*.wad` | WRLD, LEVL (`level_data` 0x10C, leveldata.h), ENMY, CAMS (`camera_data` 0x6C), AUDS, SNDS, MAPS, BCAM (`bosscam_data` 0x54) | gauntworld.c:1607 |
| `pdata/*.wad` | PDAT, SFXX, DAMG | psfx.c:1150 |
| `critter/*.wad` | SFXX DAMG MOVE PTRN NODE DESC TYPE ADDA | critter.c (`CritterInitHeader`) |
| `shpdata/shop.wad` | ITEM | shop.c:1923 |
| `text/*.rom` | FONT TEXT TOFF STRS LOFF LIST DEFS SDEF LDEF | btext.c:925 |
| `objects.ngc` | header 0xA0: DirName[32] 0x00, ModelName[32] 0x20, Version 0x40 (=0xF00B000D), romobj_cnt 0x44, romtex_cnt 0x48, objdef_cnt 0x4C, texdef_cnt 0x50, romobjs 0x54, romtexs 0x58, objdefs 0x5C, texdefs 0x60, subobjs 0x64, geom 0x68, obj_end 0x6C, tex_start 0x70, tex_end 0x74, texbits 0x78, lmtex_first u16 0x7C, lmtex_num u16 0x7E, texinfo 0x80. ROMOBJECT 0x40 (InvRad, BndRad, Flags, SubObjCnt, SubObj0{QWC,TexIdx,LMIdx,LodK}, SubObjPtr, DataPtr, VertCount, TriCount, IDnum, ObjDef). SUBOBJECT 8. ROMTEX 0x40 (PS2 GS layout; GC reads Format, Flags, TexBase, TexShiftIdx, Width 0x16, Height 0x18). OBJDEF 0x18 `{name[16], bndrad, s16 index, u16 nframes}`. TEXDEF 0x24 `{Name[30], s16 Index, u16 Width, u16 Height}` | mb_model.c:51–136, :499 |
| `textures.ngc` | pixels at `TexBase` from `tex_start`; palettes precede pixels | pb_texture.c |
| `anim.ps2` | `atreelist` 0x18 `{s16 natrees, s16 version, atreeinfo, s32 ntexmods, texmods, s32 npsys, psys}` (psys if version ≥ 8); atreeinfo 0x24; atreeheader 0x38; sequence 0x30; node def 0x3C; animheader 0x1C (compressed PYR/XYZ/scale keys); TexMod 0x58; WORLDPSYS 0x138 | atree.c, anim.c, anim_play.c |
| `worlds.ps2` | header 0x78 (30 words: nwobjs, wobjoffset, nctris, ctrioffset, ngridentries, gridentryoffset, ngridlistvals, gridlistoffset, gridrowoffset, worldmin[3], worldmax[3], gridsize, gridnumx, gridnumz, niteminfos, iteminfooffset, niteminsts, iteminstoffset, nlocators, locatoroffset, worldformat, animheaderoffset, nworldanims, worldanimoffset, nworldpsys, worldpsysoffset); worldobj 0x3C; coltri 0x28; GRIDROW 8; iteminfo 0x50; iteminst 0x3C; locator 0x1C; worldanim 0x10; animdata 0xA0 | world.c:1340, :1433 |
| `audio/audatps2.rom` | `SndHeader` 0x18 {numModes, numEntries, numSounds, modes, entries, sounds}; SndMode {name[16], count, SndPart[32]}; SndPart 0x124; SndBank 0x2C; SndSound 0x1C | audio.c:10–46 |
| `audio/*.vbk` | header 0x10 `{'VBNK'|'KNBV', size, type, count}` (+u32 sample count if type 0x106); call list (≤0x4FF); samples: 0x30 `VAGp` header (+0x60 DSP-ADPCM coef block for type 0x28/0x29) (inferred DSP-ADPCM) | bank.c:1391–1535 |
| `streams/*.ads` | `SShd {id, size, format, rate, channels, sizeBlock, loopStart, loopEnd}` + `SSbd {id, size}` (swapped `dhSS/dbSS` accepted); format 0x20 → per-channel 0x60 `NGCADPCMHeader` | adstream.c:1007–1050 |
| `vqmovies/*.avi` | RIFF AVI, `vids` strh/strf (BMP-style), optional `auds`; 512 px wide; VQ codec | movieplayer.cpp:1390 |
| `fonts/*.fnt` | `FontInfo` 0xC {Name, Height, Letters}; `FontLetter` 0x10 {Letter, Width, X, Y} until Letter 0; ≤0x80 (0x100 kanji) | btext.c:1295 |
| memcard file | `SaveRecord` {checksum, okay='OKAY' 0x4F4B4159, GameOpts (Xbox `struct PREFS`, 8 words), SaveFileBlock files[8] (5172 B each), dir[128]}; file size 0xFA88 | memcard.c:127, :790 |

Embedded in DOL (`config.yml` `extract:` → `assets/*.inc` → `sys/staticdata.c`): `gStaticModelData` 0x10E460 (static model objects.ngc+textures.ngc), `gStaticAnimData` 0xC0 (static anim.ps2: 2 TexMods GREENCIRCTRANS), `gDefaultFontData` 0x630 (font8x8.fnt).
Disc: root `Gauntlet/` dirs WEAPONS WDATA TITLE TEXT STATIC SONY SHPDATA SELECT POWERUPS PLAYERS PDATA MONSTERS MAPS LEVELS ITEMS GROUP1 FONTS CRITTER CREDITS AUDIO INVENTORY STREAMS VQMOVIES; plus `check.txt`, `opening.bnr`, `carddemo/`. Unreferenced on disc: `SHPDATA/ERRORS.ERR`, `BAKENGLISH.ROM`, `PS2ENGLISH.ROM`, AUDIO tool leftovers, `MONSTERS/PBOSS/*.new`.

## 7. Measurement commands

Run from repo root. Python snippets assume `G` = game TUs:

```sh
# game TUs
git ls-files 'src/game/*.c' 'src/game/*.cpp'
# R1 extern lines
grep -rhcE '^\s*extern\b' src/game | paste -sd+ | bc
# R3 fn_ helpers
grep -rhoE '\bfn_[0-9A-F]{8}\w*' src/game | sort -u | wc -l
# R4 raw offsets
grep -rhoE '\*\s*\(\s*\w+\s*\*+\s*\)\s*\(\s*\(\s*(u8|char|s8)\s*\*\s*\)' src/game | wc -l
grep -rhoE 'M2C_(FIELD|ERROR|UNK)' src/game | wc -l
# R5 unknown fields / labels
grep -rhoE '(->|\.)\s*(unk_?[0-9A-Fa-fx_]+|f[0-9a-fA-F]{1,3}|field_?(0x)?[0-9A-Fa-f]+)\b' src/game | wc -l
grep -rhoE '\blbl_[0-9A-F]{8}\b' src include | sort -u | wc -l
# R6 banners
grep -rhcE '/\* ===== .* ===== \*/' src/game | paste -sd+ | bc
# R7 alias defines (identifier values, excluding ASM and va_*)
grep -rhE '^#define\s+\w+\s+[A-Za-z_]\w*\s*$' src/game | grep -vE 'define ASM asm|define va_' | wc -l
# F1 pragma directives by kind
grep -rhoE '#pragma\s+\w+(\s+\w+)?' src/game | sort | uniq -c | sort -rn
# F4 volatile
grep -rhow volatile src/game | wc -l
# F6 GUESS
grep -rn GUESS src
```

Counts in §4 used comment-stripped source; grep counts include comments and will be slightly higher.
