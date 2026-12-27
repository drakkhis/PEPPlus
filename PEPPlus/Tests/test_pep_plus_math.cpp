#include "PEPPlusMath.h"

#include <cassert>
#include <iostream>

namespace
{
	void TestDistanceThresholds()
	{
		assert(PEPPlusMath::IsWithinExtractorRebindRange(0.0, 0.0, 0.0));
		assert(PEPPlusMath::IsWithinExtractorRebindRange(200.0, 200.0, 300.0));
		assert(!PEPPlusMath::IsWithinExtractorRebindRange(360.0, 0.0, 0.0));
		assert(!PEPPlusMath::IsWithinExtractorRebindRange(0.0, 0.0, 501.0));
		assert(PEPPlusMath::IsDistanceBeyondThreshold(601.0, 0.0, 0.0, PEPPlusMath::kStaleNodeDistanceCm));
		assert(!PEPPlusMath::IsDistanceBeyondThreshold(500.0, 0.0, 0.0, PEPPlusMath::kStaleNodeDistanceCm));
	}

	void TestAtmosphereCollectorPower()
	{
		assert(PEPPlusMath::ResolveAtmosphereCollectorPowerMw(
			"SKBK_Build_AtmosphereCollector_MK1_C", "SKBK_Recipe_HarvestWater_C", 20.0f) == 5.0f);
		assert(PEPPlusMath::ResolveAtmosphereCollectorPowerMw(
			"SKBK_Build_AtmosphereCollector_MK1_C", "Gen_PEPPlus_Recipe_HarvestWater_HighOutput", 20.0f) == 15.0f);
		assert(PEPPlusMath::ResolveAtmosphereCollectorPowerMw(
			"SKBK_Build_AtmosphereCollector_MK1_C", "SKBK_Recipe_ExtractNitrogen_Normal_C", 20.0f) == 20.0f);
		assert(PEPPlusMath::ResolveAtmosphereCollectorPowerMw(
			"Build_SmelterMk1_C", "SKBK_Recipe_HarvestWater_C", 4.0f) == 4.0f);
	}

	void TestRecipeRemovalFilters()
	{
		assert(PEPPlusMath::IsKnownWaterPumpRecipeName("Recipe_AB_MiniExtractor_C"));
		assert(PEPPlusMath::IsKnownWaterPumpRecipeName("Recipe_WaterPump_C"));
		assert(!PEPPlusMath::IsKnownWaterPumpRecipeName("Recipe_BioWaterExtractor_SF+_C"));
		assert(PEPPlusMath::ShouldRemoveWaterPumpBuildable(true, "Build_WaterPump_C"));
		assert(!PEPPlusMath::ShouldRemoveWaterPumpBuildable(true, "Build_BioWaterExtractor_SF+_C"));
		assert(!PEPPlusMath::ShouldRemoveWaterPumpBuildable(false, "Build_WaterPump_C"));
		assert(PEPPlusMath::IsRemovedPepScienceUploaderRecipeName("SKBK_BuildRecipe_ScienceKiosk_C"));
		assert(PEPPlusMath::IsRemovedPepScienceUploaderRecipeName("SKBK_ProcessRecipe_ChemSci_C"));
		assert(PEPPlusMath::IsRemovedPepScienceUploaderRecipeName("SKBK_Recipe_CoalLiquifaction_Impure_C"));
		assert(PEPPlusMath::IsRemovedPepScienceUploaderRecipeName("SKBK_Recipe_CoalLiquifaction_Normal_C"));
		assert(PEPPlusMath::IsRemovedPepScienceUploaderRecipeName("SKBK_Recipe_CoalLiquifaction_Pure_C"));
		assert(PEPPlusMath::IsRemovedPepScienceUploaderRecipeName("SKBK_Recipe_Hoverpack_C"));
		assert(!PEPPlusMath::IsRemovedPepScienceUploaderRecipeName("SKBK_ItemRecipe_MatSci_Cooked_C"));
	}

	void TestKLibPartPathFilter()
	{
		assert(PEPPlusMath::IsKLibPartPackagePath("/KLib/Assets/Parts/Production/Powder/MM/Sand/MI_SandBox"));
		assert(PEPPlusMath::IsKLibPartPackagePath("/KModelLib/Assets/Parts/Production/Powder/MM/Sand/MI_SandBox"));
		assert(PEPPlusMath::IsKLibPartPackagePath("/KModelLib/Assets/Parts/Packaged/Items/Gas/Material/MI_PChlorin"));
		assert(!PEPPlusMath::IsKLibPartPackagePath("/KLib/Assets/Buildings/ModularExtractor/Mesh/Materials/MI_Stator"));
		assert(!PEPPlusMath::IsKLibPartPackagePath("/Game/FactoryGame/MasterMaterials/MM_FactoryBaked"));
	}

	void TestFreshSaveHubStarterOre()
	{
		assert(PEPPlusMath::ComputeMissingHubStarterOre(0) == 15);
		assert(PEPPlusMath::ComputeMissingHubStarterOre(10) == 5);
		assert(PEPPlusMath::ComputeMissingHubStarterOre(15) == 0);
		assert(PEPPlusMath::ComputeMissingHubStarterOre(20) == 0);
		assert(PEPPlusMath::ComputeMissingHubStarterOre(-3) == 15);
		assert(PEPPlusMath::ShouldGrantFreshSaveHubStarterOre(false, false, 0, 0));
		assert(PEPPlusMath::ShouldGrantFreshSaveHubStarterOre(false, false, 15, 5));
		assert(!PEPPlusMath::ShouldGrantFreshSaveHubStarterOre(false, false, 0, 15));
		assert(!PEPPlusMath::ShouldGrantFreshSaveHubStarterOre(true, false, 0, 0));
		assert(!PEPPlusMath::ShouldGrantFreshSaveHubStarterOre(false, true, 0, 0));
		assert(!PEPPlusMath::ShouldGrantFreshSaveHubStarterOre(false, false, 120, 0));
	}

	void TestExtractorRestrictionAndScienceScaling()
	{
		assert(PEPPlusMath::ShouldWidenExtractorNodeRestriction("BP_ResourceNode_C"));
		assert(!PEPPlusMath::ShouldWidenExtractorNodeRestriction("FGResourceNode"));
		assert(!PEPPlusMath::ShouldWidenExtractorNodeRestriction("BP_GeyserNode_C"));
		assert(!PEPPlusMath::ShouldWidenExtractorNodeRestriction("BP_FrackingSatellite_C"));
		assert(PEPPlusMath::ComputeSciencePerHardDrive(0) == 20);
		assert(PEPPlusMath::ComputeSciencePerHardDrive(1) == 5);
		assert(PEPPlusMath::ComputeSciencePerHardDrive(2) == 10);
		assert(PEPPlusMath::ComputeSciencePerHardDrive(3) == 2);
		assert(PEPPlusMath::ComputeSciencePerHardDrive(99) == 0);
	}

	void TestSingleFoundationNodeBounds()
	{
		// Dirt/Loam/Peat: SM_DirtNode
		assert(PEPPlusMath::FitsInsideSingleFoundation(-1.1, -0.6, 832.8, 832.2, 0.36, 0.36));
		// Kerr Crystal: SM_KerrNode (KModelLib 2026.4.826 & 2026.4.851)
		assert(PEPPlusMath::FitsInsideSingleFoundation(-21.1, 4.9, 488.1, 536.5, 0.40, 0.40));
		assert(PEPPlusMath::FitsInsideSingleFoundation(15.3, 4.8, 527.1, 541.7, 0.40, 0.40));
		// Crude Oil: vanilla 1.2 SM_ResourceNode_Oil_01
		assert(PEPPlusMath::FitsInsideSingleFoundation(-22.2, 18.5, 368.0, 353.3, 0.85, 0.85));
		// Algal Mass: SF+ SM_FrackingNode_Small_01
		assert(PEPPlusMath::FitsInsideSingleFoundation(3.6, -2.7, 628.6, 617.9, 0.48, 0.48));
		// Regression guard: old SM_FrackingNode_Mid_01 @ 0.34 overhung 1x1 foundation!
		assert(!PEPPlusMath::FitsInsideSingleFoundation(62.6, 6.6, 1594.2, 1382.7, 0.34, 0.34));
	}

	void TestDualVersionDetectionAndReconciliation()
	{
		using PEPPlusMath::ESFPlusVariant;

		assert(PEPPlusMath::ClassifySFPlusSemVer(2026, 4, 826) == ESFPlusVariant::v826);
		assert(PEPPlusMath::ClassifySFPlusSemVer(2026, 4, 850) == ESFPlusVariant::v826);
		assert(PEPPlusMath::ClassifySFPlusSemVer(2026, 4, 851) == ESFPlusVariant::v851Plus);
		assert(PEPPlusMath::ClassifySFPlusSemVer(2026, 5, 0) == ESFPlusVariant::v851Plus);
		assert(PEPPlusMath::ClassifySFPlusSemVer(2027, 1, 0) == ESFPlusVariant::v851Plus);
		assert(PEPPlusMath::ClassifySFPlusSemVer(0, 0, 0) == ESFPlusVariant::Unknown);
		assert(PEPPlusMath::ClassifySFPlusSemVer(2026, 4, 825) == ESFPlusVariant::Unknown);

		// Primary check + fallback feature probe + dev-build AltShop promotion
		assert(PEPPlusMath::ResolveSFPlusVariant(2026, 4, 826, false, true) == ESFPlusVariant::v826);
		assert(PEPPlusMath::ResolveSFPlusVariant(2026, 4, 826, true, true) == ESFPlusVariant::v851Plus);
		assert(PEPPlusMath::ResolveSFPlusVariant(2026, 4, 851, true, true) == ESFPlusVariant::v851Plus);
		assert(PEPPlusMath::ResolveSFPlusVariant(0, 0, 0, true, true) == ESFPlusVariant::v851Plus);
		assert(PEPPlusMath::ResolveSFPlusVariant(0, 0, 0, false, true) == ESFPlusVariant::v826);
		assert(PEPPlusMath::ResolveSFPlusVariant(0, 0, 0, false, false) == ESFPlusVariant::Unknown);

		// Tier-to-science mapping
		assert(PEPPlusMath::ResolveScienceTierForTechTier(0) == 0);
		assert(PEPPlusMath::ResolveScienceTierForTechTier(4) == 0);
		assert(PEPPlusMath::ResolveScienceTierForTechTier(5) == 1);
		assert(PEPPlusMath::ResolveScienceTierForTechTier(6) == 2);
		assert(PEPPlusMath::ResolveScienceTierForTechTier(7) == 2);
		assert(PEPPlusMath::ResolveScienceTierForTechTier(8) == 3);
		assert(PEPPlusMath::ResolveScienceTierForTechTier(10) == 3);

		// Explicit delivery names (826 + 851 AltShop)
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_T02_Research_01") == 0);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_T03_Research_07") == 0);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_T05_Research_08") == 1);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_T06_Research_03") == 2);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_T07_Research_06") == 2);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_T08_Research_01") == 3);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_T10_Research_01") == 3);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_DT_T02_Research_01") == 0);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_DT_T05_Research_04") == 1);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_DT_T06_Research_03") == 2);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_DT_T07_Research_02") == 2);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_DT_T09_Research_04") == 3);
		assert(PEPPlusMath::ComputeScaledScienceCost(1, 2) == 10);

		// Data-driven Delivery visual polish gating (826/851 vs 858 DT_T06_Research_03 & DT_AltShop_*)
		assert(PEPPlusMath::ShouldApplyScienceVisualPolishToDeliveryTask("DT_T06_Research_03", true));
		assert(!PEPPlusMath::ShouldApplyScienceVisualPolishToDeliveryTask("DT_T06_Research_03", false));
		assert(!PEPPlusMath::ShouldApplyScienceVisualPolishToDeliveryTask("DT_AltShop_DT_T06_Research_03", true));
		assert(!PEPPlusMath::ShouldApplyScienceVisualPolishToDeliveryTask("DT_AltShop_Phase_0", true));
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockTitle(0)) == "Materials Science Unlock");
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockTitle(1)) == "Manufacturing Science Unlock");
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockTitle(2)) == "Electrical Science Unlock");
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockTitle(3)) == "Chemical Science Unlock");
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockDescription(0)).find("Materials Science") != std::string_view::npos);
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockDescription(1)).find("Manufacturing Science") != std::string_view::npos);
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockDescription(2)).find("Electrical Science") != std::string_view::npos);
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockDescription(3)).find("Chemical Science") != std::string_view::npos);
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockTitle(99)).empty());
		assert(std::string_view(PEPPlusMath::GetDeliveryScienceUnlockDescription(99)).empty());
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Phase_0") == 0);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Phase_1") == 0);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Phase_2") == 1);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Phase_3") == 2);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Phase_4") == 3);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Phase_5") == 3);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Other_Mam_Schematic_Trees_Cryolit_4_2") == 0);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Other_Mam_Schematic_Trees_Sulfur_5_5") == 1);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Other_Mam_Slugs_2_4_Syntheticpowershard") == 3);
		assert(PEPPlusMath::ResolveScienceTierForDeliveryTaskName("DT_AltShop_Mam_Alt_Tree_2_7") == -1);

		// Milestone & category tier parsing
		assert(PEPPlusMath::ParseSFPlusMilestoneTierFromName("Schematic_SF+_T6_0_C") == 6);
		assert(PEPPlusMath::ParseSFPlusMilestoneTierFromName("Schematic_SF+_T10_0_C") == 10);
		assert(PEPPlusMath::ParseSFPlusMilestoneTierFromName("BP_DeliveryTier07_C") == 7);
		assert(PEPPlusMath::ParseSFPlusMilestoneTierFromName("BP_DeliveryAlternateShop_C") == -1);

		// Multi-HD science cost scaling (DT_AltShop_Phase_0..5)
		assert(PEPPlusMath::ComputeScaledScienceCost(1, 0) == 20);
		assert(PEPPlusMath::ComputeScaledScienceCost(2, 0) == 40);
		assert(PEPPlusMath::ComputeScaledScienceCost(4, 1) == 20);
		assert(PEPPlusMath::ComputeScaledScienceCost(4, 2) == 40);
		assert(PEPPlusMath::ComputeScaledScienceCost(6, 3) == 12);
		assert(PEPPlusMath::ComputeScaledScienceCost(0, 1) == 5);

		// Slug DNA starter budgets (826 vs 851+)
		const auto Budget826 = PEPPlusMath::GetSlugDnaStarterBudget(ESFPlusVariant::v826);
		assert(Budget826.Blue == 50 && Budget826.Yellow == 115 && Budget826.Purple == 60);
		const auto Budget851 = PEPPlusMath::GetSlugDnaStarterBudget(ESFPlusVariant::v851Plus);
		assert(Budget851.Blue == 25 && Budget851.Yellow == 25 && Budget851.Purple == 25);
		const auto BudgetUnknown = PEPPlusMath::GetSlugDnaStarterBudget(ESFPlusVariant::Unknown);
		assert(BudgetUnknown.Blue == 50 && BudgetUnknown.Yellow == 115 && BudgetUnknown.Purple == 60);
	}
} // namespace

int main()
{
	TestDistanceThresholds();
	TestAtmosphereCollectorPower();
	TestRecipeRemovalFilters();
	TestKLibPartPathFilter();
	TestFreshSaveHubStarterOre();
	TestExtractorRestrictionAndScienceScaling();
	TestSingleFoundationNodeBounds();
	TestDualVersionDetectionAndReconciliation();
	std::cout << "[PASS] All PEPPlus C++20 unit tests passed.\n";
	return 0;
}
