#!/usr/bin/env python3
"""Validate PEPPlus manifest, C++ classes, DataForge YAML refs, and packaged .smod archives."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import sys
import zipfile
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parent.parent
PLUGIN_DIR = ROOT / "PEPPlus"
DIST_DIR = ROOT / "dist"
REFS_DIR = ROOT / "refs"
SFP_REF_DIR = REFS_DIR / "sfplus-2026.4.826"
PEP_REF_DIR = REFS_DIR / "PEP_Mod"
FF_REF_DIR = REFS_DIR / "FicsitFarming"
FE_REF_DIR = REFS_DIR / "AB_FluidExtras"
SATISSWAP_PROFILES = Path("/home/drakkhis/.local/share/SatisSwap/profiles")
FALLBACK_SFP_DIR = SATISSWAP_PROFILES / "Skyblock Plus"
FALLBACK_PEP_DIR = SATISSWAP_PROFILES / "PEP Plus" / "PEP_Mod"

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
    "/Script/PEPPlus.PEPPlusKerrStarterMilestone",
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


def validate() -> None:
    uplugin = json.loads((PLUGIN_DIR / "PEPPlus.uplugin").read_text(encoding="utf-8"))
    assert uplugin["SemVersion"] == "1.0.0"
    assert uplugin["GameVersion"] == ">=520140"
    assert len(uplugin["Modules"]) == 1 and uplugin["Modules"][0]["Name"] == "PEPPlus"
    print(f"[OK] Validated PEPPlus.uplugin ({len(uplugin['Plugins'])} dependencies, GameVersion={uplugin['GameVersion']})")

    known_assets: set[str] = set()
    sfp_dir = SFP_REF_DIR if SFP_REF_DIR.is_dir() else FALLBACK_SFP_DIR
    pep_dir = PEP_REF_DIR if PEP_REF_DIR.is_dir() else FALLBACK_PEP_DIR
    assert sfp_dir.is_dir(), f"Missing SF+ 2026.4.826 reference directory: {sfp_dir}"
    assert pep_dir.is_dir(), f"Missing PEP_Mod reference directory: {pep_dir}"

    sfp_uplugin = json.loads((sfp_dir / "GameFeatures" / "SatisfactoryPlus" / "SatisfactoryPlus.uplugin").read_text(encoding="utf-8"))
    assert sfp_uplugin.get("SemVersion") == "2026.4.826", f"Expected SF+ 2026.4.826 ref, got {sfp_uplugin.get('SemVersion')}"
    print(f"[OK] Reference SatisfactoryPlus version: {sfp_uplugin.get('SemVersion')} ({sfp_dir})")

    plugin_dirs = [pep_dir]
    for extra in (FF_REF_DIR, FE_REF_DIR):
        if extra.is_dir():
            plugin_dirs.append(extra)
    for child in sorted(sfp_dir.iterdir()):
        if child.is_dir() and child.name != "GameFeatures":
            plugin_dirs.append(child)
    gf_dir = sfp_dir / "GameFeatures"
    if gf_dir.is_dir():
        for child in sorted(gf_dir.iterdir()):
            if child.is_dir():
                plugin_dirs.append(child)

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

    # Guardrail: every DT_T*_Research_* asset in SF+ 2026.4.826 must be covered
    # in 31_replace_delivery_hard_drives.cdo.yml (and no 851-only DT_AltShop_ refs).
    delivery_research_assets = sorted(
        a for a in known_assets
        if a.startswith("/SatisfactoryPlus/Content/Delivery/T")
        and "/DT_T" in a
        and "_Research_" in a
    )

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

    # Verify 100% Delivery Research HardDrive coverage in 31_replace_delivery_hard_drives.cdo.yml
    delivery_hd_raw = docs["31_replace_delivery_hard_drives.cdo.yml"][0]
    assert "DT_AltShop_" not in delivery_hd_raw, "Found 851-only DT_AltShop_ ref in 2026.4.826 build!"
    missing_delivery_hd = [a for a in delivery_research_assets if a not in delivery_hd_raw]
    assert not missing_delivery_hd, f"Unpatched DT_T*_Research_* contracts in 31_replace_delivery_hard_drives.cdo.yml: {missing_delivery_hd}"
    print(f"[OK] Verified 100% coverage of all {len(delivery_research_assets)} SF+ 2026.4.826 Delivery Research HardDrive contracts")

    checked: set[str] = set()
    for fname, (raw, _) in docs.items():
        for ref in CLASS_REF_RE.findall(raw):
            checked.add(ref)
            pkg = ref.split(".", 1)[0]
            if ref.startswith(("/PEP_Mod/", "/SatisfactoryPlus/", "/KLib/", "/KModelLib/", "/KPrivateCodeLib/", "/KAPI/", "/FicsitFarming/", "/AB_FluidExtras/")):
                assert pkg in known_assets, f"{fname}: unverified asset {ref}"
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
        f"({len(generated_ids)} generated classes, {len(generated_asset_ids)} generated dataassets)"
    )


def verify_dist() -> None:
    win_smod = DIST_DIR / "PEPPlus-1.0.0.smod"
    mt_smod = DIST_DIR / "PEPPlus-1.0.0-ficsit-multi-target.smod"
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
