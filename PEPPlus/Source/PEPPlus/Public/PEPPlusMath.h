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

	enum class ESFPlusVariant : uint8_t
	{
		Unknown = 0,
		v826 = 1,
		v851Plus = 2,
	};

	constexpr const char* SFPlusVariantToString(ESFPlusVariant Variant) noexcept
	{
		switch (Variant)
		{
		case ESFPlusVariant::v826: return "2026.4.826";
		case ESFPlusVariant::v851Plus: return "2026.4.851+";
		case ESFPlusVariant::Unknown:
		default: return "Unknown";
		}
	}

	constexpr ESFPlusVariant ClassifySFPlusSemVer(int64_t Major, int64_t Minor, int64_t Patch) noexcept
	{
		if (Major <= 0)
		{
			return ESFPlusVariant::Unknown;
		}
		if (Major > 2026
			|| (Major == 2026 && Minor > 4)
			|| (Major == 2026 && Minor == 4 && Patch >= 851))
		{
			return ESFPlusVariant::v851Plus;
		}
		if (Major == 2026 && Minor == 4 && Patch >= 826)
		{
			return ESFPlusVariant::v826;
		}
		return ESFPlusVariant::Unknown;
	}

	constexpr ESFPlusVariant ResolveSFPlusVariant(
		int64_t Major,
		int64_t Minor,
		int64_t Patch,
		bool bHasAltShopProbe,
		bool bHasCoreDeliveryProbe) noexcept
	{
		const ESFPlusVariant SemVerVariant = ClassifySFPlusSemVer(Major, Minor, Patch);
		if (SemVerVariant != ESFPlusVariant::Unknown)
		{
			if (SemVerVariant == ESFPlusVariant::v826 && bHasAltShopProbe)
			{
				return ESFPlusVariant::v851Plus;
			}
			return SemVerVariant;
		}
		if (bHasAltShopProbe)
		{
			return ESFPlusVariant::v851Plus;
		}
		if (bHasCoreDeliveryProbe)
		{
			return ESFPlusVariant::v826;
		}
		return ESFPlusVariant::Unknown;
	}

	constexpr int32_t ResolveScienceTierForTechTier(int32_t TechTier) noexcept
	{
		if (TechTier <= 4)
		{
			return 0; // Materials Science (T0-T4 / Phase 0-1)
		}
		if (TechTier == 5)
		{
			return 1; // Manufacturing Science (T5 / Phase 2)
		}
		if (TechTier <= 7)
		{
			return 2; // Electrical Science (T6-T7 / Phase 3)
		}
		return 3; // Chemical Science (T8-T10 / Phase 4-5)
	}

	constexpr int32_t ParseSFPlusMilestoneTierFromName(std::string_view Name) noexcept
	{
		auto ParseDigits = [](std::string_view Text, size_t StartPos) -> int32_t
		{
			if (StartPos >= Text.size() || Text[StartPos] < '0' || Text[StartPos] > '9')
			{
				return -1;
			}
			int32_t Value = 0;
			size_t Pos = StartPos;
			while (Pos < Text.size() && Text[Pos] >= '0' && Text[Pos] <= '9')
			{
				Value = (Value * 10) + static_cast<int32_t>(Text[Pos] - '0');
				++Pos;
			}
			return Value;
		};

		constexpr std::string_view kMilestonePrefix = "Schematic_SF+_T";
		const size_t MilePos = Name.find(kMilestonePrefix);
		if (MilePos != std::string_view::npos)
		{
			return ParseDigits(Name, MilePos + kMilestonePrefix.size());
		}

		constexpr std::string_view kCategoryPrefix = "BP_DeliveryTier";
		const size_t CatPos = Name.find(kCategoryPrefix);
		if (CatPos != std::string_view::npos)
		{
			return ParseDigits(Name, CatPos + kCategoryPrefix.size());
		}

		return -1;
	}

	constexpr int32_t ResolveScienceTierForDeliveryTaskName(std::string_view TaskName) noexcept
	{
		if (TaskName.starts_with("DT_T02_Research_")
			|| TaskName.starts_with("DT_T03_Research_")
			|| TaskName.starts_with("DT_AltShop_DT_T02_Research_")
			|| TaskName.starts_with("DT_AltShop_DT_T03_Research_")
			|| TaskName == "DT_AltShop_Phase_0"
			|| TaskName == "DT_AltShop_Phase_1"
			|| TaskName == "DT_AltShop_Other_Mam_Schematic_Trees_Cryolit_4_2")
		{
			return 0;
		}
		if (TaskName.starts_with("DT_T05_Research_")
			|| TaskName.starts_with("DT_AltShop_DT_T05_Research_")
			|| TaskName == "DT_AltShop_Phase_2"
			|| TaskName == "DT_AltShop_Other_Mam_Schematic_Trees_Sulfur_5_5")
		{
			return 1;
		}
		if (TaskName.starts_with("DT_T06_Research_")
			|| TaskName.starts_with("DT_T07_Research_")
			|| TaskName.starts_with("DT_AltShop_DT_T06_Research_")
			|| TaskName.starts_with("DT_AltShop_DT_T07_Research_")
			|| TaskName == "DT_AltShop_Phase_3")
		{
			return 2;
		}
		if (TaskName.starts_with("DT_T08_Research_")
			|| TaskName.starts_with("DT_T09_Research_")
			|| TaskName.starts_with("DT_T10_Research_")
			|| TaskName.starts_with("DT_AltShop_DT_T08_Research_")
			|| TaskName.starts_with("DT_AltShop_DT_T09_Research_")
			|| TaskName.starts_with("DT_AltShop_DT_T10_Research_")
			|| TaskName == "DT_AltShop_Phase_4"
			|| TaskName == "DT_AltShop_Phase_5"
			|| TaskName == "DT_AltShop_Other_Mam_Slugs_2_4_Syntheticpowershard")
		{
			return 3;
		}
		return -1;
	}

	constexpr int32_t ComputeScaledScienceCost(int32_t HardDriveCount, int32_t ScienceTierIndex) noexcept
	{
		const int32_t SafeCount = HardDriveCount > 0 ? HardDriveCount : 1;
		return SafeCount * ComputeSciencePerHardDrive(ScienceTierIndex);
	}

	/**
	 * Delivery Research contracts that actually replaced Desc_HardDrive_C get Science
	 * title/description/icon polish. Contracts without a Hard Drive (such as DT_T06_Research_03
	 * in SF+ 2026.4.858+, converted into Cobalt Ingot Point Contract) and DT_AltShop_* entries
	 * (which carry their own recipe icon/title) keep their native visuals untouched.
	 */
	constexpr bool ShouldApplyScienceVisualPolishToDeliveryTask(
		std::string_view TaskName,
		bool bHadHardDriveCost) noexcept
	{
		return bHadHardDriveCost && !TaskName.starts_with("DT_AltShop_");
	}

	constexpr const char* GetDeliveryScienceUnlockTitle(int32_t ScienceTierIndex) noexcept
	{
		switch (ScienceTierIndex)
		{
		case 0: return "Materials Science Unlock";
		case 1: return "Manufacturing Science Unlock";
		case 2: return "Electrical Science Unlock";
		case 3: return "Chemical Science Unlock";
		default: return "";
		}
	}

	constexpr const char* GetDeliveryScienceUnlockDescription(int32_t ScienceTierIndex) noexcept
	{
		switch (ScienceTierIndex)
		{
		case 0: return "Submit Completed Materials Science to unlock this alternate recipe.";
		case 1: return "Submit Completed Manufacturing Science to unlock this alternate recipe.";
		case 2: return "Submit Completed Electrical Science to unlock this alternate recipe.";
		case 3: return "Submit Completed Chemical Science to unlock this alternate recipe.";
		default: return "";
		}
	}

	struct FSlugDnaStarterBudget
	{
		int32_t Blue;
		int32_t Yellow;
		int32_t Purple;
	};

	constexpr FSlugDnaStarterBudget GetSlugDnaStarterBudget(ESFPlusVariant Variant) noexcept
	{
		if (Variant == ESFPlusVariant::v851Plus)
		{
			// SF+ 2026.4.851+: 2 DNA MAM + 2x10 DNA (2 eggs) = 22 min (+3 margin) per color.
			return FSlugDnaStarterBudget{ 25, 25, 25 };
		}
		// SF+ 2026.4.826: Blue 20+25=45 (+5), Yellow 10+100=110 (+5), Purple 5+50=55 (+5).
		return FSlugDnaStarterBudget{ 50, 115, 60 };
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
