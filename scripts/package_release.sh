#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
SML_ROOT="/mnt/Workspace/Antigravity/SatisfactorySpaceElevatorMOD/tools/SatisfactoryModLoader"
UPROJECT="${SML_ROOT}/FactoryGame.uproject"
RUN_UAT="/mnt/Workspace/UnrealEngineCSS/Engine/Build/BatchFiles/RunUAT.sh"
BUILD_LINUX_SH="/mnt/Workspace/UnrealEngineCSS/Engine/Build/BatchFiles/Linux/Build.sh"
DIST_DIR="${REPO_ROOT}/dist"
ARCHIVE_SRC="${SML_ROOT}/Saved/ArchivedPlugins/PEPPlus"

echo "=== [1/6] Running C++20 standalone PEPPlus math unit tests ==="
mkdir -p "${REPO_ROOT}/build"
g++ -std=c++20 -Wall -Wextra -Werror \
  -I "${REPO_ROOT}/PEPPlus/Source/PEPPlus/Public" \
  "${REPO_ROOT}/PEPPlus/Tests/test_pep_plus_math.cpp" \
  -o "${REPO_ROOT}/build/test_pep_plus_math"
"${REPO_ROOT}/build/test_pep_plus_math"

echo "=== [2/6] Validating PEPPlus .uplugin and DataForge YAML refs ==="
python3 "${SCRIPT_DIR}/verify_pep_plus.py"

echo "=== [3/6] Building PEPPlus module for Editor + Win64 (Steam/EGS) + Win64Server + LinuxServer ==="
"${BUILD_LINUX_SH}" \
  FactoryEditor Linux Development \
  -Project="${UPROJECT}" \
  -Module=PEPPlus \
  -WaitMutex

UE_WINE_MSVC="${UE_WINE_MSVC:-/home/drakkhis/.local/share/msvc-wine}" \
WINE_MSVC_SHORT_PREFIX="${SML_ROOT}" \
WINE_MSVC_SHORT_DRIVE="s" \
"${BUILD_LINUX_SH}" \
  FactoryGameSteam Win64 Shipping \
  -Project="${UPROJECT}" \
  -Module=PEPPlus \
  -WaitMutex

UE_WINE_MSVC="${UE_WINE_MSVC:-/home/drakkhis/.local/share/msvc-wine}" \
WINE_MSVC_SHORT_PREFIX="${SML_ROOT}" \
WINE_MSVC_SHORT_DRIVE="s" \
"${BUILD_LINUX_SH}" \
  FactoryGameEGS Win64 Shipping \
  -Project="${UPROJECT}" \
  -Module=PEPPlus \
  -WaitMutex

UE_WINE_MSVC="${UE_WINE_MSVC:-/home/drakkhis/.local/share/msvc-wine}" \
WINE_MSVC_SHORT_PREFIX="${SML_ROOT}" \
WINE_MSVC_SHORT_DRIVE="s" \
"${BUILD_LINUX_SH}" \
  FactoryServer Win64 Shipping \
  -Project="${UPROJECT}" \
  -Module=PEPPlus \
  -WaitMutex

"${BUILD_LINUX_SH}" \
  FactoryServer Linux Shipping \
  -Project="${UPROJECT}" \
  -Module=PEPPlus \
  -WaitMutex

echo "=== [4/6] Cooking, staging, and archiving PEPPlus for Windows, WindowsServer, LinuxServer ==="
UE_WINE_MSVC="${UE_WINE_MSVC:-/home/drakkhis/.local/share/msvc-wine}" \
WINE_MSVC_SHORT_PREFIX="${SML_ROOT}" \
WINE_MSVC_SHORT_DRIVE="s" \
"${RUN_UAT}" \
  -ScriptsForProject="${UPROJECT}" \
  PackagePlugin \
  -project="${UPROJECT}" \
  -clientconfig=Shipping \
  -serverconfig=Shipping \
  -utf8output \
  -DLCName=PEPPlus \
  -skipbuild \
  -platform=Win64 \
  -server \
  -serverplatform=Win64+Linux \
  -nocompileeditor \
  -installed \
  -merge

echo "=== [5/6] Staging stripped release archives (and separate symbols zip) to ${DIST_DIR} ==="
MOD_VERSION="$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1], encoding="utf-8"))["SemVersion"])' "${REPO_ROOT}/PEPPlus/PEPPlus.uplugin")"
mkdir -p "${DIST_DIR}"
rm -f \
  "${DIST_DIR}/PEPPlus-${MOD_VERSION}.smod" \
  "${DIST_DIR}/PEPPlus-${MOD_VERSION}-ficsit-multi-target.smod" \
  "${DIST_DIR}/PEPPlus-${MOD_VERSION}-symbols.zip"

python3 - "${ARCHIVE_SRC}" "${DIST_DIR}" "${MOD_VERSION}" << 'PYEOF'
import sys
import zipfile
from pathlib import Path

archive_src = Path(sys.argv[1])
dist_dir = Path(sys.argv[2])
mod_version = sys.argv[3]
DEBUG_EXTS = (".pdb", ".debug", ".sym")

def strip_archive(src_zip: Path, dst_smod: Path, symbols_zip: zipfile.ZipFile | None) -> tuple[int, int]:
    kept = 0
    stripped = 0
    with zipfile.ZipFile(src_zip, "r") as zin, zipfile.ZipFile(
        dst_smod, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9
    ) as zout:
        for info in zin.infolist():
            data = zin.read(info.filename)
            if info.filename.lower().endswith(DEBUG_EXTS):
                stripped += 1
                if symbols_zip is not None:
                    symbols_zip.writestr(info, data)
            else:
                zout.writestr(info, data)
                kept += 1
    return kept, stripped

win_name = f"PEPPlus-{mod_version}.smod"
mt_name = f"PEPPlus-{mod_version}-ficsit-multi-target.smod"
sym_name = f"PEPPlus-{mod_version}-symbols.zip"

with zipfile.ZipFile(
    dist_dir / sym_name, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6
) as zsym:
    k1, s1 = strip_archive(archive_src / "PEPPlus-Windows.zip", dist_dir / win_name, None)
    k2, s2 = strip_archive(archive_src / "PEPPlus.zip", dist_dir / mt_name, zsym)

print(f"Staged {win_name} ({k1} files kept, {s1} debug symbol files stripped)")
print(f"Staged {mt_name} ({k2} files kept, {s2} debug symbol files stripped -> {sym_name})")
PYEOF

echo "=== [6/6] Verifying staged release archives in ${DIST_DIR} ==="
python3 "${SCRIPT_DIR}/verify_pep_plus.py" --verify-dist
echo "Done. PEPPlus release archives verified in ${DIST_DIR}."
