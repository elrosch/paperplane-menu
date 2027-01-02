#!/usr/bin/env python3
"""RetroArch and the libretro cores of a chip from PaperPlane's build cache into this repository's out/, where the
packer (scripts/make_frontend.py), scripts/make_ra_defaults.sh and the tests take them. Run with:
python3 -I scripts/stage_packages.py [--platform rk3326|h700|a133p] [--only retroarch|cores]

They are PaperPlane's packages (its packages/retroarch, packages/libretro-*), built per chip by its tools/pkg.py. Each
output is copied into out/ (an APFS clone), built first when the cache lacks it, and refused unless it is as its lock
in PaperPlane's locks/ says:
  --platform rk3326  out/retroarch/retroarch and out/cores/*.so (the A10 Mini V4 and the R36S; the default)
  --platform h700    out/h700-retroarch/retroarch and out/h700-cores/*.so (every H700 handheld)
  --platform a133p   out/a133p-retroarch/retroarch and out/a133p-cores/*.so (the TrimUI Brick)
with a core's files for the image's system folder (SYSTEM_FILES) in out/system-files or out/h700-system-files,
and a system's standalone emulator (STANDALONE: PPSSPP's, PaperPlane's ppsspp-standalone) in out/standalone or
out/h700-standalone.
The cores are those of the chip's systems (src/core/systems.h). Environment: PAPERPLANE_BASE (default ../paperplane),
and PaperPlane's PP_CACHE, PP_DL and PP_OFFLINE."""
import argparse
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from systems_list import chip_cores  # noqa: E402  the chips' lists (src/core/systems.h)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASE = os.path.abspath(os.environ.get("PAPERPLANE_BASE") or os.path.join(ROOT, "..", "paperplane"))
# Where each chip's RetroArch and cores go in out/ (the folders the packer and the tests read).
OUT = {"rk3326": ("out/retroarch", "out/cores"), "h700": ("out/h700-retroarch", "out/h700-cores"),
       "a133p": ("out/a133p-retroarch", "out/a133p-cores")}
# Cores that a chip's folder leaves out (the menu offers an emulator only when its core is there): the A133P has no
# build of the ARQ Game Boy Advance and Super Nintendo cores.
LEFT_OUT = {"a133p": ("arq_gba_libretro.so", "arq_snes_libretro.so")}
# Each core file and PaperPlane's package that builds it, in the order the packer puts them in a zip.
CORES = [("gpsp_libretro.so", "libretro-gpsp"), ("gambatte_libretro.so", "libretro-gambatte"),
         ("fceumm_libretro.so", "libretro-fceumm"), ("snes9x_libretro.so", "libretro-snes9x"),
         ("pcsx_rearmed_libretro.so", "libretro-pcsx-rearmed"), ("picodrive_libretro.so", "libretro-picodrive"),
         ("mgba_libretro.so", "libretro-mgba"), ("mednafen_pce_fast_libretro.so", "libretro-beetle-pce-fast"),
         ("race_libretro.so", "libretro-race"), ("fake08_libretro.so", "libretro-fake08"),
         ("pokemini_libretro.so", "libretro-pokemini"), ("mednafen_wswan_libretro.so", "libretro-beetle-wswan"),
         ("potator_libretro.so", "libretro-potator"), ("fbneo_libretro.so", "libretro-fbneo"),
         ("stella_libretro.so", "libretro-stella"), ("handy_libretro.so", "libretro-handy"),
         ("parallel_n64_libretro.so", "libretro-parallel-n64"), ("flycastvl_libretro.so", "libretro-flycastvl"),
         ("ppsspp_libretro.so", "libretro-ppsspp"), ("arq_gba_libretro.so", "libretro-arqgba"),
         ("arq_snes_libretro.so", "libretro-arqsnes"), ("mednafen_supafaust_libretro.so", "libretro-supafaust"),
         ("mupen64plus_next_libretro.so", "libretro-mupen64plus-next"), ("puae2021_libretro.so", "libretro-puae2021"),
         ("arq_m68k_libretro.so", "libretro-arqm68k"), ("dsperate_libretro.so", "libretro-dsperate"),
         ("arq_nds_libretro.so", "libretro-arqnds"), ("swanstation_libretro.so", "libretro-swanstation")]
CORE_ORDER = [f for f, _ in CORES]
CORE_PACKAGE = dict(CORES)
# The name each core gives RetroArch (retro_get_system_info's library_name): RetroArch looks for the core's own
# shader preset, overrides and remaps in a folder of that name, and the menu keeps the core's states in one
# (src/core/emulators.c has the same table). tests/run_core_names.sh loads every packed core and
# checks this table.
CORE_LIBRARY_NAME = {"gpsp_libretro.so": "gpSP", "gambatte_libretro.so": "Gambatte", "fceumm_libretro.so": "FCEUmm",
                     "snes9x_libretro.so": "Snes9x", "pcsx_rearmed_libretro.so": "PCSX-ReARMed",
                     "picodrive_libretro.so": "PicoDrive", "mgba_libretro.so": "mGBA",
                     "mednafen_pce_fast_libretro.so": "Beetle PCE Fast", "race_libretro.so": "RACE",
                     "fake08_libretro.so": "fake-08", "pokemini_libretro.so": "PokeMini",
                     "mednafen_wswan_libretro.so": "Beetle WonderSwan", "potator_libretro.so": "Potator",
                     "fbneo_libretro.so": "FinalBurn Neo", "stella_libretro.so": "Stella", "handy_libretro.so": "Handy",
                     "parallel_n64_libretro.so": "ParaLLEl N64", "flycastvl_libretro.so": "Flycast",
                     "ppsspp_libretro.so": "PPSSPP", "arq_gba_libretro.so": "arqGBA",
                     "arq_snes_libretro.so": "arqSNES", "mednafen_supafaust_libretro.so": "Beetle Supafaust",
                     "mupen64plus_next_libretro.so": "Mupen64Plus-Next", "puae2021_libretro.so": "PUAE 2021",
                     "arq_m68k_libretro.so": "arqM68K", "dsperate_libretro.so": "DSperate",
                     "arq_nds_libretro.so": "arqNDS", "swanstation_libretro.so": "SwanStation"}
# A core's files for the image's system folder, from its package: the archive, staged into the chip's SYSTEM_OUT, whose
# files the packer puts under system/ (/frontend/paperplane/system on the image). FinalBurn Neo's: its sets' names and
# high score file (the menu's setnames.c, main.c hiscore_file); PPSSPP's: RetroArch's system folder for PSP (systems.c
# pp_system_dir).
SYSTEM_FILES = {"fbneo_libretro.so": "fbneo-system.tar", "ppsspp_libretro.so": "ppsspp-system.tar"}
SYSTEM_OUT = {"rk3326": "out/system-files", "h700": "out/h700-system-files", "a133p": "out/a133p-system-files"}
# A system's standalone emulator, by the core of that system: its package and its archive, staged into the chip's
# STANDALONE_OUT, whose files the packer puts under its folder (ppsspp-standalone/: /frontend/paperplane/ppsspp-standalone
# on the image; the menu's src/features/psp_sa.h). The program in it is executable. Not ppsspp/: RetroArch's PPSSPP core
# has its preset folder PPSSPP/ beside it (make_frontend.py), the same name to a case-insensitive build host. A chip
# without a STANDALONE_OUT has none: the A133P, whose GPU has only a Vulkan driver of its own.
STANDALONE = {"ppsspp_libretro.so": ("ppsspp-standalone", "ppsspp-standalone.tar", "ppsspp-standalone/",
                                    "ppsspp-standalone/PPSSPPSDL")}
STANDALONE_OUT = {"rk3326": "out/standalone", "h700": "out/h700-standalone"}


class StageError(Exception):
    pass


def pkg():
    """PaperPlane's tools/pkg.py, imported from PAPERPLANE_BASE."""
    tools = os.path.join(BASE, "tools")
    if not os.path.isfile(os.path.join(tools, "pkg.py")):
        raise StageError(f"no PaperPlane checkout at {BASE} (PAPERPLANE_BASE): its tools/pkg.py builds RetroArch and "
                         "the cores")
    if tools not in sys.path:
        sys.path.insert(0, tools)
    import pkg as module  # noqa: E402
    return module


def cores_of(chip):
    """The core files of the chip's systems, in CORE_ORDER."""
    need = [c for c in chip_cores(chip) if c not in LEFT_OUT.get(chip, ())]
    unknown = [c for c in need if c not in CORE_PACKAGE]
    if unknown:
        raise StageError(f"{unknown}: no PaperPlane package for these cores (stage_packages.py CORES)")
    return [c for c in CORE_ORDER if c in need]


def standalone_cores(chip):
    """The chip's cores whose system has a standalone emulator."""
    return [c for c in cores_of(chip) if c in STANDALONE] if chip in STANDALONE_OUT else []


def wanted(chip, only=None):
    """[(the file's name in out/, PaperPlane's target, its output)] for the chip."""
    ra_dir, cores_dir = OUT[chip]
    out = []
    if only in (None, "retroarch"):
        out.append((os.path.join(ra_dir, "retroarch"), f"retroarch:{chip}", "retroarch"))
    if only in (None, "cores"):
        out += [(os.path.join(cores_dir, c), f"{CORE_PACKAGE[c]}:{chip}", c) for c in cores_of(chip)]
        out += [(os.path.join(SYSTEM_OUT[chip], SYSTEM_FILES[c]), f"{CORE_PACKAGE[c]}:{chip}", SYSTEM_FILES[c])
                for c in cores_of(chip) if c in SYSTEM_FILES]
        out += [(os.path.join(STANDALONE_OUT[chip], STANDALONE[c][1]), f"{STANDALONE[c][0]}:{chip}", STANDALONE[c][1])
                for c in standalone_cores(chip)]
    return out


def standalone_archives(chip):
    """[(the archive's path in out/, its folder in the zip, its program's path in the zip)] for the chip's systems that
    have a standalone emulator."""
    return [(os.path.join(STANDALONE_OUT[chip], STANDALONE[c][1]), STANDALONE[c][2], STANDALONE[c][3])
            for c in standalone_cores(chip)]


def system_archives(chip):
    """[(the archive's path in out/, its core)] for the chip's cores that have files for the system folder."""
    return [(os.path.join(SYSTEM_OUT[chip], SYSTEM_FILES[c]), c) for c in cores_of(chip) if c in SYSTEM_FILES]


def pins(chip):
    """{"retroarch": sha256, "cores/<file>": sha256, "system-files/<archive>": sha256, "standalone/<archive>": sha256} for
    the chip: PaperPlane's locks (the packer's check)."""
    p = pkg()
    out = {}
    for rel, target, output in wanted(chip):
        lock = p.locks(target, BASE).get(output)
        if not lock:
            raise StageError(f"{target} {output}: no lock in PaperPlane's locks/")
        if output == "retroarch":
            out["retroarch"] = lock[0]
        elif output in [v[1] for v in STANDALONE.values()]:
            out["standalone/" + output] = lock[0]
        else:
            out[("system-files/" if output in SYSTEM_FILES.values() else "cores/") + output] = lock[0]
    return out


def sources(chip):
    """{name: {repo, commit, licence}} of the packages' sources, for frontend.json "source": RetroArch's, then each
    core's (and its submodules'), by the names the menu's pins had."""
    import json
    out = {}
    targets = ["retroarch"] + [CORE_PACKAGE[c] for c in cores_of(chip)] + [STANDALONE[c][0] for c in standalone_cores(chip)]
    for name in targets:
        with open(os.path.join(BASE, "packages", name, "package.json")) as fh:
            recipe = json.load(fh)
        for s in recipe.get("sources") or [recipe["source"]]:
            key = "retroarch" if name == "retroarch" else s["name"]
            out[key] = {"repo": s["repo"], "commit": s["commit"], "licence": s.get("licence", recipe["licence"])}
    return out


def clone(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    tmp = dst + ".pp-new"
    if os.path.exists(tmp):
        os.unlink(tmp)
    if sys.platform == "darwin" and subprocess.run(["cp", "-c", src, tmp], capture_output=True).returncode == 0:
        pass
    else:
        shutil.copyfile(src, tmp)
    os.chmod(tmp, 0o755 if os.path.basename(dst) == "retroarch" else 0o644)
    os.replace(tmp, dst)


def stage(chip, only=None):
    p = pkg()
    for rel, target, output in wanted(chip, only):
        try:
            entry = p.ensure(target, BASE)
            bad = p.check_locks(target, entry, BASE)
        except (p.PkgError, p.sdk.SdkError, p.fetch.FetchError) as exc:
            raise StageError(f"{target}: {exc}") from None
        if bad:
            raise StageError("; ".join(bad))
        clone(os.path.join(entry, output), os.path.join(ROOT, rel))
        print(f"{rel} {target} {os.path.basename(entry)[:12]}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--platform", choices=sorted(OUT), default="rk3326")
    ap.add_argument("--only", choices=("retroarch", "cores"))
    args = ap.parse_args()
    try:
        stage(args.platform, args.only)
    except StageError as exc:
        sys.exit(f"stage_packages: {exc}")


if __name__ == "__main__":
    main()
