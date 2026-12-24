#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace PEPPlusMath
{
	inline constexpr int32_t kHubStarterSiteriteRequired = 15;
	inline constexpr int32_t kFreshSaveMaxPlayDurationSec = 60;

	inline constexpr double kExtractorRebindMaxHorizCm = 350.0;
	inline constexpr double kExtractorRebindMaxVertCm = 500.0;
	inline constexpr double kStaleNodeDistanceCm = 600.0;
	inline constexpr double kStaleModularMasterDistanceCm = 1200.0;

	inline constexpr float kAtmoCollectorLowPowerMw = 5.0f;
	inline constexpr float kAtmoCollectorHighPowerMw = 15.0f;
	inline constexpr float kAtmoCollectorDefaultPowerMw = 20.0f;

	inline constexpr double kCompactDefaultClearanceHalfCm = 320.0;
	inline constexpr double kCompactDefaultAimHalfCm = 240.0;
	inline constexpr double kSingleFoundationHalfCm = 400.0;

	constexpr bool FitsInsideSingleFoundation(
		double OriginX,
		double OriginY,
		double HalfExtentX,
		double HalfExtentY,
		double ScaleX,
		double ScaleY,
		double MaxHalfCm = kSingleFoundationHalfCm) noexcept
	{
		const double MaxReachX = ((OriginX < 0.0 ? -OriginX : OriginX) + HalfExtentX) * ScaleX;
		const double MaxReachY = ((OriginY < 0.0 ? -OriginY : OriginY) + HalfExtentY) * ScaleY;
		return MaxReachX <= MaxHalfCm && MaxReachY <= MaxHalfCm;
	}

	constexpr double ComputeDistanceSq3d(double Dx, double Dy, double Dz) noexcept
	{
		return (Dx * Dx) + (Dy * Dy) + (Dz * Dz);
	}

	constexpr bool IsWithinExtractorRebindRange(double Dx, double Dy, double Dz) noexcept
	{
		const double HorizSq = (Dx * Dx) + (Dy * Dy);
		const double AbsDz = Dz < 0.0 ? -Dz : Dz;
		return HorizSq <= (kExtractorRebindMaxHorizCm * kExtractorRebindMaxHorizCm)
			&& AbsDz <= kExtractorRebindMaxVertCm;
	}

	constexpr bool IsDistanceBeyondThreshold(double Dx, double Dy, double Dz, double ThresholdCm) noexcept
	{
		return ComputeDistanceSq3d(Dx, Dy, Dz) > (ThresholdCm * ThresholdCm);
	}

	constexpr float ResolveAtmosphereCollectorPowerMw(
		std::string_view FactoryClassName,
		std::string_view RecipeClassName,
		float DefaultPowerMw) noexcept
	{
		if (FactoryClassName != "SKBK_Build_AtmosphereCollector_MK1_C")
		{
			return DefaultPowerMw;
		}
		if (RecipeClassName == "SKBK_Recipe_HarvestWater_C")
		{
			return kAtmoCollectorLowPowerMw;
		}
		if (RecipeClassName == "Gen_PEPPlus_Recipe_HarvestWater_HighOutput")
		{
			return kAtmoCollectorHighPowerMw;
		}
		return DefaultPowerMw;
	}

	inline constexpr std::array<std::string_view, 4> kRemovedWaterPumpRecipeNames = {
		"Recipe_AB_MiniExtractor_C",
		"Recipe_WaterPump_C",
		"Recipe_WaterPump_Mk2_C",
		"Recipe_WaterPumpMk2_C",
	};

	constexpr bool IsKnownWaterPumpRecipeName(std::string_view RecipeClassName) noexcept
	{
		for (std::string_view Candidate : kRemovedWaterPumpRecipeNames)
		{
			if (RecipeClassName == Candidate)
			{
				return true;
			}
		}
		return false;
	}

	constexpr bool ShouldRemoveWaterPumpBuildable(
		bool bIsWaterPumpSubclass,
		std::string_view BuildableClassName) noexcept
	{
		if (!bIsWaterPumpSubclass)
		{
			return false;
		}
		if (BuildableClassName.find("BioWater") != std::string_view::npos
			|| BuildableClassName.find("Algal") != std::string_view::npos)
		{
			return false;
		}
		return true;
	}

	inline constexpr std::array<std::string_view, 13> kRemovedPepScienceUploaderRecipeNames = {
		"SKBK_BuildRecipe_ScienceKiosk_C",
		"SKBK_BuildRecipe_MatSciProcessor_C",
		"SKBK_BuildRecipe_MfgSciProcessor_C",
		"SKBK_BuildRecipe_ElecSciProcessor_C",
		"SKBK_BuildRecipe_ChemSciProcessor_C",
		"SKBK_ProcessRecipe_MatSci_C",
		"SKBK_ProcessRecipe_MfgSci_C",
		"SKBK_ProcessRecipe_ElecSci_C",
		"SKBK_ProcessRecipe_ChemSci_C",
		"SKBK_Recipe_CoalLiquifaction_Impure_C",
		"SKBK_Recipe_CoalLiquifaction_Normal_C",
		"SKBK_Recipe_CoalLiquifaction_Pure_C",
		"SKBK_Recipe_Hoverpack_C",
	};

	constexpr bool IsRemovedPepScienceUploaderRecipeName(std::string_view RecipeClassName) noexcept
	{
		for (std::string_view Candidate : kRemovedPepScienceUploaderRecipeNames)
		{
			if (RecipeClassName == Candidate)
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * Matches KLib / KModelLib item/part packages (excludes buildings and non-KMods assets).
	 */
	constexpr bool IsKLibPartPackagePath(std::string_view PackagePath) noexcept
	{
		return PackagePath.starts_with("/KLib/Assets/Parts/")
			|| PackagePath.starts_with("/KModelLib/Assets/Parts/");
	}

	/**
	 * Vanilla & SF+ extractors restrict placement to BP_ResourceNode_C (a Blueprint sibling
	 * of APEPPlusResourceNode under AFGResourceNode). Widening BP_ResourceNode_C to
	 * AFGResourceNode preserves Geyser/Fracking exclusions while accepting PEPPlus nodes.
	 */
	constexpr bool ShouldWidenExtractorNodeRestriction(std::string_view RestrictClassName) noexcept
	{
		return RestrictClassName == "BP_ResourceNode_C";
	}

	/**
	 * Option A tiered PEP Cooked Science cost per Hard Drive:
	 *   0 = MatSci (20), 1 = MfgSci (5), 2 = ElecSci (10), 3 = ChemSci (2).
	 */
	constexpr int32_t ComputeSciencePerHardDrive(int32_t ScienceTierIndex) noexcept
	{
		switch (ScienceTierIndex)
		{
		case 0: return 20;
		case 1: return 5;
		case 2: return 10;
		case 3: return 2;
		default: return 0;
		}
	}

	constexpr int32_t ComputeMissingHubStarterOre(
		int32_t CurrentCount,
		int32_t RequiredCount = kHubStarterSiteriteRequired) noexcept
	{
		if (RequiredCount <= 0 || CurrentCount >= RequiredCount)
		{
			return 0;
		}
		return CurrentCount > 0 ? (RequiredCount - CurrentCount) : RequiredCount;
	}

	constexpr bool ShouldGrantFreshSaveHubStarterOre(
		bool bHasBuiltHub,
		bool bPurchasedPepTier0,
		int32_t TotalPlayDurationSec,
		int32_t CurrentOreCount,
		int32_t RequiredOreCount = kHubStarterSiteriteRequired) noexcept
	{
		if (bHasBuiltHub || bPurchasedPepTier0)
		{
			return false;
		}
		if (TotalPlayDurationSec > kFreshSaveMaxPlayDurationSec)
		{
			return false;
		}
		return ComputeMissingHubStarterOre(CurrentOreCount, RequiredOreCount) > 0;
	}
} // namespace PEPPlusMath
