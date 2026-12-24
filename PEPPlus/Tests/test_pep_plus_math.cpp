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
	std::cout << "[PASS] All PEPPlus C++20 unit tests passed.\n";
	return 0;
}
