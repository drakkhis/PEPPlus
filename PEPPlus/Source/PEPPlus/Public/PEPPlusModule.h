#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "PEPPlusMath.h"
#include "UObject/ObjectKey.h"
#include "UObject/WeakObjectPtr.h"

DECLARE_LOG_CATEGORY_EXTERN(LogPEPPlus, Log, All);

class AActor;
class AFGBuildable;
class AFGBuildableBlueprintDesigner;
class AFGBuildableFactory;
class AFGBuildableResourceExtractorBase;
class AFGCharacterPlayer;
class AFGPlayerController;
class AFGRecipeManager;
class AFGResourceNode;
class AFGSchematicManager;
class AFGWorldSettings;
class UClass;
class UFGItemDescriptor;
class UFGRecipe;
class UFGSchematic;
class UMaterial;
class UMaterialInstanceConstant;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UWorld;

enum class ESchematicUnlockFlags : uint8;

template <typename TCallable>
struct TCallScope;

struct FBlueprintRecord;

struct FPEPPlusBlueprintStash
{
	TWeakObjectPtr<AActor> ExtractableResource;
	TWeakObjectPtr<AFGResourceNode> ResourceNode;
	TWeakObjectPtr<AActor> MasterBuilding;
	bool bHadExtractableResource = false;
	bool bHadMasterBuilding = false;
};

class FPEPPlusModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	static PEPPlusMath::ESFPlusVariant GetDetectedSFPlusVariant();
	static const FString& GetDetectedSFPlusVersionString();
	static PEPPlusMath::ESFPlusVariant EnsureSFPlusVariantDetected(UWorld* World = nullptr);

private:
	static void HandleDesignerBeforeSaveBlueprint(
		TCallScope<void(*)(AFGBuildableBlueprintDesigner*, FBlueprintRecord, AFGPlayerController*, bool)>& Scope,
		AFGBuildableBlueprintDesigner* Designer,
		FBlueprintRecord BlueprintRecord,
		AFGPlayerController* Controller,
		bool bUpdateLastEditedBy);

	static void HandleDesignerAfterSaveBlueprint(
		AFGBuildableBlueprintDesigner* Designer,
		FBlueprintRecord BlueprintRecord,
		AFGPlayerController* Controller,
		bool bUpdateLastEditedBy);

	static void HandleDesignerBeforeDismantleCurrentBuildables(
		TCallScope<void(*)(AFGBuildableBlueprintDesigner*, AFGPlayerController*)>& Scope,
		AFGBuildableBlueprintDesigner* Designer,
		AFGPlayerController* Controller);

	static void HandleDesignerAfterDismantleCurrentBuildables(
		AFGBuildableBlueprintDesigner* Designer,
		AFGPlayerController* Controller);

	static void HandleBuildablePostSerializedFromBlueprint(
		AFGBuildable* Buildable,
		bool bIsBlueprintWorld);

	static void HandleExtractorBeforeBeginPlay(
		TCallScope<void(*)(AFGBuildableResourceExtractorBase*)>& Scope,
		AFGBuildableResourceExtractorBase* Extractor);

	static void HandleFactoryGetProducingPowerConsumptionBase(
		TCallScope<float(*)(const AFGBuildableFactory*)>& Scope,
		const AFGBuildableFactory* Factory);

	static void HandleSchematicManagerAfterBeginPlay(AFGSchematicManager* SchematicManager);
	static void HandleSchematicManagerAfterGiveAccessToSchematics(
		AFGSchematicManager* SchematicManager,
		const TArray<TSubclassOf<UFGSchematic>>& SchematicClasses,
		AFGCharacterPlayer* AccessInstigator,
		ESchematicUnlockFlags UnlockFlags);
	static void EnsureMamDeliveryTabUnlocked(AFGSchematicManager* SchematicManager);

	static void HandleRecipeManagerBeforeAddAvailableRecipe(
		TCallScope<void(*)(AFGRecipeManager*, TSubclassOf<UFGRecipe>)>& Scope,
		AFGRecipeManager* RecipeManager,
		TSubclassOf<UFGRecipe> Recipe);

	static void HandleRecipeManagerBeforeAddAvailableRecipes(
		TCallScope<void(*)(AFGRecipeManager*, TArray<TSubclassOf<UFGRecipe>>)>& Scope,
		AFGRecipeManager* RecipeManager,
		TArray<TSubclassOf<UFGRecipe>> Recipes);

	static void HandleWorldSettingsBeforeNotifyBeginPlay(
		TCallScope<void(*)(AFGWorldSettings*)>& Scope,
		AFGWorldSettings* WorldSettings);

	static void HandleAfterGatherConveyorItemDescriptors(
		UWorld* WorldContext,
		TArray<TSubclassOf<UFGItemDescriptor>>& OutItemDescriptors);

	static void HandlePlayerAfterBeginPlay(AFGCharacterPlayer* Player);
	static void EnsureFreshSaveHubStarterOre(AFGCharacterPlayer* Player);

	static void RepairBrokenKLibItemMaterials(
		const TArray<TSubclassOf<UFGItemDescriptor>>* ExtraDescriptors = nullptr);

	static bool RepairKLibStaticMeshMaterials(
		UStaticMesh* StaticMesh,
		UMaterial* BaseFactoryBaked,
		int32& OutSlotsRepaired,
		int32& OutUserDataCleared);

	static bool TryRebindExtractorToLocalNode(
		AFGBuildableResourceExtractorBase* Extractor,
		bool bBeforeBeginPlay);

	static void ScheduleDeferredExtractorRebind(AFGBuildableResourceExtractorBase* Extractor);
	static void StashAndClearBuildableForBlueprintSave(AFGBuildable* Buildable);
	static void RestoreBuildableAfterBlueprintSave(AFGBuildable* Buildable);
	static bool IsRemovedRecipe(const UClass* RecipeClass);
	static void StripRemovedRecipesFromSchematics(AFGSchematicManager* SchematicManager);
	static void WidenExtractorNodeTypeRestrictions();
	static void ReconcileHardDriveCostsAndAudit(UWorld* World);
	static int32 AuditRemainingHardDriveCosts(bool bLogWarnings);
	static void ReconcileSlugDnaStarterGrant(UWorld* World);
	static void RegisterVersionParitySubsystem(UWorld* World);
	static void PruneTrackedMaps();

	FDelegateHandle DesignerBeforeSaveBlueprintHandle;
	FDelegateHandle DesignerAfterSaveBlueprintHandle;
	FDelegateHandle DesignerBeforeDismantleHandle;
	FDelegateHandle DesignerAfterDismantleHandle;
	FDelegateHandle BuildablePostSerializeFromBlueprintHandle;
	FDelegateHandle ExtractorBeginPlayHandle;
	FDelegateHandle FactoryGetProducingPowerBaseHandle;
	FDelegateHandle SchematicManagerBeginPlayHandle;
	FDelegateHandle SchematicManagerGiveAccessHandle;
	FDelegateHandle RecipeManagerAddAvailableRecipeHandle;
	FDelegateHandle RecipeManagerAddAvailableRecipesHandle;
	FDelegateHandle WorldSettingsNotifyBeginPlayHandle;
	FDelegateHandle GatherConveyorItemDescriptorsHandle;
	FDelegateHandle PlayerBeginPlayHandle;

	static TMap<TObjectKey<AFGBuildable>, FPEPPlusBlueprintStash> SerializationStashes;
	static TSet<TObjectKey<AFGBuildable>> BlueprintPreviewActors;
	static TSet<TObjectKey<AFGBuildableResourceExtractorBase>> PendingBlueprintExtractors;
	static TMap<TObjectKey<AFGBuildableBlueprintDesigner>, TArray<TWeakObjectPtr<AFGBuildable>>> PendingClearDesignerBuildables;
	static TMap<TObjectKey<UMaterialInstanceConstant>, TWeakObjectPtr<UMaterialInstanceDynamic>> RepairedKLibMaterials;
	static TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> RootedRepairedKLibMaterials;
	static TArray<TWeakObjectPtr<UObject>> RootedScienceAssets;
	static TSet<TObjectKey<UWorld>> CheckedFreshSaveWorlds;
	static PEPPlusMath::ESFPlusVariant DetectedSFPlusVariant;
	static FString DetectedSFPlusVersionString;
	static bool bSFPlusVariantDetected;
	static bool bHardDriveAuditLoggedOnce;
	static bool bSlugDnaGrantLoggedOnce;
	static FName Name_AtmoCollectorClass;
	static FName Name_HarvestWaterLowRecipe;
	static FName Name_HarvestWaterHighRecipe;
};
