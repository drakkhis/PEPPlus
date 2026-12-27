# PEP Plus (`PEPPlus`)

Native Satisfactory **1.2.6+** C++20 & KDataForge integration mod unifying **Platform Expansion Program (PEP)** with **Satisfactory Plus (SF+)** and **Ficsit Farming**.

> **Compatibility Note (`v1.1.1`):** Targets **Satisfactory 1.2.6+ (`>=520140`)**, **SML `^3.12.1`**, **PEP `>=1.1.5`**, and **Satisfactory Plus `>=2026.4.826`** (verified across **`2026.4.826`**, **`2026.4.851`**, and **`2026.4.858+`**, including SF+ `851+`/`858+`'s Alternate Shop contracts, data-driven Delivery Research visual polish, and balanced Slug DNA costs; `KDataForge >=2026.4.808`, `KLib >=2026.4.826`).

## Key Features

### 1×1 Buildable Skyblock Resource Nodes
100% original GC-safe, multiplayer-replicated, Blueprint Designer-compatible 1×1 buildable resource nodes (Impure, Normal, Pure) with full hand-mining, Look-At purity tooltips, Modular Miner / Extractor snapping, and progressive HUB milestones + AWESOME Shop fragment recovery packs:
- **Soils (Ficsit Farming):** Dirt, Loam, and Peat (`Tier 2` Impure → `Tier 4` Normal → `Tier 6` Pure)
- **Kerr Crystal:** Impure unlocked via FaxIT `DT_Tutorial_09` (*Iron Ingot Point Contract*) → `Tier 5` Normal → `Tier 8` Pure
- **Algal Mass (BioWater):** `Tier 2` Impure → `Tier 5` Normal → `Tier 7` Pure
- **Crude Oil:** `Tier 5` Impure & Normal (with SF+ Oil Extractor) → `Tier 7` Pure
- **PEP Ore Alignment:** Renames PEP's buildable ore nodes, descriptors, build menu tiles, and fragments to match SF+ ores (*Siterite, Callanite, Larrussite, Aurovite, Montanion, Kyalite*), adds Tier 2 Aurovite & Tier 6 Montanion progression, and enables PEP Raw Biomass extraction in SF+ Modular Miners.

### Science-Driven Progression (Zero Wild Hard Drives Required)
- Replaces every SF+ Hard Drive unlock site (**42** sites on `2026.4.826`: **7 MAM** + **35 FaxIT Delivery Research**; **121** sites on `2026.4.851`: **7 MAM** + **35 Delivery Research** + **79 Alternate Shop**; **121** sites on `2026.4.858+`: **7 MAM** + **34 Delivery Research** + **80 Alternate Shop**) with tier-matched **PEP Cooked Science**:
  - **Tiers 2–3:** Completed Materials Science (`20×` per Hard Drive)
  - **Tier 5:** Completed Manufacturing Science (`5×` per Hard Drive)
  - **Tiers 6–7:** Completed Electrical Science (`10×` per Hard Drive)
  - **Tiers 8–10:** Completed Chemical Science (`2×` per Hard Drive)
- Automatically replaces Hard Drive icons, titles, and descriptions on Delivery Research contracts that required a Hard Drive (leaving non-HardDrive contracts like `858+`'s Cobalt Ingot Point Contract and Alternate Shop recipe icons untouched).
- Retires PEP's redundant vanilla alternate recipe MAM trees, Science Kiosk/Uploaders, Overclocking/Hoverpack bypasses, and AWESOME Shop Hard Drive while preserving SF+'s M.A.M. Delivery tab (`BPD_ResearchTree_HardDrive_C`).

### Atmosphere, Fluids, Biofabrication & Slugs on Skyblock
- **Atmosphere Collector Water & Nitrogen:** Aligns Atmosphere Collector Water (`75 m³/min @ 5 MW` in Tier 2 → `180 m³/min @ 15 MW` in Tier 4), removes surface-water extractors, and bridges Atmosphere Nitrogen Gas extraction in Tier 7.
- **Toxic Air & Chlorine:** Adds Tier 6 Composter Toxic Air recipes and Tier 8 Deacon Process Chlorine Gas alongside SF+ HCl Electrolysis.
- **Skyblock Biofabrication (`Tier 2`):** Synthesize Alien Protein (Cooking Hub), all 4 Creature Remains, and wild flora (Paleberries, Beryl Nuts, Bacon Agaric) from farmed crops & Biomass so SF+'s Alien & Evolution MAM trees can be completed without wild spawns.
- **Power Slug Hatchery Starter (`Tier 3`):** Dynamically scales starter Power Slug Egg DNA to match your installed SF+ version (`50` Blue / `115` Yellow / `60` Purple on `2026.4.826`; `25` Blue / `25` Yellow / `25` Purple on `2026.4.851+`), covering SF+'s MAM research and initial breeding loop.
- **Lizard Doggo Adoption:** Gated AWESOME Shop pack (`Doggo Love` MAM prerequisite) for Ficsit Farming's Doggo House.
- **Fresh-Save HUB Fix:** Ensures both Normal Start and Skip Onboarding saves start cleanly with Siterite Ore and `Recipe_TradingPost`.

## Installation

1. Install **Satisfactory 1.2.6+** with **SML `3.12.1+`**.
2. Install required dependencies:
   - `PEP_Mod` (`>=1.1.5`)
   - `SatisfactoryPlus` (`>=2026.4.826`, supports both `2026.4.826` and `2026.4.851+`) — plus its bundled dependencies (`KDataForge`, `KLib`, `KPrivateCodeLib`, `FicsitFarming`, etc.)
3. Download `PEPPlus-1.1.1.smod` (Windows client) or `PEPPlus-1.1.1-ficsit-multi-target.smod` (Windows + WindowsServer + LinuxServer) from the [Releases](https://github.com/drakkhis/PEPPlus/releases) page and install it in your mod manager or `FactoryGame/Mods/PEPPlus/`.

## Building & Validation

- Validate manifest, DataForge YAML asset references, and packaged `.smod` integrity:
  ```bash
  python3 scripts/verify_pep_plus.py --verify-dist
  ```
- Build all targets (`Win64` Steam/EGS, `Win64Server`, `LinuxServer`) and package release archives:
  ```bash
  ./scripts/package_release.sh
  ```
