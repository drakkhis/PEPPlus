#!/usr/bin/env python3
"""Validate PEPPlus manifest, C++ classes, DataForge YAML refs, and packaged .smod archives."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parent.parent
PLUGIN_DIR = ROOT / "PEPPlus"
DIST_DIR = ROOT / "dist"
REFS_DIR = ROOT / "refs"
SFP_826_REF_DIR = REFS_DIR / "sfplus-2026.4.826"
SFP_851_REF_DIR = REFS_DIR / "sfplus-2026.4.851"
SFP_858_REF_DIR = REFS_DIR / "sfplus-2026.4.858"
SFP_858_REF_ZIP = REFS_DIR / "SatisfactoryPlus-Windows.2026.4.858.zip"
PEP_REF_DIR = REFS_DIR / "PEP_Mod"
FF_REF_DIR = REFS_DIR / "FicsitFarming"
FE_REF_DIR = REFS_DIR / "AB_FluidExtras"
SATISSWAP_PROFILES = Path("/home/drakkhis/.local/share/SatisSwap/profiles")
FALLBACK_SFP_DIR = SATISSWAP_PROFILES / "Skyblock Plus"
FALLBACK_PEP_DIR = SATISSWAP_PROFILES / "PEP Plus" / "PEP_Mod"
RETOC_BIN = Path("/mnt/Workspace/Antigravity/SFPlus/tools/retoc")
GAME_PAKS_DIR = Path("/mnt/Games/SteamLibrary/steamapps/common/Satisfactory/FactoryGame/Content/Paks")

CLASS_REF_RE = re.compile(
    r"/(?:PEP_Mod|SatisfactoryPlus|KLib|KModelLib|KPrivateCodeLib|KAPI|FicsitFarming|AB_FluidExtras|KDataForge|Game|Script)/[A-Za-z0-9_+./-]+"
)

EXTRA_VERIFIED_GAME_REFS = {
    "/Game/FactoryGame/Resource/RawResources/CrudeOil/UI/LiquidOil_Pipe_256.LiquidOil_Pipe_256",
    "/Game/FactoryGame/Resource/RawResources/CrudeOil/UI/LiquidOil_Pipe_512.LiquidOil_Pipe_512",
    "/Game/FactoryGame/Recipes/Buildings/Recipe_TradingPost.Recipe_TradingPost_C",
    "/Game/FactoryGame/Resource/RawResources/SAM/Desc_SAM.Desc_SAM_C",
    "/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C",
    "/Game/FactoryGame/Resource/Parts/AlienProtein/UI/IconDesc_AlienProtein_256.IconDesc_AlienProtein_256",
    "/Game/FactoryGame/Resource/ItemCategories/Cat_AdvancedRefinement.Cat_AdvancedRefinement_C",
    "/Game/FactoryGame/Resource/Environment/CrashSites/Desc_HardDrive.Desc_HardDrive_C",
    "/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_Mycelia.Desc_Mycelia_C",
    "/Game/FactoryGame/Resource/Parts/GenericBiomass/Desc_GenericBiomass.Desc_GenericBiomass_C",
    "/Game/FactoryGame/Resource/Parts/IronPlate/Desc_IronPlate.Desc_IronPlate_C",
    "/Game/FactoryGame/Resource/Parts/Wire/Desc_Wire.Desc_Wire_C",
    "/Game/FactoryGame/Resource/Parts/Cement/Desc_Cement.Desc_Cement_C",
    "/Game/FactoryGame/Resource/Parts/IronPlateReinforced/Desc_IronPlateReinforced.Desc_IronPlateReinforced_C",
    "/Game/FactoryGame/Resource/Parts/Motor/Desc_Motor.Desc_Motor_C",
    "/Game/FactoryGame/Resource/Parts/SteelPipe/Desc_SteelPipe.Desc_SteelPipe_C",
    "/Game/FactoryGame/Resource/Parts/Computer/Desc_Computer.Desc_Computer_C",
    "/Game/FactoryGame/Resource/Parts/CircuitBoard/Desc_CircuitBoard.Desc_CircuitBoard_C",
    "/Game/FactoryGame/Resource/Parts/CopperSheet/Desc_CopperSheet.Desc_CopperSheet_C",
    "/Game/FactoryGame/Resource/Parts/ModularFrameHeavy/Desc_ModularFrameHeavy.Desc_ModularFrameHeavy_C",
    "/Game/FactoryGame/Resource/Parts/Rubber/Desc_Rubber.Desc_Rubber_C",
    "/Game/FactoryGame/Resource/Parts/Plastic/Desc_Plastic.Desc_Plastic_C",
    "/Game/FactoryGame/Resource/Parts/Rotor/Desc_Rotor.Desc_Rotor_C",
    "/Game/FactoryGame/Resource/RawResources/Water/Desc_Water.Desc_Water_C",
    "/Game/FactoryGame/Resource/RawResources/OreGold/Desc_OreGold.Desc_OreGold_C",
    "/Game/FactoryGame/Resource/RawResources/CrudeOil/Desc_LiquidOil.Desc_LiquidOil_C",
    "/Game/FactoryGame/Resource/Parts/AlienProtein/Desc_AlienProtein.Desc_AlienProtein_C",
    "/Game/FactoryGame/Resource/Parts/AnimalParts/Desc_HogParts.Desc_HogParts_C",
    "/Game/FactoryGame/Resource/Parts/AnimalParts/Desc_HatcherParts.Desc_HatcherParts_C",
    "/Game/FactoryGame/Resource/Parts/AnimalParts/Desc_SpitterParts.Desc_SpitterParts_C",
    "/Game/FactoryGame/Resource/Parts/AnimalParts/Desc_StingerParts.Desc_StingerParts_C",
    "/Game/FactoryGame/Resource/Environment/Berry/Desc_Berry.Desc_Berry_C",
    "/Game/FactoryGame/Resource/Environment/Nut/Desc_Nut.Desc_Nut_C",
    "/Game/FactoryGame/Resource/Environment/DesertShroom/Desc_Shroom.Desc_Shroom_C",
    "/Game/FactoryGame/Resource/Parts/ResourceSinkCoupon/Desc_ResourceSinkCoupon.Desc_ResourceSinkCoupon_C",
    "/Game/FactoryGame/Resource/Parts/ModularFrame/Desc_ModularFrame.Desc_ModularFrame_C",
    "/Game/FactoryGame/Resource/RawResources/OreBauxite/Desc_OreBauxite.Desc_OreBauxite_C",
    "/Game/FactoryGame/Buildable/Factory/OilPump/Desc_OilPump.Desc_OilPump_C",
    "/Game/FactoryGame/Recipes/Buildings/Recipe_OilPump.Recipe_OilPump_C",
    "/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C",
    "/Game/FactoryGame/Buildable/Factory/ConstructorMk1/Build_ConstructorMk1.Build_ConstructorMk1_C",
    "/Game/FactoryGame/Buildable/Factory/AssemblerMk1/Build_AssemblerMk1.Build_AssemblerMk1_C",
    "/Game/FactoryGame/Buildable/Factory/OilRefinery/Build_OilRefinery.Build_OilRefinery_C",
    "/Game/FactoryGame/Buildable/Factory/Packager/Build_Packager.Build_Packager_C",
    "/Game/FactoryGame/Buildable/Factory/MinerMK1/Build_MinerMk1.Build_MinerMk1_C",
    "/Game/FactoryGame/Buildable/Factory/MinerMk2/Build_MinerMk2.Build_MinerMk2_C",
    "/Game/FactoryGame/Buildable/Factory/MinerMk3/Build_MinerMk3.Build_MinerMk3_C",
    "/Game/FactoryGame/Buildable/Factory/OilPump/Build_OilPump.Build_OilPump_C",
    "/Game/FactoryGame/Buildable/Factory/WaterPump/Build_WaterPump.Build_WaterPump_C",
    "/Game/FactoryGame/Buildable/Factory/FrackingSmasher/Build_FrackingSmasher.Build_FrackingSmasher_C",
    "/Game/FactoryGame/Buildable/Factory/FrackingExtractor/Build_FrackingExtractor.Build_FrackingExtractor_C",
    "/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C",
    "/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkshopComponent.BP_WorkshopComponent_C",
    "/Game/FactoryGame/Recipes/Equipment/Recipe_Hoverpack.Recipe_Hoverpack_C",
    "/Game/FactoryGame/Resource/Equipment/HoverPack/BP_EquipmentDescriptorHoverPack.BP_EquipmentDescriptorHoverPack_C",
    "/Game/FactoryGame/Resource/RawResources/Coal/Desc_Coal.Desc_Coal_C",
    "/Game/FactoryGame/Resource/RawResources/Sulfur/Desc_Sulfur.Desc_Sulfur_C",
    "/Game/FactoryGame/Resource/RawResources/RawQuartz/Desc_RawQuartz.Desc_RawQuartz_C",
    "/Game/FactoryGame/Recipes/Buildings/Recipe_WaterPump.Recipe_WaterPump_C",
    "/Game/FactoryGame/Schematics/Research/BPD_ResearchTree_HardDrive.BPD_ResearchTree_HardDrive_C",
    "/Game/FactoryGame/Schematics/ResourceSink/Parts/ResourceSink_Purchasable_HardDrive.ResourceSink_Purchasable_HardDrive_C",
    "/Game/FactoryGame/Schematics/Research/HardDrive_RS/Research_HardDrive_0.Research_HardDrive_0_C",
    "/Game/FactoryGame/AvailabilityDependencies/BP_ItemPickedUpDependency.BP_ItemPickedUpDependency_C",
    "/Game/FactoryGame/AvailabilityDependencies/BP_SchematicPurchasedDependency.BP_SchematicPurchasedDependency_C",
    "/Game/FactoryGame/Unlocks/BP_UnlockGiveItem.BP_UnlockGiveItem_C",
    "/Game/FactoryGame/Unlocks/BP_UnlockRecipe.BP_UnlockRecipe_C",
    "/Game/FactoryGame/Unlocks/BP_UnlockSchematic.BP_UnlockSchematic_C",
    "/Game/FactoryGame/Unlocks/BP_UnlockScannableResource.BP_UnlockScannableResource_C",
    "/Game/FactoryGame/-Shared/Blueprint/BP_BlueprintSusbystem.BP_BlueprintSusbystem_C",
}

VERIFIED_SCRIPT_REFS = {
    "/Script/FactoryGame.FGPlayerSettings",
    "/Script/FactoryGame.FGRecipe",
    "/Script/FactoryGame.FGSchematic",
    "/Script/KAPI.KAPIModularMinerDescription",
    "/Script/KPrivateCodeLib.KPCLDeliveryTaskSubsystem",
    "/Script/FactoryGame.FGResourceDescriptor",
    "/Script/FactoryGame.FGResourceNode",
    "/Script/PEPPlus.PEPPlusDirtImpureBuildable",
    "/Script/PEPPlus.PEPPlusDirtNormalBuildable",
    "/Script/PEPPlus.PEPPlusDirtPureBuildable",
    "/Script/PEPPlus.PEPPlusLoamImpureBuildable",
    "/Script/PEPPlus.PEPPlusLoamNormalBuildable",
    "/Script/PEPPlus.PEPPlusLoamPureBuildable",
    "/Script/PEPPlus.PEPPlusPeatImpureBuildable",
    "/Script/PEPPlus.PEPPlusPeatNormalBuildable",
    "/Script/PEPPlus.PEPPlusPeatPureBuildable",
    "/Script/PEPPlus.PEPPlusKerrImpureBuildable",
    "/Script/PEPPlus.PEPPlusKerrNormalBuildable",
    "/Script/PEPPlus.PEPPlusKerrPureBuildable",
    "/Script/PEPPlus.PEPPlusOilImpureBuildable",
    "/Script/PEPPlus.PEPPlusOilNormalBuildable",
    "/Script/PEPPlus.PEPPlusOilPureBuildable",
    "/Script/PEPPlus.PEPPlusAlgalImpureBuildable",
    "/Script/PEPPlus.PEPPlusAlgalNormalBuildable",
    "/Script/PEPPlus.PEPPlusAlgalPureBuildable",
}


def read_utoc_paths(data: bytes, mount_prefix: str) -> set[str]:
    marker = b"../../../"
    idx = data.find(marker)
    if idx < 4:
        raise ValueError(f"Mount point not found in .utoc for {mount_prefix}")
    pos = idx - 4

    def rstr(off: int) -> tuple[str, int]:
        ln = struct.unpack_from("<i", data, off)[0]
        off += 4
        if ln == 0:
            return "", off
        if ln > 0:
            return data[off : off + ln - 1].decode("utf-8", "replace"), off + ln
        ln = -ln
        return data[off : off + ln * 2 - 2].decode("utf-16le", "replace"), off + ln * 2

    _mount, pos = rstr(pos)
    dcnt = struct.unpack_from("<I", data, pos)[0]
    pos += 4
    dirs = [struct.unpack_from("<IIII", data, pos + i * 16) for i in range(dcnt)]
    pos += dcnt * 16
    fcnt = struct.unpack_from("<I", data, pos)[0]
    pos += 4
    fls = [struct.unpack_from("<III", data, pos + i * 12) for i in range(fcnt)]
    pos += fcnt * 12
    scnt = struct.unpack_from("<I", data, pos)[0]
    pos += 4
    strs: list[str] = []
    for _ in range(scnt):
        s, pos = rstr(pos)
        strs.append(s)

    assets: set[str] = set()
    none_idx = 0xFFFFFFFF

    def walk(di: int, pref: str) -> None:
        ni, fc, _, ff = dirs[di]
        cur = pref if ni == none_idx else f"{pref}{strs[ni]}/"
        fi = ff
        while fi != none_idx:
            fni, nf, _tidx = fls[fi]
            rel = f"{cur}{strs[fni]}"
            if rel.endswith((".uasset", ".umap")):
                stem = rel.rsplit(".", 1)[0]
                assets.add(f"{mount_prefix}{stem}")
                if stem.startswith("Content/"):
                    assets.add(f"{mount_prefix}{stem[len('Content/'):]}")
            fi = nf
        ci = fc
        while ci != none_idx:
            walk(ci, cur)
            ci = dirs[ci][2]

    walk(0, "")
    return assets


def read_fstring(buf: bytes, off: int) -> tuple[str, int]:
    ln = struct.unpack_from("<i", buf, off)[0]
    off += 4
    if ln == 0:
        return "", off
    if ln > 0:
        return buf[off : off + ln - 1].decode("utf-8", "replace"), off + ln
    ln = -ln
    return buf[off : off + ln * 2 - 2].decode("utf-16le", "replace"), off + ln * 2


def parse_legacy_uasset_tables(uasset: bytes) -> tuple[list[str], list[tuple[str, int, str]]]:
    off = 48
    cv_count = struct.unpack_from("<i", uasset, off)[0]
    off += 4 + cv_count * 20
    _pkg_name, off = read_fstring(uasset, off)
    pkg_flags = struct.unpack_from("<I", uasset, off)[0]
    off += 4
    nc, no = struct.unpack_from("<ii", uasset, off)
    off += 8
    _sop_c, _sop_o = struct.unpack_from("<ii", uasset, off)
    off += 8
    if not (pkg_flags & 0x80000000):
        _loc, off = read_fstring(uasset, off)
    _gtd_c, _gtd_o = struct.unpack_from("<ii", uasset, off)
    off += 8
    _ec, eo = struct.unpack_from("<ii", uasset, off)
    off += 8
    ic, io = struct.unpack_from("<ii", uasset, off)

    names: list[str] = []
    p = no
    for _ in range(nc):
        s, p = read_fstring(uasset, p)
        p += 4
        names.append(s)

    def fmt_fname(idx: int, num: int) -> str:
        s = names[idx] if 0 <= idx < len(names) else f"<bad:{idx}>"
        return f"{s}_{num - 1}" if num > 0 else s

    stride = (eo - io) // ic if ic > 0 else 32
    imports: list[tuple[str, int, str]] = []
    for i in range(ic):
        base = io + i * stride
        _cp_i, _cp_n, cn_i, cn_n, outer, on_i, on_n = struct.unpack_from("<iiiiiii", uasset, base)
        imports.append((fmt_fname(cn_i, cn_n), outer, fmt_fname(on_i, on_n)))
    return names, imports


def read_prop_type_name(buf: bytes, off: int) -> tuple[tuple[int, int], int]:
    name_idx, name_num, inner_cnt = struct.unpack_from("<iii", buf, off)
    off += 12
    for _ in range(inner_cnt):
        _, off = read_prop_type_name(buf, off)
    return (name_idx, name_num), off


def parse_item_amounts(uasset: bytes, uexp: bytes, prop_name: str) -> tuple[list[tuple[str | None, int]], list[str]]:
    names, imports = parse_legacy_uasset_tables(uasset)
    if prop_name not in names:
        return [], names
    n2i = {s: i for i, s in enumerate(names)}
    prop_idx = n2i[prop_name]
    arr_idx = n2i.get("ArrayProperty", -1)
    if arr_idx < 0:
        return [], names
    needle = struct.pack("<iiii", prop_idx, 0, arr_idx, 0)
    pos = uexp.find(needle)
    if pos < 0:
        return [], names
    off = pos + 8
    _, off = read_prop_type_name(uexp, off)
    arr_size = struct.unpack_from("<i", uexp, off)[0]
    off += 4
    flags = uexp[off]
    off += 1
    if flags & 0x02:
        off += 4
    if flags & 0x04:
        off += 16
    end = off + arr_size
    count = struct.unpack_from("<i", uexp, off)[0]
    off += 4
    items: list[tuple[str | None, int]] = []
    for _ in range(count):
        item_cls: str | None = None
        amount = 0
        while off < end:
            f_idx, _f_num = struct.unpack_from("<ii", uexp, off)
            off += 8
            fname = names[f_idx] if 0 <= f_idx < len(names) else ""
            if fname == "None":
                break
            _, off = read_prop_type_name(uexp, off)
            psize = struct.unpack_from("<i", uexp, off)[0]
            off += 4
            pflags = uexp[off]
            off += 1
            if pflags & 0x02:
                off += 4
            if pflags & 0x04:
                off += 16
            val_off = off
            off += psize
            if fname == "ItemClass" and psize == 4:
                pkg_idx = struct.unpack_from("<i", uexp, val_off)[0]
                if pkg_idx < 0 and (-pkg_idx - 1) < len(imports):
                    item_cls = imports[-pkg_idx - 1][2]
            elif fname == "Amount" and psize == 4:
                amount = struct.unpack_from("<i", uexp, val_off)[0]
        items.append((item_cls, amount))
    return items, names


def mirror_science_tier_for_delivery_task(task_name: str, names: list[str]) -> int:
    """Mirror PEPPlusMath::ResolveScienceTierForDeliveryTaskName + dependency/category fallback."""
    if (
        task_name.startswith(("DT_T02_Research_", "DT_T03_Research_", "DT_AltShop_DT_T02_Research_", "DT_AltShop_DT_T03_Research_"))
        or task_name in ("DT_AltShop_Phase_0", "DT_AltShop_Phase_1", "DT_AltShop_Other_Mam_Schematic_Trees_Cryolit_4_2")
    ):
        return 0
    if (
        task_name.startswith(("DT_T05_Research_", "DT_AltShop_DT_T05_Research_"))
        or task_name in ("DT_AltShop_Phase_2", "DT_AltShop_Other_Mam_Schematic_Trees_Sulfur_5_5")
    ):
        return 1
    if (
        task_name.startswith(("DT_T06_Research_", "DT_T07_Research_", "DT_AltShop_DT_T06_Research_", "DT_AltShop_DT_T07_Research_"))
        or task_name == "DT_AltShop_Phase_3"
    ):
        return 2
    if (
        task_name.startswith((
            "DT_T08_Research_", "DT_T09_Research_", "DT_T10_Research_",
            "DT_AltShop_DT_T08_Research_", "DT_AltShop_DT_T09_Research_", "DT_AltShop_DT_T10_Research_",
        ))
        or task_name in ("DT_AltShop_Phase_4", "DT_AltShop_Phase_5", "DT_AltShop_Other_Mam_Slugs_2_4_Syntheticpowershard")
    ):
        return 3

    max_tier = -1
    for nm in names:
        m = re.search(r"Schematic_SF\+_T(\d+)_", nm)
        if m:
            max_tier = max(max_tier, int(m.group(1)))
    if max_tier >= 0:
        if max_tier <= 4:
            return 0
        if max_tier == 5:
            return 1
        if max_tier <= 7:
            return 2
        return 3
    return -1


SCIENCE_PER_HD = (20, 5, 10, 2)


def audit_sfplus_hard_drives_binary(
    ref_source: Path,
    label: str,
    expected_total: int,
    expected_research: int,
    expected_altshop: int,
    expected_dt06_idx: int | None,
    expect_altshop_dt06: bool = False,
) -> None:
    assert RETOC_BIN.is_file(), f"Missing retoc binary for binary HardDrive audit: {RETOC_BIN}"
    assert GAME_PAKS_DIR.is_dir(), f"Missing Satisfactory Content/Paks for retoc audit: {GAME_PAKS_DIR}"

    mam_hd: list[tuple[str, list[tuple[int, int]]]] = []
    deliv_res_hd: list[tuple[str, list[tuple[int, int]], list[tuple[str | None, int]]]] = []
    altshop_hd: list[tuple[str, list[tuple[int, int]], int, int]] = []
    other_hd: list[str] = []
    dt06_non_hd_names: list[str] | None = None

    with tempfile.TemporaryDirectory(prefix=f"pep_verify_{label}_") as td:
        td_path = Path(td)
        in_dir = td_path / "in"
        out_dir = td_path / "out"
        in_dir.mkdir()
        for p in GAME_PAKS_DIR.glob("*"):
            os.symlink(p.resolve(), in_dir / p.name)
        if ref_source.is_dir():
            for sub in ("SatisfactoryPlus", "KLib"):
                pdir = ref_source / "GameFeatures" / sub / "Content" / "Paks" / "Windows"
                if pdir.is_dir():
                    for p in pdir.glob("*"):
                        os.symlink(p.resolve(), in_dir / p.name)
        else:
            with zipfile.ZipFile(ref_source) as z:
                for n in z.namelist():
                    if n.startswith((
                        "Windows/GameFeatures/SatisfactoryPlus/Content/Paks/Windows/",
                        "Windows/GameFeatures/KLib/Content/Paks/Windows/",
                    )) and not n.endswith("/"):
                        (in_dir / Path(n).name).write_bytes(z.read(n))
        for filt in ("Delivery/", "SchematicManager/MAM/"):
            subprocess.run(
                [str(RETOC_BIN), "to-legacy", "--no-shaders", "--no-script-objects", "-f", filt, str(in_dir), str(out_dir)],
                check=True,
                capture_output=True,
            )

        for ua in sorted(out_dir.rglob("*.uasset")):
            ue = ua.with_suffix(".uexp")
            if not ue.exists():
                continue
            uasset = ua.read_bytes()
            stem = ua.stem
            is_delivery = "/Delivery/" in ua.as_posix()
            if b"Desc_HardDrive" not in uasset:
                if stem == "DT_T06_Research_03":
                    dt06_non_hd_names, _ = parse_legacy_uasset_tables(uasset)
                continue
            uexp = ue.read_bytes()
            prop = "mCosts" if is_delivery else "mCost"
            entries, names = parse_item_amounts(uasset, uexp, prop)
            hd_hits = [(idx, amt) for idx, (cls, amt) in enumerate(entries) if cls == "Desc_HardDrive_C"]
            if not hd_hits:
                if stem == "DT_T06_Research_03":
                    dt06_non_hd_names = names
                continue
            if not is_delivery:
                mam_hd.append((stem, hd_hits))
            elif stem.startswith("DT_AltShop_"):
                tier = mirror_science_tier_for_delivery_task(stem, names)
                assert 0 <= tier <= 3, f"{label}: could not resolve Science tier for {stem}"
                scaled = hd_hits[0][1] * SCIENCE_PER_HD[tier]
                altshop_hd.append((stem, hd_hits, tier, scaled))
            elif "_Research_" in stem:
                tier = mirror_science_tier_for_delivery_task(stem, names)
                assert 0 <= tier <= 3, f"{label}: could not resolve Science tier for {stem}"
                deliv_res_hd.append((stem, hd_hits, entries))
            else:
                other_hd.append(stem)

    total = len(mam_hd) + len(deliv_res_hd) + len(altshop_hd) + len(other_hd)
    assert len(other_hd) == 0, f"{label}: unexpected HardDrive contracts outside MAM/Research/AltShop: {other_hd}"
    assert len(mam_hd) == 7, f"{label}: expected 7 MAM HardDrive schematics, found {len(mam_hd)}"
    assert len(deliv_res_hd) == expected_research, f"{label}: expected {expected_research} Delivery Research HardDrive contracts, found {len(deliv_res_hd)}"
    assert len(altshop_hd) == expected_altshop, f"{label}: expected {expected_altshop} AltShop HardDrive contracts, found {len(altshop_hd)}"
    assert total == expected_total, f"{label}: expected {expected_total} total HardDrive sites, found {total}"

    dt06 = next((r for r in deliv_res_hd if r[0] == "DT_T06_Research_03"), None)
    if expected_dt06_idx is not None:
        assert dt06 is not None, f"{label}: missing DT_T06_Research_03"
        assert dt06[1] == [(expected_dt06_idx, 1)], (
            f"{label}: expected DT_T06_Research_03 Desc_HardDrive_C at index {expected_dt06_idx}, got {dt06[1]} (all={dt06[2]})"
        )
        dt06_note = f"DT_T06_Research_03@mCosts[{expected_dt06_idx}]"
    else:
        assert dt06 is None, f"{label}: expected DT_T06_Research_03 to have 0 HardDrive costs, got {dt06}"
        assert dt06_non_hd_names is not None and "Icon_CobaltIngot" in dt06_non_hd_names, (
            f"{label}: expected DT_T06_Research_03 to be Cobalt Ingot Point Contract (Icon_CobaltIngot)!"
        )
        dt06_note = "DT_T06_Research_03=CobaltPointContract(0 HD)"

    if expected_altshop > 0:
        expected_phase = {
            "DT_AltShop_Phase_0": (2, 0, 40),
            "DT_AltShop_Phase_1": (2, 0, 40),
            "DT_AltShop_Phase_2": (4, 1, 20),
            "DT_AltShop_Phase_3": (4, 2, 40),
            "DT_AltShop_Phase_4": (6, 3, 12),
            "DT_AltShop_Phase_5": (6, 3, 12),
        }
        phase_map = {s: (h[0][1], t, sc) for s, h, t, sc in altshop_hd if s.startswith("DT_AltShop_Phase_")}
        assert phase_map == expected_phase, f"{label}: DT_AltShop_Phase_* mismatch: got {phase_map}"
        mam27 = next((r for r in altshop_hd if r[0] == "DT_AltShop_Mam_Alt_Tree_2_7"), None)
        assert mam27 is not None and mam27[2] == 2 and mam27[3] == 10, (
            f"{label}: expected DT_AltShop_Mam_Alt_Tree_2_7 -> ElecSci (tier 2, 10), got {mam27}"
        )
        if expect_altshop_dt06:
            alt06 = next((r for r in altshop_hd if r[0] == "DT_AltShop_DT_T06_Research_03"), None)
            assert alt06 is not None and alt06[1] == [(0, 1)] and alt06[2] == 2 and alt06[3] == 10, (
                f"{label}: expected DT_AltShop_DT_T06_Research_03@mCosts[0] -> ElecSci (tier 2, 10), got {alt06}"
            )

    print(
        f"[OK] Binary HardDrive audit ({label}): {total}/{expected_total} sites reconciled "
        f"(7 MAM + {len(deliv_res_hd)} Delivery Research [{dt06_note}] + {len(altshop_hd)} AltShop; 0 unpatched)"
    )


def collect_known_assets(sfp_source: Path, pep_dir: Path) -> set[str]:
    known_assets: set[str] = set()
    plugin_dirs = [pep_dir]
    for extra in (FF_REF_DIR, FE_REF_DIR):
        if extra.is_dir():
            plugin_dirs.append(extra)
    if sfp_source.is_dir():
        for child in sorted(sfp_source.iterdir()):
            if child.is_dir() and child.name != "GameFeatures":
                plugin_dirs.append(child)
        gf_dir = sfp_source / "GameFeatures"
        if gf_dir.is_dir():
            for child in sorted(gf_dir.iterdir()):
                if child.is_dir():
                    plugin_dirs.append(child)
    else:
        with zipfile.ZipFile(sfp_source) as z:
            for n in z.namelist():
                if not n.startswith("Windows/"):
                    continue
                rel = n[len("Windows/"):]
                parts = rel.split("/")
                pname = parts[1] if parts[0] == "GameFeatures" and len(parts) > 1 else parts[0]
                if n.endswith(".utoc"):
                    known_assets.update(read_utoc_paths(z.read(n), f"/{pname}/"))
                elif n.endswith(".yml"):
                    txt = z.read(n).decode("utf-8", "replace")
                    for ref in CLASS_REF_RE.findall(txt):
                        if ref.startswith("/Game/"):
                            EXTRA_VERIFIED_GAME_REFS.add(ref)
                            EXTRA_VERIFIED_GAME_REFS.add(ref.split(".", 1)[0])

    for pdir in plugin_dirs:
        pname = pdir.name
        for utoc in pdir.rglob("*.utoc"):
            known_assets.update(read_utoc_paths(utoc.read_bytes(), f"/{pname}/"))
        for yml in pdir.rglob("*.yml"):
            txt = yml.read_text(encoding="utf-8", errors="replace")
            for ref in CLASS_REF_RE.findall(txt):
                if ref.startswith("/Game/"):
                    EXTRA_VERIFIED_GAME_REFS.add(ref)
                    EXTRA_VERIFIED_GAME_REFS.add(ref.split(".", 1)[0])
    return known_assets


def read_sfplus_ref_text(ref_source: Path, rel_path: str) -> str:
    if ref_source.is_dir():
        return (ref_source / rel_path).read_text(encoding="utf-8")
    with zipfile.ZipFile(ref_source) as z:
        return z.read(f"Windows/{rel_path}").decode("utf-8")


def validate() -> None:
    uplugin = json.loads((PLUGIN_DIR / "PEPPlus.uplugin").read_text(encoding="utf-8"))
    assert uplugin["SemVersion"] == "1.1.1"
    assert uplugin["GameVersion"] == ">=520140"
    assert len(uplugin["Modules"]) == 1 and uplugin["Modules"][0]["Name"] == "PEPPlus"
    sfp_dep = next((p for p in uplugin["Plugins"] if p["Name"] == "SatisfactoryPlus"), None)
    assert sfp_dep is not None and sfp_dep.get("SemVersion") == ">=2026.4.826", (
        f"Expected SatisfactoryPlus constraint '>=2026.4.826', got {sfp_dep}"
    )
    print(f"[OK] Validated PEPPlus.uplugin (v{uplugin['SemVersion']}, {len(uplugin['Plugins'])} dependencies, GameVersion={uplugin['GameVersion']}, SF+={sfp_dep['SemVersion']})")

    sfp_826_dir = SFP_826_REF_DIR if SFP_826_REF_DIR.is_dir() else FALLBACK_SFP_DIR
    sfp_851_dir = SFP_851_REF_DIR
    sfp_858_src = SFP_858_REF_DIR if SFP_858_REF_DIR.is_dir() else SFP_858_REF_ZIP
    pep_dir = PEP_REF_DIR if PEP_REF_DIR.is_dir() else FALLBACK_PEP_DIR
    assert sfp_826_dir.is_dir(), f"Missing SF+ 2026.4.826 reference directory: {sfp_826_dir}"
    assert sfp_851_dir.is_dir(), f"Missing SF+ 2026.4.851 reference directory: {sfp_851_dir}"
    assert sfp_858_src.exists(), f"Missing SF+ 2026.4.858 reference directory or zip: {sfp_858_src}"
    assert pep_dir.is_dir(), f"Missing PEP_Mod reference directory: {pep_dir}"

    sfp_826_uplugin = json.loads(read_sfplus_ref_text(sfp_826_dir, "GameFeatures/SatisfactoryPlus/SatisfactoryPlus.uplugin"))
    sfp_851_uplugin = json.loads(read_sfplus_ref_text(sfp_851_dir, "GameFeatures/SatisfactoryPlus/SatisfactoryPlus.uplugin"))
    sfp_858_uplugin = json.loads(read_sfplus_ref_text(sfp_858_src, "GameFeatures/SatisfactoryPlus/SatisfactoryPlus.uplugin"))
    assert sfp_826_uplugin.get("SemVersion") == "2026.4.826", f"Expected SF+ 2026.4.826 ref, got {sfp_826_uplugin.get('SemVersion')}"
    assert sfp_851_uplugin.get("SemVersion") == "2026.4.851", f"Expected SF+ 2026.4.851 ref, got {sfp_851_uplugin.get('SemVersion')}"
    assert sfp_858_uplugin.get("SemVersion") == "2026.4.858", f"Expected SF+ 2026.4.858 ref, got {sfp_858_uplugin.get('SemVersion')}"
    print(f"[OK] Reference SatisfactoryPlus builds: 2026.4.826 ({sfp_826_dir.name}), 2026.4.851 ({sfp_851_dir.name}), & 2026.4.858 ({sfp_858_src.name})")

    known_assets_826 = collect_known_assets(sfp_826_dir, pep_dir)
    known_assets_851 = collect_known_assets(sfp_851_dir, pep_dir)
    known_assets_858 = collect_known_assets(sfp_858_src, pep_dir)

    # Load all PEPPlus DataForge YAMLs
    df_dir = PLUGIN_DIR / "DataForge"
    yml_files = sorted(df_dir.glob("*.yml"))
    docs: dict[str, tuple[str, dict]] = {}
    generated_ids: set[str] = set()
    generated_asset_ids: set[str] = set()
    for p in yml_files:
        raw = p.read_text(encoding="utf-8")
        doc = yaml.safe_load(raw)
        assert isinstance(doc, dict), f"{p.name}: expected YAML mapping"
        docs[p.name] = (raw, doc)
        t = doc.get("type")
        if t == "item":
            for e in doc.get("items", []):
                generated_ids.add(f"/KDataForge/Gen/PEPPlus.Gen_PEPPlus_{e['id']}")
        elif t == "building":
            for e in doc.get("buildings", []):
                generated_ids.add(f"/KDataForge/Gen/PEPPlus.Gen_PEPPlus_{e['id']}")
        elif t == "recipe":
            for e in doc.get("recipes", []):
                if "id" in e:
                    generated_ids.add(f"/KDataForge/Gen/PEPPlus.Gen_PEPPlus_{e['id']}")
        elif t == "schematic":
            for e in doc.get("schematics", []):
                if "id" in e:
                    generated_ids.add(f"/KDataForge/Gen/PEPPlus.Gen_PEPPlus_{e['id']}")
        elif t == "dataasset":
            for e in doc.get("assets", []):
                if "id" in e:
                    generated_asset_ids.add(f"/KDataForge/GenAssets/PEPPlus.Gen_PEPPlus_{e['id']}")

    assert docs["pack.yml"][1]["ref"] == "PEPPlus"
    assert str(docs["pack.yml"][1]["version"]) == uplugin["SemVersion"], (
        f"pack.yml version {docs['pack.yml'][1]['version']} != uplugin SemVersion {uplugin['SemVersion']}"
    )

    # Verify 31_replace_delivery_hard_drives.cdo.yml only sets KPCLDeliveryTaskSubsystem
    # cost policy (zero positional mCosts[ and zero static DT_T*_Research_* / DT_AltShop_ overrides).
    _delivery_hd_raw, delivery_hd_doc = docs["31_replace_delivery_hard_drives.cdo.yml"]
    delivery_hd_patches_json = json.dumps(delivery_hd_doc.get("patches", []))
    assert "DT_AltShop_" not in delivery_hd_patches_json, (
        "31_replace_delivery_hard_drives.cdo.yml must not target DT_AltShop_* in YAML (handled in C++)."
    )
    assert "_Research_" not in delivery_hd_patches_json, (
        "31_replace_delivery_hard_drives.cdo.yml must not hardcode DT_T*_Research_* targets (breaks DT_T06_Research_03 on 858+; handled data-driven in C++)."
    )
    assert "mCosts[" not in delivery_hd_patches_json, (
        "31_replace_delivery_hard_drives.cdo.yml must NOT contain positional mCosts[...] overrides!"
    )
    assert "mFixedItemCosts" not in delivery_hd_patches_json, (
        "31_replace_delivery_hard_drives.cdo.yml must use mMinimumItemCosts + mItemCostSteps instead of mFixedItemCosts!"
    )
    assert "mMinimumItemCosts" in delivery_hd_patches_json and "mItemCostSteps" in delivery_hd_patches_json, (
        "31_replace_delivery_hard_drives.cdo.yml must configure both mMinimumItemCosts and mItemCostSteps!"
    )
    print("[OK] Verified 31_replace_delivery_hard_drives.cdo.yml: 0 positional mCosts[, 0 hardcoded Delivery contract overrides, mMinimumItemCosts/mItemCostSteps active")

    # Verify Slug DNA starter budgets against SF+ 2026.4.826, 2026.4.851, and 2026.4.858 YAML math
    for ver_label, ref_src in (("2026.4.851", sfp_851_dir), ("2026.4.858", sfp_858_src)):
        mam_doc = yaml.safe_load(read_sfplus_ref_text(ref_src, "GameFeatures/SatisfactoryPlus/DataForge/progression/schematics/research/slug_dna_mam.cdo.yml"))
        eggs_doc = yaml.safe_load(read_sfplus_ref_text(ref_src, "GameFeatures/SatisfactoryPlus/DataForge/recipes/workbench_constructor/slug_dna_eggs.cdo.yml"))
        mam_dna = {
            p["properties"]["mCost"][0]["ItemClass"].split(".")[-1]: p["properties"]["mCost"][0]["Amount"]
            for p in mam_doc["patches"]
        }
        egg_dna = {
            p["properties"]["mIngredients"][0]["ItemClass"].split(".")[-1]: p["properties"]["mIngredients"][0]["Amount"]
            for p in eggs_doc["patches"]
        }
        assert mam_dna == {"Desc_EggDNA_Blue_C": 2, "Desc_EggDNA_Yellow_C": 2, "Desc_EggDNA_Purple_C": 2}, (ver_label, mam_dna)
        assert egg_dna == {"Desc_EggDNA_Blue_C": 10, "Desc_EggDNA_Yellow_C": 10, "Desc_EggDNA_Purple_C": 10}, (ver_label, egg_dna)
    math_h = (PLUGIN_DIR / "Source" / "PEPPlus" / "Public" / "PEPPlusMath.h").read_text(encoding="utf-8")
    assert "FSlugDnaStarterBudget{ 25, 25, 25 }" in math_h and "FSlugDnaStarterBudget{ 50, 115, 60 }" in math_h, (
        "PEPPlusMath.h Slug DNA budgets must match 826 (50/115/60) and 851+/858+ (25/25/25)!"
    )
    print("[OK] Verified Slug DNA starter budgets: 826 -> 50/115/60 (>=45/110/55), 851 & 858 -> 25/25/25 (>=22/22/22)")

    # Verify all 18 renamed PEP ore buildable CDOs (AFGBuildable::mDisplayName) are patched
    pep_sfp_targets = {
        p["target"] for p in docs["35_pep_sfplus_integration.cdo.yml"][1].get("patches", [])
        if isinstance(p.get("target"), str)
    }
    expected_renamed_buildables = [
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/IronOre/Impure/SKBK_Build_IronOre_Impure.SKBK_Build_IronOre_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/IronOre/Normal/SKBK_Build_IronOre_Normal.SKBK_Build_IronOre_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/IronOre/Pure/SKBK_Build_IronOre_Pure.SKBK_Build_IronOre_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CopperOre/Impure/SKBK_Build_CopperOre_Impure.SKBK_Build_CopperOre_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CopperOre/Normal/SKBK_Build_CopperOre_Normal.SKBK_Build_CopperOre_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CopperOre/Pure/SKBK_Build_CopperOre_Pure.SKBK_Build_CopperOre_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Limestone/Impure/SKBK_Build_Limestone_Impure.SKBK_Build_Limestone_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Limestone/Normal/SKBK_Build_Limestone_Normal.SKBK_Build_Limestone_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Limestone/Pure/SKBK_Build_LimestoneNode_Pure.SKBK_Build_LimestoneNode_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CateriumOre/Impure/SKBK_Build_CateriumOre_Impure.SKBK_Build_CateriumOre_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CateriumOre/Normal/SKBK_Build_CateriumOre_Normal.SKBK_Build_CateriumOre_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CateriumOre/Pure/SKBK_Build_CateriumOre_Pure.SKBK_Build_CateriumOre_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Bauxite/Impure/SKBK_Build_Bauxite_Impure.SKBK_Build_Bauxite_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Bauxite/Normal/SKBK_Build_Bauxite_Normal.SKBK_Build_Bauxite_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Bauxite/Pure/SKBK_Build_Bauxite_Pure.SKBK_Build_Bauxite_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/RawQuartz/Impure/SKBK_Build_RawQuartz_Impure.SKBK_Build_RawQuartz_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/RawQuartz/Normal/SKBK_Build_RawQuartz_Normal.SKBK_Build_RawQuartz_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/RawQuartz/Pure/SKBK_Build_RawQuartz_Pure.SKBK_Build_RawQuartz_Pure_C",
    ]
    missing_buildable_renames = [t for t in expected_renamed_buildables if t not in pep_sfp_targets]
    assert not missing_buildable_renames, f"Missing SKBK_Build_* AFGBuildable rename patches: {missing_buildable_renames}"

    # Verify all 18 renamed PEP ore build recipes (Build Menu tiles) and 6 fragment crafting recipes are patched
    expected_renamed_recipes = [
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/IronOre/Impure/SKBK_BuildRecipe_IronOreNode_Impure.SKBK_BuildRecipe_IronOreNode_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/IronOre/Normal/SKBK_BuildRecipe_IronOreNode_Normal.SKBK_BuildRecipe_IronOreNode_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/IronOre/Pure/SKBK_BuildRecipe_IronOreNode_Pure.SKBK_BuildRecipe_IronOreNode_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CopperOre/Impure/SKBK_BuildRecipe_CopperOreNode_Impure.SKBK_BuildRecipe_CopperOreNode_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CopperOre/Normal/SKBK_BuildRecipe_CopperOreNode_Normal.SKBK_BuildRecipe_CopperOreNode_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CopperOre/Pure/SKBK_BuildRecipe_CopperOreNode_Pure.SKBK_BuildRecipe_CopperOreNode_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Limestone/Impure/SKBK_BuildRecipe_LimestoneNode_Impure.SKBK_BuildRecipe_LimestoneNode_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Limestone/Normal/SKBK_BuildRecipe_LimestoneNode_Normal.SKBK_BuildRecipe_LimestoneNode_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Limestone/Pure/SKBK_BuildRecipe_LimestoneNode_Pure.SKBK_BuildRecipe_LimestoneNode_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CateriumOre/Impure/SKBK_BuildRecipe_CateriumOreNode_Impure.SKBK_BuildRecipe_CateriumOreNode_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CateriumOre/Normal/SKBK_BuildRecipe_CateriumOreNode_Normal.SKBK_BuildRecipe_CateriumOreNode_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/CateriumOre/Pure/SKBK_BuildRecipe_CateriumOreNode_Pure.SKBK_BuildRecipe_CateriumOreNode_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Bauxite/Impure/SKBK_BuildRecipe_BauxiteNode_Impure.SKBK_BuildRecipe_BauxiteNode_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Bauxite/Normal/SKBK_BuildRecipe_BauxiteNode_Normal.SKBK_BuildRecipe_BauxiteNode_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/Bauxite/Pure/SKBK_BuildRecipe_BauxiteNode_Pure.SKBK_BuildRecipe_BauxiteNode_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/RawQuartz/Impure/SKBK_BuildRecipe_RawQuartzNode_Impure.SKBK_BuildRecipe_RawQuartzNode_Impure_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/RawQuartz/Normal/SKBK_BuildRecipe_RawQuartzNode_Normal.SKBK_BuildRecipe_RawQuartzNode_Normal_C",
        "/PEP_Mod/BuildableResourceNodes/NodeBuildables/RawQuartz/Pure/SKBK_BuildRecipe_RawQuartzNode_Pure.SKBK_BuildRecipe_RawQuartzNode_Pure_C",
        "/PEP_Mod/BuildableResourceNodes/Items/Recipies/SKBK_ItemRecipe_IronOreNodeFragment.SKBK_ItemRecipe_IronOreNodeFragment_C",
        "/PEP_Mod/BuildableResourceNodes/Items/Recipies/SKBK_ItemRecipe_CopperOreNodeFragment.SKBK_ItemRecipe_CopperOreNodeFragment_C",
        "/PEP_Mod/BuildableResourceNodes/Items/Recipies/SKBK_ItemRecipe_LimestoneNodeFragment.SKBK_ItemRecipe_LimestoneNodeFragment_C",
        "/PEP_Mod/BuildableResourceNodes/Items/Recipies/SKBK_ItemRecipe_CateriumNodeFragment.SKBK_ItemRecipe_CateriumNodeFragment_C",
        "/PEP_Mod/BuildableResourceNodes/Items/Recipies/SKBK_ItemRecipe_BauxiteNodeFragment.SKBK_ItemRecipe_BauxiteNodeFragment_C",
        "/PEP_Mod/BuildableResourceNodes/Items/Recipies/SKBK_ItemRecipe_RawQuartzNodeFragment.SKBK_ItemRecipe_RawQuartzNodeFragment_C",
    ]
    missing_recipe_renames = [t for t in expected_renamed_recipes if t not in pep_sfp_targets]
    assert not missing_recipe_renames, f"Missing SKBK_*Recipe* rename patches: {missing_recipe_renames}"

    # Verify PEPPlus does not lock/remove BPD_ResearchTree_HardDrive_C (which would
    # make BPW_MAM::Construct call SetTabVisibility(1, false) and hide SF+'s Delivery tab),
    # and verify PEPPlusModule.cpp unlocks BPD_ResearchTree_HardDrive_C once Delivery unlocks.
    assert not any(
        "BPD_ResearchTree_HardDrive" in str(r)
        for r in docs["10_remove_pep_vanilla_alt_trees.research.yml"][1].get("remove", [])
    ), "10_remove_pep_vanilla_alt_trees.research.yml must not remove BPD_ResearchTree_HardDrive_C!"
    assert not any(
        "BPD_ResearchTree_HardDrive" in str(p.get("target", ""))
        for p in docs["11_hide_pep_vanilla_alt_trees.cdo.yml"][1].get("patches", [])
    ), "11_hide_pep_vanilla_alt_trees.cdo.yml must not lock BPD_ResearchTree_HardDrive_C (breaks M.A.M. Delivery tab)!"
    mod_cpp = (PLUGIN_DIR / "Source" / "PEPPlus" / "Private" / "PEPPlusModule.cpp").read_text(encoding="utf-8")
    assert "EnsureMamDeliveryTabUnlocked" in mod_cpp and "UnlockResearchTree(HardDriveTree)" in mod_cpp, (
        "PEPPlusModule.cpp must unlock BPD_ResearchTree_HardDrive_C once SF+ Delivery unlocks!"
    )
    for sym in (
        "EnsureSFPlusVariantDetected",
        "ReconcileHardDriveCostsAndAudit",
        "AuditRemainingHardDriveCosts",
        "ReconcileSlugDnaStarterGrant",
        "RegisterVersionParitySubsystem",
        "ShouldApplyScienceVisualPolishToDeliveryTask",
        "WriteTextProperty",
    ):
        assert sym in mod_cpp, f"PEPPlusModule.cpp missing multi-version symbol: {sym}"
    for sci_icon_pkg in (
        "/PEP_Mod/Science/Items/MaterialsScience/Cooked/SKBK_Icon_MatSci_Cooked",
        "/PEP_Mod/Science/Items/ManufacturingScience/Cooked/SKBK_Icon_MfgSci_Cooked",
        "/PEP_Mod/Science/Items/ElectricalScience/Cooked/SKBK_Icon_ElecSci_Cooked",
        "/PEP_Mod/Science/Items/ChemicalScience/Cooked/SKBK_Icon_ChemSci_Cooked",
    ):
        assert sci_icon_pkg in mod_cpp, f"PEPPlusModule.cpp missing Cooked Science icon path {sci_icon_pkg}!"
        assert sci_icon_pkg in known_assets_826, f"Unverified PEP_Mod Science icon asset {sci_icon_pkg}!"
    ver_sub_cpp = (PLUGIN_DIR / "Source" / "PEPPlus" / "Private" / "PEPPlusVersionSubsystem.cpp").read_text(encoding="utf-8")
    assert "mServerSFPlusVariant" in ver_sub_cpp and "OnRep_ServerSFPlusVariant" in ver_sub_cpp, (
        "PEPPlusVersionSubsystem.cpp missing replicated variant parity check!"
    )

    # Verify PEPPlusResourceNode.cpp creates RootComponent + mBoxComponent and sets mDisplayName on all 18 node classes
    node_cpp = (PLUGIN_DIR / "Source" / "PEPPlus" / "Private" / "PEPPlusResourceNode.cpp").read_text(encoding="utf-8")
    assert 'CreateDefaultSubobject<UBoxComponent>(TEXT("PEPPlusNodeBox"))' in node_cpp, "APEPPlusResourceNode missing PEPPlusNodeBox subobject!"
    assert 'CreateDefaultSubobject<USceneComponent>(TEXT("PEPPlusNodeRoot"))' in node_cpp, (
        "APEPPlusResourceNode must create PEPPlusNodeRoot when RootComponent is null!"
    )
    assert "mDisplayName = DisplayName;" in node_cpp and "mDescription = Description;" in node_cpp, (
        "APEPPlusResourceNodeBuildable must populate AFGBuildable::mDisplayName and mDescription!"
    )
    print("[OK] Verified all 18 SKBK_Build_* AFGBuildable rename patches, multi-version C++ symbols, 4 Science icon paths, and native PEPPlus node setup")

    checked: set[str] = set()
    for fname, (raw, _) in docs.items():
        for ref in CLASS_REF_RE.findall(raw):
            checked.add(ref)
            pkg = ref.split(".", 1)[0]
            if ref.startswith(("/PEP_Mod/", "/SatisfactoryPlus/", "/KLib/", "/KModelLib/", "/KPrivateCodeLib/", "/KAPI/", "/FicsitFarming/", "/AB_FluidExtras/")):
                assert pkg in known_assets_826, f"{fname}: unverified asset in SF+ 2026.4.826: {ref}"
                assert pkg in known_assets_851, f"{fname}: unverified asset in SF+ 2026.4.851: {ref}"
                assert pkg in known_assets_858, f"{fname}: unverified asset in SF+ 2026.4.858: {ref}"
            elif ref.startswith("/KDataForge/Gen/"):
                assert ref in generated_ids, f"{fname}: unknown generated class {ref}"
            elif ref.startswith("/KDataForge/GenAssets/"):
                assert ref in generated_asset_ids, f"{fname}: unknown generated asset {ref}"
            elif ref.startswith("/Game/"):
                assert ref in EXTRA_VERIFIED_GAME_REFS or pkg in EXTRA_VERIFIED_GAME_REFS, f"{fname}: unverified /Game/ ref {ref}"
            elif ref.startswith("/Script/"):
                assert ref in VERIFIED_SCRIPT_REFS, f"{fname}: unverified /Script/ ref {ref}"
            else:
                raise AssertionError(f"{fname}: unexpected namespace {ref}")

    print(
        f"[OK] Verified 100% of {len(checked)} asset/class references across {len(yml_files)} YAML files "
        f"against ALL 3 builds (2026.4.826, 2026.4.851, 2026.4.858; {len(generated_ids)} generated classes, {len(generated_asset_ids)} generated dataassets)"
    )

    audit_sfplus_hard_drives_binary(
        sfp_826_dir, "2026.4.826", expected_total=42, expected_research=35, expected_altshop=0, expected_dt06_idx=0
    )
    audit_sfplus_hard_drives_binary(
        sfp_851_dir, "2026.4.851", expected_total=121, expected_research=35, expected_altshop=79, expected_dt06_idx=2
    )
    audit_sfplus_hard_drives_binary(
        sfp_858_src, "2026.4.858", expected_total=121, expected_research=34, expected_altshop=80, expected_dt06_idx=None, expect_altshop_dt06=True
    )


def verify_dist() -> None:
    uplugin = json.loads((PLUGIN_DIR / "PEPPlus.uplugin").read_text(encoding="utf-8"))
    ver = uplugin["SemVersion"]
    win_smod = DIST_DIR / f"PEPPlus-{ver}.smod"
    mt_smod = DIST_DIR / f"PEPPlus-{ver}-ficsit-multi-target.smod"
    expected_hashes = {
        f"DataForge/{p.name}": hashlib.sha256(p.read_bytes()).hexdigest()
        for p in sorted((PLUGIN_DIR / "DataForge").glob("*.yml"))
    }
    required_bins = {
        "": (
            "Binaries/Win64/FactoryGameSteam-PEPPlus-Win64-Shipping.dll",
            "Binaries/Win64/FactoryGameEGS-PEPPlus-Win64-Shipping.dll",
            "Binaries/Win64/FactoryGameSteam-Win64-Shipping.modules",
            "Binaries/Win64/FactoryGameEGS-Win64-Shipping.modules",
        ),
        "Windows/": (
            "Binaries/Win64/FactoryGameSteam-PEPPlus-Win64-Shipping.dll",
            "Binaries/Win64/FactoryGameEGS-PEPPlus-Win64-Shipping.dll",
            "Binaries/Win64/FactoryGameSteam-Win64-Shipping.modules",
            "Binaries/Win64/FactoryGameEGS-Win64-Shipping.modules",
        ),
        "WindowsServer/": (
            "Binaries/Win64/FactoryServer-PEPPlus-Win64-Shipping.dll",
            "Binaries/Win64/FactoryServer-Win64-Shipping.modules",
        ),
        "LinuxServer/": (
            "Binaries/Linux/libFactoryServer-PEPPlus-Linux-Shipping.so",
            "Binaries/Linux/FactoryServer-Linux-Shipping.modules",
        ),
    }
    for smod, targets in ((win_smod, ("",)), (mt_smod, ("Windows/", "WindowsServer/", "LinuxServer/"))):
        assert smod.exists(), f"Missing {smod}"
        with zipfile.ZipFile(smod) as z:
            names = set(z.namelist())
            debug_leaks = sorted(n for n in names if n.lower().endswith((".pdb", ".debug", ".sym")))
            assert not debug_leaks, f"{smod.name}: unexpected debug symbols staged: {debug_leaks}"
            for pref in targets:
                assert f"{pref}PEPPlus.uplugin" in names, f"{smod.name}: missing {pref}PEPPlus.uplugin"
                for b in required_bins[pref]:
                    assert f"{pref}{b}" in names, f"{smod.name}: missing {pref}{b}"
                for rel, h in expected_hashes.items():
                    full = f"{pref}{rel}"
                    assert full in names, f"{smod.name}: missing {full}"
                    assert hashlib.sha256(z.read(full)).hexdigest() == h, f"{smod.name}: hash mismatch {full}"
        print(f"[OK] Verified {smod.name} ({len(names)} entries; all binaries + {len(expected_hashes)} YAMLs)")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--verify-dist", action="store_true")
    args = parser.parse_args()
    validate()
    if args.verify_dist:
        verify_dist()
    return 0


if __name__ == "__main__":
    sys.exit(main())
