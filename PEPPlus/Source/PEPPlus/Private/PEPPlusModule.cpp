#include "PEPPlusModule.h"

#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableBlueprintDesigner.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractorBase.h"
#include "Buildables/FGBuildableWaterPump.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FGCharacterPlayer.h"
#include "FGConveyorChainSubsystem.h"
#include "FGConveyorItemRenderTargetWriter.h"
#include "FGDismantleInterface.h"
#include "FGGameState.h"
#include "FGInventoryComponent.h"
#include "FGRecipe.h"
#include "FGRecipeManager.h"
#include "FGResearchManager.h"
#include "FGResearchTree.h"
#include "FGSchematic.h"
#include "FGSchematicManager.h"
#include "FGTutorialIntroManager.h"
#include "FGWorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CoreMiscDefines.h"
#include "Patching/NativeHookManager.h"
#include "PEPPlusMath.h"
#include "PEPPlusResourceNode.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Resources/FGExtractableResourceInterface.h"
#include "Resources/FGItemDescriptor.h"
#include "Resources/FGResourceNode.h"
#include "Resources/FGResourceNodeBase.h"
#include "TimerManager.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "Unlocks/FGUnlock.h"
#include "Unlocks/FGUnlockRecipe.h"

#include <limits>
#include <string_view>

DEFINE_LOG_CATEGORY_STATIC(LogPEPPlus, Log, All);

TMap<TObjectKey<AFGBuildable>, FPEPPlusBlueprintStash> FPEPPlusModule::SerializationStashes;
TSet<TObjectKey<AFGBuildable>> FPEPPlusModule::BlueprintPreviewActors;
TSet<TObjectKey<AFGBuildableResourceExtractorBase>> FPEPPlusModule::PendingBlueprintExtractors;
TMap<TObjectKey<AFGBuildableBlueprintDesigner>, TArray<TWeakObjectPtr<AFGBuildable>>>
	FPEPPlusModule::PendingClearDesignerBuildables;
TMap<TObjectKey<UMaterialInstanceConstant>, TWeakObjectPtr<UMaterialInstanceDynamic>>
	FPEPPlusModule::RepairedKLibMaterials;
TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> FPEPPlusModule::RootedRepairedKLibMaterials;
TSet<TObjectKey<UWorld>> FPEPPlusModule::CheckedFreshSaveWorlds;
FName FPEPPlusModule::Name_AtmoCollectorClass(NAME_None);
FName FPEPPlusModule::Name_HarvestWaterLowRecipe(NAME_None);
FName FPEPPlusModule::Name_HarvestWaterHighRecipe(NAME_None);

namespace
{
	const TCHAR* PropName_ResourceToProduce = TEXT("mResourceToProduce");
	const TCHAR* PropName_MasterBuilding = TEXT("mMasterBuilding");
	const TCHAR* PropName_ExtractableResource = TEXT("mExtractableResource");
	const TCHAR* PropName_ExtractResourceNode = TEXT("mExtractResourceNode");
	const TCHAR* PropName_CurrentRecipe = TEXT("mCurrentRecipe");
	const TCHAR* PropName_ConveyorMesh = TEXT("mConveyorMesh");
	const TCHAR* PropName_ConveyorInstance = TEXT("mConveyorInstance");
	const TCHAR* PropName_MidConveyorInstance = TEXT("mMidConveyorInstance");
	const TCHAR* PropName_FarConveyorInstance = TEXT("mFarConveyorInstance");

	bool ReadObjectProperty(const UObject* Obj, const TCHAR* PropName, UObject*& OutValue)
	{
		OutValue = nullptr;
		if (!Obj)
		{
			return false;
		}
		if (const FObjectPropertyBase* ObjProp = FindFProperty<FObjectPropertyBase>(Obj->GetClass(), PropName))
		{
			OutValue = ObjProp->GetObjectPropertyValue_InContainer(Obj);
			return true;
		}
		return false;
	}

	bool WriteObjectProperty(UObject* Obj, const TCHAR* PropName, UObject* Value)
	{
		if (!Obj)
		{
			return false;
		}
		if (const FObjectPropertyBase* ObjProp = FindFProperty<FObjectPropertyBase>(Obj->GetClass(), PropName))
		{
			ObjProp->SetObjectPropertyValue_InContainer(Obj, Value);
			return true;
		}
		return false;
	}

	bool ReadClassProperty(const UObject* Obj, const TCHAR* PropName, UClass*& OutClass)
	{
		OutClass = nullptr;
		if (!Obj)
		{
			return false;
		}
		if (const FClassProperty* ClassProp = FindFProperty<FClassProperty>(Obj->GetClass(), PropName))
		{
			OutClass = Cast<UClass>(ClassProp->GetObjectPropertyValue_InContainer(Obj));
			return true;
		}
		return false;
	}

	bool WriteClassProperty(UObject* Obj, const TCHAR* PropName, UClass* Value)
	{
		if (!Obj)
		{
			return false;
		}
		if (const FClassProperty* ClassProp = FindFProperty<FClassProperty>(Obj->GetClass(), PropName))
		{
			ClassProp->SetObjectPropertyValue_InContainer(Obj, Value);
			return true;
		}
		return false;
	}

#if !UE_SERVER
	bool IsKLibPartObject(const UObject* Obj)
	{
		if (!Obj)
		{
			return false;
		}
		const UPackage* Pkg = Obj->GetPackage();
		if (!Pkg)
		{
			return false;
		}
		const FString PkgName = Pkg->GetName();
		const auto PkgUtf8 = StringCast<UTF8CHAR>(*PkgName);
		return PEPPlusMath::IsKLibPartPackagePath(
			std::string_view(reinterpret_cast<const char*>(PkgUtf8.Get()), PkgUtf8.Length()));
	}

	bool IsBrokenKLibFactoryBakedMIC(UMaterialInstanceConstant* MIC, const UMaterial* BaseFactoryBaked)
	{
		return IsValid(MIC)
			&& IsValid(BaseFactoryBaked)
			&& IsKLibPartObject(MIC)
			&& MIC->bHasStaticPermutationResource
			&& MIC->GetBaseMaterial() == BaseFactoryBaked;
	}

	UMaterialInstanceDynamic* GetOrCreateCleanFactoryBakedMID(
		UMaterialInstanceConstant* BrokenMIC,
		UMaterial* BaseFactoryBaked,
		TMap<TObjectKey<UMaterialInstanceConstant>, TWeakObjectPtr<UMaterialInstanceDynamic>>& Cache,
		TArray<TWeakObjectPtr<UMaterialInstanceDynamic>>& RootedList)
	{
		if (!IsValid(BrokenMIC) || !IsValid(BaseFactoryBaked))
		{
			return nullptr;
		}

		const TObjectKey<UMaterialInstanceConstant> Key(BrokenMIC);
		if (const TWeakObjectPtr<UMaterialInstanceDynamic>* Existing = Cache.Find(Key))
		{
			if (UMaterialInstanceDynamic* CachedMID = Existing->Get())
			{
				return CachedMID;
			}
		}

		UMaterialInstanceDynamic* CleanMID = UMaterialInstanceDynamic::Create(BaseFactoryBaked, GetTransientPackage());
		if (!CleanMID)
		{
			return nullptr;
		}

		TArray<const UMaterialInstance*, TInlineAllocator<16>> Chain;
		for (const UMaterialInstance* Cur = BrokenMIC; Cur != nullptr && Chain.Num() < 16; Cur = Cast<UMaterialInstance>(Cur->Parent.Get()))
		{
			Chain.Add(Cur);
		}
		for (int32 Idx = Chain.Num() - 1; Idx >= 0; --Idx)
		{
			const UMaterialInstance* Instance = Chain[Idx];
			for (const FScalarParameterValue& Entry : Instance->ScalarParameterValues)
			{
				CleanMID->SetScalarParameterValueByInfo(Entry.ParameterInfo, Entry.ParameterValue);
			}
			for (const FVectorParameterValue& Entry : Instance->VectorParameterValues)
			{
				CleanMID->SetVectorParameterValueByInfo(Entry.ParameterInfo, Entry.ParameterValue);
			}
			for (const FTextureParameterValue& Entry : Instance->TextureParameterValues)
			{
				CleanMID->SetTextureParameterValueByInfo(Entry.ParameterInfo, Entry.ParameterValue.Get());
			}
		}

		CleanMID->AddToRoot();
		Cache.Add(Key, CleanMID);
		RootedList.Add(CleanMID);
		return CleanMID;
	}
#endif // !UE_SERVER

	AActor* GetExtractorExtractableResource(const AFGBuildableResourceExtractorBase* Extractor)
	{
		if (!Extractor)
		{
			return nullptr;
		}
		static const FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(
			AFGBuildableResourceExtractorBase::StaticClass(), PropName_ExtractableResource);
		UObject* Obj = Prop ? Prop->GetObjectPropertyValue_InContainer(Extractor) : nullptr;
		return Cast<AActor>(Obj);
	}

	AFGResourceNode* GetExtractorResourceNode(const AFGBuildableResourceExtractorBase* Extractor)
	{
		if (!Extractor)
		{
			return nullptr;
		}
		static const FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(
			AFGBuildableResourceExtractorBase::StaticClass(), PropName_ExtractResourceNode);
		UObject* Obj = Prop ? Prop->GetObjectPropertyValue_InContainer(Extractor) : nullptr;
		return Cast<AFGResourceNode>(Obj);
	}

	void ClearExtractorReferences(AFGBuildableResourceExtractorBase* Extractor)
	{
		if (!Extractor)
		{
			return;
		}
		WriteObjectProperty(Extractor, PropName_ExtractableResource, nullptr);
		WriteObjectProperty(Extractor, PropName_ExtractResourceNode, nullptr);
	}

	const UClass* GetManufacturerCurrentRecipeClass(const AFGBuildableManufacturer* Manufacturer)
	{
		if (!Manufacturer)
		{
			return nullptr;
		}
		static const FClassProperty* Prop = FindFProperty<FClassProperty>(
			AFGBuildableManufacturer::StaticClass(), PropName_CurrentRecipe);
		return Prop ? Cast<UClass>(Prop->GetObjectPropertyValue_InContainer(Manufacturer)) : nullptr;
	}

	bool IsDistFromActorBeyond(const AActor* A, const AActor* B, double ThresholdCm)
	{
		if (!IsValid(A) || !IsValid(B))
		{
			return false;
		}
		const FVector Delta = A->GetActorLocation() - B->GetActorLocation();
		return PEPPlusMath::IsDistanceBeyondThreshold(Delta.X, Delta.Y, Delta.Z, ThresholdCm);
	}

	void PatchKerrDeliveryTutorialReward()
	{
		UObject* DT9 = LoadObject<UObject>(
			nullptr,
			TEXT("/SatisfactoryPlus/Content/Delivery/Tutorial_Checkmark/DT_Tutorial_09.DT_Tutorial_09"));
		UClass* RewardClass = LoadClass<UObject>(
			nullptr,
			TEXT("/KPrivateCodeLib/Rewards/BP_DeliverySchematicReward.BP_DeliverySchematicReward_C"));
		UClass* KerrMilestoneClass = LoadClass<UFGSchematic>(
			nullptr,
			TEXT("/KDataForge/Gen/PEPPlus.Gen_PEPPlus_Milestone_PEPPlus_Kerr_Starter"));
		if (!IsValid(DT9) || !RewardClass || !KerrMilestoneClass)
		{
			return;
		}

		FArrayProperty* RewardsProp = FindFProperty<FArrayProperty>(DT9->GetClass(), TEXT("mRewardObjects"));
		if (!RewardsProp)
		{
			return;
		}

		TArray<TObjectPtr<UObject>>* RewardsArray = RewardsProp->ContainerPtrToValuePtr<TArray<TObjectPtr<UObject>>>(DT9);
		if (!RewardsArray)
		{
			return;
		}

		for (const TObjectPtr<UObject>& Existing : *RewardsArray)
		{
			if (!IsValid(Existing) || !Existing->IsA(RewardClass))
			{
				continue;
			}
			if (FArrayProperty* SchemProp = FindFProperty<FArrayProperty>(Existing->GetClass(), TEXT("mSchematics")))
			{
				if (const TArray<TSubclassOf<UFGSchematic>>* Schems =
					SchemProp->ContainerPtrToValuePtr<TArray<TSubclassOf<UFGSchematic>>>(Existing.Get()))
				{
					if (Schems->Contains(KerrMilestoneClass))
					{
						return;
					}
				}
			}
		}

		UObject* NewReward = NewObject<UObject>(DT9, RewardClass);
		if (!NewReward)
		{
			return;
		}

		if (FIntProperty* ReqProp = FindFProperty<FIntProperty>(NewReward->GetClass(), TEXT("mRequiredCompletion")))
		{
			ReqProp->SetPropertyValue_InContainer(NewReward, 1);
		}
		if (FArrayProperty* SchemProp = FindFProperty<FArrayProperty>(NewReward->GetClass(), TEXT("mSchematics")))
		{
			if (TArray<TSubclassOf<UFGSchematic>>* Schems =
				SchemProp->ContainerPtrToValuePtr<TArray<TSubclassOf<UFGSchematic>>>(NewReward))
			{
				Schems->Add(KerrMilestoneClass);
			}
		}

		RewardsArray->Add(NewReward);
		UE_LOG(LogPEPPlus, Log,
			TEXT("Patched DT_Tutorial_09.mRewardObjects with BP_DeliverySchematicReward -> Gen_PEPPlus_Milestone_PEPPlus_Kerr_Starter."));
	}
} // namespace

void FPEPPlusModule::PruneTrackedMaps()
{
	for (auto It = SerializationStashes.CreateIterator(); It; ++It)
	{
		if (!IsValid(It.Key().ResolveObjectPtr()))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = BlueprintPreviewActors.CreateIterator(); It; ++It)
	{
		if (!IsValid(It->ResolveObjectPtr()))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = PendingBlueprintExtractors.CreateIterator(); It; ++It)
	{
		if (!IsValid(It->ResolveObjectPtr()))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = PendingClearDesignerBuildables.CreateIterator(); It; ++It)
	{
		if (!IsValid(It.Key().ResolveObjectPtr()))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = CheckedFreshSaveWorlds.CreateIterator(); It; ++It)
	{
		if (!IsValid(It->ResolveObjectPtr()))
		{
			It.RemoveCurrent();
		}
	}
}

void FPEPPlusModule::StashAndClearBuildableForBlueprintSave(AFGBuildable* Buildable)
{
	if (!IsValid(Buildable))
	{
		return;
	}

	FPEPPlusBlueprintStash Stash;
	bool bModified = false;

	if (AFGBuildableResourceExtractorBase* Extractor = Cast<AFGBuildableResourceExtractorBase>(Buildable))
	{
		Stash.ExtractableResource = GetExtractorExtractableResource(Extractor);
		Stash.ResourceNode = GetExtractorResourceNode(Extractor);
		Stash.bHadExtractableResource = Stash.ExtractableResource.IsValid() || Stash.ResourceNode.IsValid();
		if (Stash.bHadExtractableResource)
		{
			ClearExtractorReferences(Extractor);
			bModified = true;
		}
	}

	UObject* MasterObj = nullptr;
	if (ReadObjectProperty(Buildable, PropName_MasterBuilding, MasterObj) && MasterObj)
	{
		Stash.MasterBuilding = Cast<AActor>(MasterObj);
		Stash.bHadMasterBuilding = true;
		WriteObjectProperty(Buildable, PropName_MasterBuilding, nullptr);
		bModified = true;
	}

	if (bModified)
	{
		SerializationStashes.Add(TObjectKey<AFGBuildable>(Buildable), MoveTemp(Stash));
	}
}

void FPEPPlusModule::RestoreBuildableAfterBlueprintSave(AFGBuildable* Buildable)
{
	if (!IsValid(Buildable))
	{
		return;
	}

	FPEPPlusBlueprintStash Stash;
	if (!SerializationStashes.RemoveAndCopyValue(TObjectKey<AFGBuildable>(Buildable), Stash))
	{
		return;
	}

	if (AFGBuildableResourceExtractorBase* Extractor = Cast<AFGBuildableResourceExtractorBase>(Buildable))
	{
		if (Stash.bHadExtractableResource)
		{
			WriteObjectProperty(Extractor, PropName_ExtractableResource, Stash.ExtractableResource.Get());
			WriteObjectProperty(Extractor, PropName_ExtractResourceNode, Stash.ResourceNode.Get());
		}
	}

	if (Stash.bHadMasterBuilding)
	{
		WriteObjectProperty(Buildable, PropName_MasterBuilding, Stash.MasterBuilding.Get());
	}
}

void FPEPPlusModule::HandleDesignerBeforeSaveBlueprint(
	TCallScope<void(*)(AFGBuildableBlueprintDesigner*, FBlueprintRecord, AFGPlayerController*, bool)>& Scope,
	AFGBuildableBlueprintDesigner* Designer,
	FBlueprintRecord BlueprintRecord,
	AFGPlayerController* Controller,
	bool bUpdateLastEditedBy)
{
	(void)Scope;
	(void)BlueprintRecord;
	(void)Controller;
	(void)bUpdateLastEditedBy;

	if (!IsValid(Designer) || !Designer->HasAuthority())
	{
		return;
	}

	PruneTrackedMaps();
	for (AFGBuildable* Buildable : Designer->GetBuildablesInBlueprintDesigner())
	{
		StashAndClearBuildableForBlueprintSave(Buildable);
	}
}

void FPEPPlusModule::HandleDesignerAfterSaveBlueprint(
	AFGBuildableBlueprintDesigner* Designer,
	FBlueprintRecord BlueprintRecord,
	AFGPlayerController* Controller,
	bool bUpdateLastEditedBy)
{
	(void)BlueprintRecord;
	(void)Controller;
	(void)bUpdateLastEditedBy;

	if (!IsValid(Designer) || !Designer->HasAuthority())
	{
		return;
	}

	for (AFGBuildable* Buildable : Designer->GetBuildablesInBlueprintDesigner())
	{
		RestoreBuildableAfterBlueprintSave(Buildable);
	}
}

void FPEPPlusModule::HandleDesignerBeforeDismantleCurrentBuildables(
	TCallScope<void(*)(AFGBuildableBlueprintDesigner*, AFGPlayerController*)>& Scope,
	AFGBuildableBlueprintDesigner* Designer,
	AFGPlayerController* Controller)
{
	(void)Scope;
	if (!IsValid(Designer) || !Designer->HasAuthority() || !Controller)
	{
		return;
	}

	PruneTrackedMaps();

	const TArray<AFGBuildable*>& Buildables = Designer->GetBuildablesInBlueprintDesigner();
	TArray<TWeakObjectPtr<AFGBuildable>> Snapshot;
	Snapshot.Reserve(Buildables.Num());

	for (AFGBuildable* Buildable : Buildables)
	{
		if (!IsValid(Buildable) || Buildable->IsActorBeingDestroyed())
		{
			continue;
		}
		Snapshot.Add(Buildable);

		if (AFGBuildableResourceExtractorBase* Extractor = Cast<AFGBuildableResourceExtractorBase>(Buildable))
		{
			Extractor->DisconnectExtractableResource();
		}

		if (APEPPlusResourceNodeBuildable* NodeBuildable = Cast<APEPPlusResourceNodeBuildable>(Buildable))
		{
			if (APEPPlusResourceNode* Node = NodeBuildable->GetSpawnedNode())
			{
				if (Node->IsOccupied())
				{
					Node->SetIsOccupied(false);
				}
			}
		}
	}

	PendingClearDesignerBuildables.Add(TObjectKey<AFGBuildableBlueprintDesigner>(Designer), MoveTemp(Snapshot));
}

void FPEPPlusModule::HandleDesignerAfterDismantleCurrentBuildables(
	AFGBuildableBlueprintDesigner* Designer,
	AFGPlayerController* Controller)
{
	if (!IsValid(Designer) || !Designer->HasAuthority() || !Controller)
	{
		return;
	}

	TArray<TWeakObjectPtr<AFGBuildable>> Snapshot;
	if (!PendingClearDesignerBuildables.RemoveAndCopyValue(TObjectKey<AFGBuildableBlueprintDesigner>(Designer), Snapshot))
	{
		return;
	}

	for (const TWeakObjectPtr<AFGBuildable>& WeakBuildable : Snapshot)
	{
		AFGBuildable* Survivor = WeakBuildable.Get();
		if (IsValid(Survivor) && !Survivor->IsActorBeingDestroyed())
		{
			IFGDismantleInterface::Execute_Dismantle(Survivor);
		}
	}
}

void FPEPPlusModule::HandleBuildablePostSerializedFromBlueprint(
	AFGBuildable* Buildable,
	bool bIsBlueprintWorld)
{
	if (!IsValid(Buildable))
	{
		return;
	}

	PruneTrackedMaps();

	if (bIsBlueprintWorld)
	{
		BlueprintPreviewActors.Add(TObjectKey<AFGBuildable>(Buildable));
		if (AFGBuildableResourceExtractorBase* Extractor = Cast<AFGBuildableResourceExtractorBase>(Buildable))
		{
			ClearExtractorReferences(Extractor);
		}
		if (APEPPlusResourceNodeBuildable* NodeBuildable = Cast<APEPPlusResourceNodeBuildable>(Buildable))
		{
			NodeBuildable->bSuppressNodeSpawn = true;
		}
		return;
	}

	if (AFGBuildableResourceExtractorBase* Extractor = Cast<AFGBuildableResourceExtractorBase>(Buildable))
	{
		ClearExtractorReferences(Extractor);
		if (Extractor->HasAuthority())
		{
			PendingBlueprintExtractors.Add(TObjectKey<AFGBuildableResourceExtractorBase>(Extractor));
		}
	}

	UObject* MasterObj = nullptr;
	if (ReadObjectProperty(Buildable, PropName_MasterBuilding, MasterObj) && MasterObj)
	{
		AActor* MasterActor = Cast<AActor>(MasterObj);
		if (!IsValid(MasterActor) || IsDistFromActorBeyond(Buildable, MasterActor, PEPPlusMath::kStaleModularMasterDistanceCm))
		{
			WriteObjectProperty(Buildable, PropName_MasterBuilding, nullptr);
		}
	}
}

bool FPEPPlusModule::TryRebindExtractorToLocalNode(
	AFGBuildableResourceExtractorBase* Extractor,
	bool bBeforeBeginPlay)
{
	if (!IsValid(Extractor) || Extractor->IsActorBeingDestroyed() || !Extractor->HasAuthority())
	{
		return false;
	}

	if (IsValid(GetExtractorExtractableResource(Extractor)))
	{
		return true;
	}

	UWorld* World = Extractor->GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector ExtractorLoc = Extractor->GetActorLocation();
	TScriptInterface<IFGExtractableResourceInterface> BestTarget;

	if (AActor* MissingActor = Extractor->TryFindMissingResource())
	{
		if (IsValid(MissingActor)
			&& MissingActor->GetClass()->ImplementsInterface(UFGExtractableResourceInterface::StaticClass()))
		{
			const FVector Delta = MissingActor->GetActorLocation() - ExtractorLoc;
			if (!MissingActor->IsA<AFGResourceNodeBase>()
				|| PEPPlusMath::IsWithinExtractorRebindRange(Delta.X, Delta.Y, Delta.Z))
			{
				TScriptInterface<IFGExtractableResourceInterface> Candidate(MissingActor);
				if (Extractor->CanOccupyResource(Candidate))
				{
					BestTarget = Candidate;
				}
			}
		}
	}

	if (!BestTarget)
	{
		double BestDistSq = std::numeric_limits<double>::max();
		AFGResourceNodeBase* BestNode = nullptr;

		for (TActorIterator<AFGResourceNodeBase> It(World); It; ++It)
		{
			AFGResourceNodeBase* Node = *It;
			if (!IsValid(Node) || Node->IsActorBeingDestroyed())
			{
				continue;
			}

			const FVector Delta = Node->GetActorLocation() - ExtractorLoc;
			if (!PEPPlusMath::IsWithinExtractorRebindRange(Delta.X, Delta.Y, Delta.Z))
			{
				continue;
			}

			if (Node->IsOccupied() && Node->CanBecomeOccupied())
			{
				continue;
			}

			TScriptInterface<IFGExtractableResourceInterface> Candidate(Node);
			if (!Extractor->IsAllowedOnResource(Candidate))
			{
				continue;
			}

			const double DistSq = PEPPlusMath::ComputeDistanceSq3d(Delta.X, Delta.Y, Delta.Z);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				BestNode = Node;
			}
		}

		if (BestNode)
		{
			BestTarget = TScriptInterface<IFGExtractableResourceInterface>(BestNode);
		}
	}

	if (!BestTarget)
	{
		return false;
	}

	Extractor->SetExtractableResource(BestTarget);

	if (!bBeforeBeginPlay)
	{
		UClass* CurrentProduce = nullptr;
		if (ReadClassProperty(Extractor, PropName_ResourceToProduce, CurrentProduce) && CurrentProduce == nullptr)
		{
			if (TSubclassOf<UFGResourceDescriptor> ResClass = BestTarget->GetResourceClass())
			{
				WriteClassProperty(Extractor, PropName_ResourceToProduce, ResClass.Get());
			}
		}
		Extractor->ForceNetUpdate();
	}

	return true;
}

void FPEPPlusModule::ScheduleDeferredExtractorRebind(AFGBuildableResourceExtractorBase* Extractor)
{
	if (!IsValid(Extractor) || Extractor->IsActorBeingDestroyed() || !Extractor->HasAuthority())
	{
		return;
	}

	UWorld* World = Extractor->GetWorld();
	if (!World)
	{
		return;
	}

	const TWeakObjectPtr<AFGBuildableResourceExtractorBase> WeakExtractor(Extractor);
	const TSharedRef<int32> Attempts = MakeShared<int32>(0);
	const TSharedRef<FTimerHandle> TimerHandle = MakeShared<FTimerHandle>();

	FTimerDelegate TimerDelegate = FTimerDelegate::CreateLambda([WeakExtractor, Attempts, TimerHandle]()
	{
		AFGBuildableResourceExtractorBase* Target = WeakExtractor.Get();
		if (!IsValid(Target) || Target->IsActorBeingDestroyed())
		{
			if (Target && Target->GetWorld())
			{
				Target->GetWorld()->GetTimerManager().ClearTimer(*TimerHandle);
			}
			return;
		}

		UWorld* TargetWorld = Target->GetWorld();
		if (!TargetWorld)
		{
			return;
		}

		++(*Attempts);
		const bool bResolved = FPEPPlusModule::TryRebindExtractorToLocalNode(Target, /*bBeforeBeginPlay=*/false);
		if (bResolved || *Attempts >= 16)
		{
			TargetWorld->GetTimerManager().ClearTimer(*TimerHandle);
		}
	});

	World->GetTimerManager().SetTimer(*TimerHandle, MoveTemp(TimerDelegate), 0.05f, /*inbLoop=*/true);
}

void FPEPPlusModule::HandleExtractorBeforeBeginPlay(
	TCallScope<void(*)(AFGBuildableResourceExtractorBase*)>& Scope,
	AFGBuildableResourceExtractorBase* Extractor)
{
	(void)Scope;
	if (!IsValid(Extractor) || !Extractor->HasAuthority())
	{
		return;
	}

	if (BlueprintPreviewActors.Contains(TObjectKey<AFGBuildable>(Extractor)))
	{
		return;
	}

	const TObjectKey<AFGBuildableResourceExtractorBase> ExtractorKey(Extractor);
	const bool bFromBlueprintStamp = PendingBlueprintExtractors.Remove(ExtractorKey) > 0;

	AActor* CurrentResource = GetExtractorExtractableResource(Extractor);
	const bool bInvalidResource = CurrentResource != nullptr && !IsValid(CurrentResource);
	const bool bDistantNode = CurrentResource != nullptr
		&& IsValid(CurrentResource)
		&& CurrentResource->IsA<AFGResourceNodeBase>()
		&& IsDistFromActorBeyond(Extractor, CurrentResource, PEPPlusMath::kStaleNodeDistanceCm);

	if (bInvalidResource || bDistantNode)
	{
		ClearExtractorReferences(Extractor);
		CurrentResource = nullptr;
	}

	if (bFromBlueprintStamp || CurrentResource == nullptr)
	{
		if (!TryRebindExtractorToLocalNode(Extractor, /*bBeforeBeginPlay=*/true))
		{
			ScheduleDeferredExtractorRebind(Extractor);
		}
	}
}

void FPEPPlusModule::HandleFactoryGetProducingPowerConsumptionBase(
	TCallScope<float(*)(const AFGBuildableFactory*)>& Scope,
	const AFGBuildableFactory* Factory)
{
	if (!Factory || Name_AtmoCollectorClass.IsNone())
	{
		return;
	}

	const UClass* FactoryClass = Factory->GetClass();
	if (!FactoryClass || FactoryClass->GetFName() != Name_AtmoCollectorClass)
	{
		return;
	}

	const AFGBuildableManufacturer* Manufacturer = Cast<AFGBuildableManufacturer>(Factory);
	if (!Manufacturer)
	{
		return;
	}

	const UClass* RecipeClass = GetManufacturerCurrentRecipeClass(Manufacturer);
	if (!RecipeClass)
	{
		return;
	}

	const FName RecipeName = RecipeClass->GetFName();
	if (RecipeName == Name_HarvestWaterLowRecipe)
	{
		Scope.Override(PEPPlusMath::kAtmoCollectorLowPowerMw * Factory->GetPowerConsumptionMultiplier());
	}
	else if (RecipeName == Name_HarvestWaterHighRecipe)
	{
		Scope.Override(PEPPlusMath::kAtmoCollectorHighPowerMw * Factory->GetPowerConsumptionMultiplier());
	}
}

bool FPEPPlusModule::IsRemovedRecipe(const UClass* RecipeClass)
{
	if (!RecipeClass || RecipeClass->HasAnyClassFlags(CLASS_Abstract) || !RecipeClass->IsChildOf(UFGRecipe::StaticClass()))
	{
		return false;
	}

	const FString RecipeName = RecipeClass->GetName();
	const auto RecipeNameUtf8 = StringCast<UTF8CHAR>(*RecipeName);
	const std::string_view RecipeNameView(
		reinterpret_cast<const char*>(RecipeNameUtf8.Get()),
		RecipeNameUtf8.Length());
	if (PEPPlusMath::IsKnownWaterPumpRecipeName(RecipeNameView)
		|| PEPPlusMath::IsRemovedPepScienceUploaderRecipeName(RecipeNameView))
	{
		return true;
	}

	const UFGRecipe* DefaultRecipe = Cast<UFGRecipe>(RecipeClass->GetDefaultObject(false));
	if (!DefaultRecipe)
	{
		return false;
	}

	for (const FItemAmount& Product : DefaultRecipe->GetProducts())
	{
		const UClass* ItemClass = Product.ItemClass.Get();
		if (!ItemClass || !ItemClass->IsChildOf(UFGBuildingDescriptor::StaticClass()))
		{
			continue;
		}
		const TSubclassOf<AFGBuildable> BuildableClass =
			UFGBuildingDescriptor::GetBuildableClass(TSubclassOf<UFGBuildingDescriptor>(const_cast<UClass*>(ItemClass)));
		if (!BuildableClass || !BuildableClass->IsChildOf(AFGBuildableWaterPump::StaticClass()))
		{
			continue;
		}

		const FString BuildableName = BuildableClass->GetName();
		const auto BuildableNameUtf8 = StringCast<UTF8CHAR>(*BuildableName);
		const std::string_view BuildableNameView(
			reinterpret_cast<const char*>(BuildableNameUtf8.Get()),
			BuildableNameUtf8.Length());
		if (PEPPlusMath::ShouldRemoveWaterPumpBuildable(true, BuildableNameView))
		{
			return true;
		}
	}

	return false;
}

void FPEPPlusModule::StripRemovedRecipesFromSchematics(AFGSchematicManager* SchematicManager)
{
	if (!IsValid(SchematicManager))
	{
		return;
	}

	FArrayProperty* RecipesProp = FindFProperty<FArrayProperty>(UFGUnlockRecipe::StaticClass(), TEXT("mRecipes"));
	if (!RecipesProp)
	{
		return;
	}

	TArray<TSubclassOf<UFGSchematic>> AllSchematics;
	SchematicManager->GetAllSchematics(AllSchematics);

	int32 TotalStripped = 0;
	for (const TSubclassOf<UFGSchematic>& SchematicClass : AllSchematics)
	{
		if (!SchematicClass)
		{
			continue;
		}
		for (UFGUnlock* Unlock : UFGSchematic::GetUnlocks(SchematicClass))
		{
			UFGUnlockRecipe* UnlockRecipe = Cast<UFGUnlockRecipe>(Unlock);
			if (!UnlockRecipe)
			{
				continue;
			}
			TArray<TSubclassOf<UFGRecipe>>* RecipesArray =
				RecipesProp->ContainerPtrToValuePtr<TArray<TSubclassOf<UFGRecipe>>>(UnlockRecipe);
			if (!RecipesArray)
			{
				continue;
			}
			TotalStripped += RecipesArray->RemoveAll([](const TSubclassOf<UFGRecipe>& Entry)
			{
				return IsRemovedRecipe(Entry.Get());
			});
		}
	}

	if (TotalStripped > 0)
	{
		UE_LOG(LogPEPPlus, Log,
			TEXT("Stripped %d surface-water extractor / PEP Science Kiosk & Uploader recipe unlock(s) from HUB/MAM schematics."),
			TotalStripped);
	}
}

void FPEPPlusModule::WidenExtractorNodeTypeRestrictions()
{
	UClass* BaseNodeClass = AFGResourceNode::StaticClass();
	if (!BaseNodeClass)
	{
		return;
	}

	int32 WidenedCount = 0;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		UClass* Cls = *It;
		if (!Cls || Cls->HasAnyClassFlags(CLASS_Abstract) || !Cls->IsChildOf(AFGBuildableResourceExtractorBase::StaticClass()))
		{
			continue;
		}
		AFGBuildableResourceExtractorBase* CDO = Cast<AFGBuildableResourceExtractorBase>(Cls->GetDefaultObject(false));
		if (!CDO || !CDO->mRestrictToNodeType)
		{
			continue;
		}
		const FString RestrictName = CDO->mRestrictToNodeType->GetName();
		const auto RestrictUtf8 = StringCast<UTF8CHAR>(*RestrictName);
		const std::string_view RestrictView(
			reinterpret_cast<const char*>(RestrictUtf8.Get()),
			RestrictUtf8.Length());
		if (PEPPlusMath::ShouldWidenExtractorNodeRestriction(RestrictView))
		{
			CDO->mRestrictToNodeType = BaseNodeClass;
			++WidenedCount;
		}
	}

	if (WidenedCount > 0)
	{
		UE_LOG(LogPEPPlus, Log,
			TEXT("Widened mRestrictToNodeType from BP_ResourceNode_C -> AFGResourceNode on %d extractor class(es) for PEPPlus buildable resource nodes."),
			WidenedCount);
	}
}

void FPEPPlusModule::EnsureMamDeliveryTabUnlocked(AFGSchematicManager* SchematicManager)
{
	if (!IsValid(SchematicManager) || !SchematicManager->HasAuthority())
	{
		return;
	}

	UWorld* World = SchematicManager->GetWorld();
	if (!World)
	{
		return;
	}

	AFGResearchManager* ResearchManager = AFGResearchManager::Get(World);
	if (!IsValid(ResearchManager))
	{
		return;
	}

	UClass* HardDriveTreeClass = LoadClass<UFGResearchTree>(
		nullptr,
		TEXT("/Game/FactoryGame/Schematics/Research/BPD_ResearchTree_HardDrive.BPD_ResearchTree_HardDrive_C"));
	if (!HardDriveTreeClass)
	{
		return;
	}

	const TSubclassOf<UFGResearchTree> HardDriveTree(HardDriveTreeClass);
	if (ResearchManager->IsResesearchTreeUnlocked(HardDriveTree))
	{
		return;
	}

	// Vanilla BPW_MAM::Construct hides Tab 1 via SetTabVisibility(1, IsResesearchTreeUnlocked(BPD_ResearchTree_HardDrive_C)).
	// SF+ 2026.4.826 mounts the Delivery tab at Tab 1, yet also removes BPD_ResearchTree_HardDrive_C
	// in vanilla_removals.research.yml, so fresh saves never add it to mUnlockedResearchTrees and
	// BPW_MAM collapses the Delivery tab. Unlock it on authority as soon as either SF+ Tier 1
	// Delivery-unlocking milestone is purchased (leaving Tab 1 hidden in Tier 0 before Delivery unlocks).
	static const TCHAR* DeliveryUnlockSchematics[] = {
		TEXT("/SatisfactoryPlus/Content/SchematicManager/Schematics/Milestones/T1/Schematic_SF+_T1_2.Schematic_SF+_T1_2_C"),
		TEXT("/SatisfactoryPlus/Content/SchematicManager/Schematics/Milestones/T1/Schematic_SF+_T1_5.Schematic_SF+_T1_5_C"),
	};

	bool bDeliveryUnlocked = false;
	for (const TCHAR* Path : DeliveryUnlockSchematics)
	{
		if (UClass* SchemClass = LoadClass<UFGSchematic>(nullptr, Path))
		{
			if (SchematicManager->IsSchematicPurchased(SchemClass))
			{
				bDeliveryUnlocked = true;
				break;
			}
		}
	}

	if (!bDeliveryUnlocked)
	{
		return;
	}

	ResearchManager->UnlockResearchTree(HardDriveTree);
	UE_LOG(LogPEPPlus, Log,
		TEXT("Unlocked BPD_ResearchTree_HardDrive_C in AFGResearchManager so BPW_MAM keeps Tab 1 (SF+ Delivery) visible."));
}

void FPEPPlusModule::HandleSchematicManagerAfterGiveAccessToSchematics(
	AFGSchematicManager* SchematicManager,
	const TArray<TSubclassOf<UFGSchematic>>& SchematicClasses,
	AFGCharacterPlayer* AccessInstigator,
	ESchematicUnlockFlags UnlockFlags)
{
	(void)SchematicClasses;
	(void)AccessInstigator;
	(void)UnlockFlags;
	EnsureMamDeliveryTabUnlocked(SchematicManager);
}

void FPEPPlusModule::HandleSchematicManagerAfterBeginPlay(AFGSchematicManager* SchematicManager)
{
	if (!IsValid(SchematicManager))
	{
		return;
	}

	StripRemovedRecipesFromSchematics(SchematicManager);
	PatchKerrDeliveryTutorialReward();
	WidenExtractorNodeTypeRestrictions();
	RepairBrokenKLibItemMaterials(nullptr);
	EnsureMamDeliveryTabUnlocked(SchematicManager);

	if (UWorld* World = SchematicManager->GetWorld())
	{
		const TWeakObjectPtr<AFGSchematicManager> WeakManager(SchematicManager);
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateLambda([WeakManager]()
		{
			FPEPPlusModule::StripRemovedRecipesFromSchematics(WeakManager.Get());
			FPEPPlusModule::WidenExtractorNodeTypeRestrictions();
			FPEPPlusModule::RepairBrokenKLibItemMaterials(nullptr);
			FPEPPlusModule::EnsureMamDeliveryTabUnlocked(WeakManager.Get());
		}));
	}
}

bool FPEPPlusModule::RepairKLibStaticMeshMaterials(
	UStaticMesh* StaticMesh,
	UMaterial* BaseFactoryBaked,
	int32& OutSlotsRepaired,
	int32& OutUserDataCleared)
{
#if UE_SERVER
	(void)StaticMesh;
	(void)BaseFactoryBaked;
	(void)OutSlotsRepaired;
	(void)OutUserDataCleared;
	return false;
#else
	if (IsRunningDedicatedServer() || !IsValid(StaticMesh) || !IsValid(BaseFactoryBaked))
	{
		return false;
	}

	TArray<FStaticMaterial> Materials = StaticMesh->GetStaticMaterials();
	bool bMeshMaterialsChanged = false;
	bool bAnyChanged = false;

	for (FStaticMaterial& Slot : Materials)
	{
		UMaterialInstanceConstant* MIC = Cast<UMaterialInstanceConstant>(Slot.MaterialInterface);
		if (!IsValid(MIC))
		{
			continue;
		}

		if (IsBrokenKLibFactoryBakedMIC(MIC, BaseFactoryBaked))
		{
			if (UMaterialInstanceDynamic* CleanMID = GetOrCreateCleanFactoryBakedMID(
				MIC, BaseFactoryBaked, RepairedKLibMaterials, RootedRepairedKLibMaterials))
			{
				Slot.MaterialInterface = CleanMID;
				++OutSlotsRepaired;
				bMeshMaterialsChanged = true;
				bAnyChanged = true;
			}
			continue;
		}

		if (IsKLibPartObject(MIC))
		{
			if (UFGConveyorItemUserData* ConvUD = MIC->GetAssetUserData<UFGConveyorItemUserData>())
			{
				for (const TCHAR* PropName : { PropName_ConveyorInstance, PropName_MidConveyorInstance, PropName_FarConveyorInstance })
				{
					UObject* SubObj = nullptr;
					if (!ReadObjectProperty(ConvUD, PropName, SubObj))
					{
						continue;
					}
					if (UMaterialInstanceConstant* SubMIC = Cast<UMaterialInstanceConstant>(SubObj))
					{
						if (IsBrokenKLibFactoryBakedMIC(SubMIC, BaseFactoryBaked))
						{
							WriteObjectProperty(ConvUD, PropName, nullptr);
							++OutUserDataCleared;
							bAnyChanged = true;
						}
					}
				}
			}
		}
	}

	if (bMeshMaterialsChanged)
	{
		StaticMesh->SetStaticMaterials(Materials);
	}

	return bAnyChanged;
#endif // UE_SERVER
}

void FPEPPlusModule::RepairBrokenKLibItemMaterials(
	const TArray<TSubclassOf<UFGItemDescriptor>>* ExtraDescriptors)
{
#if UE_SERVER
	(void)ExtraDescriptors;
	return;
#else
	if (IsRunningDedicatedServer())
	{
		return;
	}

	UMaterial* BaseFactoryBaked = LoadObject<UMaterial>(
		nullptr,
		TEXT("/Game/FactoryGame/MasterMaterials/MM_FactoryBaked.MM_FactoryBaked"));
	if (!IsValid(BaseFactoryBaked))
	{
		return;
	}

	TSet<UStaticMesh*> VisitedMeshes;
	int32 MeshesRepaired = 0;
	int32 SlotsRepaired = 0;
	int32 UserDataCleared = 0;

	auto TryRepairMesh = [&](UStaticMesh* Mesh)
	{
		if (!IsValid(Mesh) || VisitedMeshes.Contains(Mesh))
		{
			return;
		}
		VisitedMeshes.Add(Mesh);
		if (RepairKLibStaticMeshMaterials(Mesh, BaseFactoryBaked, SlotsRepaired, UserDataCleared))
		{
			++MeshesRepaired;
		}
	};

	auto ProcessDescriptorClass = [&](UClass* DescClass)
	{
		if (!DescClass || DescClass->HasAnyClassFlags(CLASS_Abstract) || !DescClass->IsChildOf(UFGItemDescriptor::StaticClass()))
		{
			return;
		}
		UObject* CDO = DescClass->GetDefaultObject(false);
		UObject* MeshObj = nullptr;
		if (CDO && ReadObjectProperty(CDO, PropName_ConveyorMesh, MeshObj))
		{
			TryRepairMesh(Cast<UStaticMesh>(MeshObj));
		}
	};

	if (ExtraDescriptors)
	{
		for (const TSubclassOf<UFGItemDescriptor>& Desc : *ExtraDescriptors)
		{
			ProcessDescriptorClass(Desc.Get());
		}
	}

	for (TObjectIterator<UClass> It; It; ++It)
	{
		ProcessDescriptorClass(*It);
	}

	for (TObjectIterator<UStaticMesh> It; It; ++It)
	{
		UStaticMesh* Mesh = *It;
		if (IsValid(Mesh) && IsKLibPartObject(Mesh))
		{
			TryRepairMesh(Mesh);
		}
	}

	if (SlotsRepaired > 0 || UserDataCleared > 0)
	{
		UE_LOG(LogPEPPlus, Log,
			TEXT("Repaired KLib/KModelLib MM_FactoryBaked item materials: %d mesh(es), %d slot(s), %d conveyor override(s) cleared."),
			MeshesRepaired,
			SlotsRepaired,
			UserDataCleared);
	}
#endif // UE_SERVER
}

void FPEPPlusModule::HandleWorldSettingsBeforeNotifyBeginPlay(
	TCallScope<void(*)(AFGWorldSettings*)>& Scope,
	AFGWorldSettings* WorldSettings)
{
	(void)Scope;
	(void)WorldSettings;
	PatchKerrDeliveryTutorialReward();
	WidenExtractorNodeTypeRestrictions();
	RepairBrokenKLibItemMaterials(nullptr);
}

void FPEPPlusModule::HandleAfterGatherConveyorItemDescriptors(
	UWorld* WorldContext,
	TArray<TSubclassOf<UFGItemDescriptor>>& OutItemDescriptors)
{
	(void)WorldContext;
	RepairBrokenKLibItemMaterials(&OutItemDescriptors);
}

void FPEPPlusModule::EnsureFreshSaveHubStarterOre(AFGCharacterPlayer* Player)
{
	if (!IsValid(Player) || Player->IsActorBeingDestroyed() || !Player->HasAuthority())
	{
		return;
	}

	UWorld* World = Player->GetWorld();
	if (!World)
	{
		return;
	}

	PruneTrackedMaps();
	const TObjectKey<UWorld> WorldKey(World);
	if (CheckedFreshSaveWorlds.Contains(WorldKey))
	{
		return;
	}

	AFGGameState* GameState = World->GetGameState<AFGGameState>();
	if (!IsValid(GameState))
	{
		return;
	}

	UFGInventoryComponent* Inventory = Player->GetInventory();
	if (!IsValid(Inventory))
	{
		return;
	}

	UClass* SiteriteClass = LoadClass<UFGItemDescriptor>(
		nullptr,
		TEXT("/Game/FactoryGame/Resource/RawResources/OreIron/Desc_OreIron.Desc_OreIron_C"));
	if (!SiteriteClass)
	{
		return;
	}

	AFGTutorialIntroManager* IntroManager = AFGTutorialIntroManager::Get(World);
	const bool bHasBuiltHub = IsValid(IntroManager) && IntroManager->HasTradingpostBeenBuilt();

	AFGSchematicManager* SchematicManager = AFGSchematicManager::Get(World);
	UClass* PepTier0Class = LoadClass<UFGSchematic>(
		nullptr,
		TEXT("/PEP_Mod/BuildableResourceNodes/Schematics/SKBK_Tier0_BasicImpureNodes.SKBK_Tier0_BasicImpureNodes_C"));
	const bool bPurchasedPepTier0 = IsValid(SchematicManager)
		&& PepTier0Class
		&& SchematicManager->IsSchematicPurchased(PepTier0Class);

	const TSubclassOf<UFGItemDescriptor> SiteriteDescriptor(SiteriteClass);
	const int32 CurrentOre = Inventory->GetNumItems(SiteriteDescriptor);
	const int32 TotalPlayDuration = GameState->GetTotalPlayDuration();

	CheckedFreshSaveWorlds.Add(WorldKey);

	if (PEPPlusMath::ShouldGrantFreshSaveHubStarterOre(
		bHasBuiltHub, bPurchasedPepTier0, TotalPlayDuration, CurrentOre))
	{
		const int32 Missing = PEPPlusMath::ComputeMissingHubStarterOre(CurrentOre);
		Inventory->AddStack(FInventoryStack(Missing, SiteriteDescriptor), /*allowPartialAdd=*/true);
		UE_LOG(LogPEPPlus, Log,
			TEXT("Granted %dx Siterite Ore (Desc_OreIron_C) to %s for fresh-save HUB construction (had %d, need %d)."),
			Missing,
			*Player->GetName(),
			CurrentOre,
			PEPPlusMath::kHubStarterSiteriteRequired);
	}
}

void FPEPPlusModule::HandlePlayerAfterBeginPlay(AFGCharacterPlayer* Player)
{
	if (!IsValid(Player) || !Player->HasAuthority())
	{
		return;
	}

	UWorld* World = Player->GetWorld();
	if (!World)
	{
		return;
	}

	const TWeakObjectPtr<AFGCharacterPlayer> WeakPlayer(Player);
	FTimerHandle TimerHandle;
	World->GetTimerManager().SetTimer(
		TimerHandle,
		FTimerDelegate::CreateLambda([WeakPlayer]()
		{
			FPEPPlusModule::EnsureFreshSaveHubStarterOre(WeakPlayer.Get());
		}),
		1.0f,
		/*inbLoop=*/false);
}

void FPEPPlusModule::HandleRecipeManagerBeforeAddAvailableRecipe(
	TCallScope<void(*)(AFGRecipeManager*, TSubclassOf<UFGRecipe>)>& Scope,
	AFGRecipeManager* RecipeManager,
	TSubclassOf<UFGRecipe> Recipe)
{
	(void)RecipeManager;
	if (IsRemovedRecipe(Recipe.Get()))
	{
		Scope.Cancel();
	}
}

void FPEPPlusModule::HandleRecipeManagerBeforeAddAvailableRecipes(
	TCallScope<void(*)(AFGRecipeManager*, TArray<TSubclassOf<UFGRecipe>>)>& Scope,
	AFGRecipeManager* RecipeManager,
	TArray<TSubclassOf<UFGRecipe>> Recipes)
{
	TArray<TSubclassOf<UFGRecipe>> Filtered;
	Filtered.Reserve(Recipes.Num());
	for (const TSubclassOf<UFGRecipe>& Recipe : Recipes)
	{
		if (!IsRemovedRecipe(Recipe.Get()))
		{
			Filtered.Add(Recipe);
		}
	}

	if (Filtered.Num() != Recipes.Num())
	{
		if (Filtered.Num() == 0)
		{
			Scope.Cancel();
		}
		else
		{
			Scope(RecipeManager, MoveTemp(Filtered));
		}
	}
}

void FPEPPlusModule::StartupModule()
{
#if !WITH_EDITOR
	if (!GIsEditor && !IsRunningCommandlet())
	{
		DesignerBeforeSaveBlueprintHandle = SUBSCRIBE_METHOD(
			AFGBuildableBlueprintDesigner::SaveBlueprint,
			&FPEPPlusModule::HandleDesignerBeforeSaveBlueprint);

		DesignerAfterSaveBlueprintHandle = SUBSCRIBE_METHOD_AFTER(
			AFGBuildableBlueprintDesigner::SaveBlueprint,
			&FPEPPlusModule::HandleDesignerAfterSaveBlueprint);

		DesignerBeforeDismantleHandle = SUBSCRIBE_METHOD(
			AFGBuildableBlueprintDesigner::DismantleCurrentBuildables,
			&FPEPPlusModule::HandleDesignerBeforeDismantleCurrentBuildables);

		DesignerAfterDismantleHandle = SUBSCRIBE_METHOD_AFTER(
			AFGBuildableBlueprintDesigner::DismantleCurrentBuildables,
			&FPEPPlusModule::HandleDesignerAfterDismantleCurrentBuildables);

		BuildablePostSerializeFromBlueprintHandle = SUBSCRIBE_UOBJECT_METHOD_AFTER(
			AFGBuildable,
			PostSerializedFromBlueprint,
			&FPEPPlusModule::HandleBuildablePostSerializedFromBlueprint);

		ExtractorBeginPlayHandle = SUBSCRIBE_UOBJECT_METHOD(
			AFGBuildableResourceExtractorBase,
			BeginPlay,
			&FPEPPlusModule::HandleExtractorBeforeBeginPlay);

		Name_AtmoCollectorClass = FName(TEXT("SKBK_Build_AtmosphereCollector_MK1_C"));
		Name_HarvestWaterLowRecipe = FName(TEXT("SKBK_Recipe_HarvestWater_C"));
		Name_HarvestWaterHighRecipe = FName(TEXT("Gen_PEPPlus_Recipe_HarvestWater_HighOutput"));

		FactoryGetProducingPowerBaseHandle = SUBSCRIBE_UOBJECT_METHOD(
			AFGBuildableFactory,
			GetProducingPowerConsumptionBase,
			&FPEPPlusModule::HandleFactoryGetProducingPowerConsumptionBase);

		SchematicManagerBeginPlayHandle = SUBSCRIBE_UOBJECT_METHOD_AFTER(
			AFGSchematicManager,
			BeginPlay,
			&FPEPPlusModule::HandleSchematicManagerAfterBeginPlay);

		SchematicManagerGiveAccessHandle = SUBSCRIBE_METHOD_AFTER(
			AFGSchematicManager::GiveAccessToSchematics,
			&FPEPPlusModule::HandleSchematicManagerAfterGiveAccessToSchematics);

		RecipeManagerAddAvailableRecipeHandle = SUBSCRIBE_METHOD(
			AFGRecipeManager::AddAvailableRecipe,
			&FPEPPlusModule::HandleRecipeManagerBeforeAddAvailableRecipe);

		RecipeManagerAddAvailableRecipesHandle = SUBSCRIBE_METHOD(
			AFGRecipeManager::AddAvailableRecipes,
			&FPEPPlusModule::HandleRecipeManagerBeforeAddAvailableRecipes);

		WorldSettingsNotifyBeginPlayHandle = SUBSCRIBE_UOBJECT_METHOD(
			AFGWorldSettings,
			NotifyBeginPlay,
			&FPEPPlusModule::HandleWorldSettingsBeforeNotifyBeginPlay);

		GatherConveyorItemDescriptorsHandle = SUBSCRIBE_METHOD_AFTER(
			AFGConveyorChainSubsystem::GatherAllItemDescriptorsThatCanAppearOnConveyorBelts,
			&FPEPPlusModule::HandleAfterGatherConveyorItemDescriptors);

		PlayerBeginPlayHandle = SUBSCRIBE_UOBJECT_METHOD_AFTER(
			AFGCharacterPlayer,
			BeginPlay,
			&FPEPPlusModule::HandlePlayerAfterBeginPlay);

		UE_LOG(LogPEPPlus, Log,
			TEXT("PEPPlus v1.0.0 runtime hooks installed (native 1x1 buildable nodes + fresh-save HUB Siterite + Blueprint Designer rebinding + tiered Atmosphere Collector power + KLib/KModelLib item material repair + surface-water/Science Kiosk recipe cleanup)."));
	}
#endif
}

void FPEPPlusModule::ShutdownModule()
{
#if !WITH_EDITOR
	if (PlayerBeginPlayHandle.IsValid())
	{
		UNSUBSCRIBE_UOBJECT_METHOD(AFGCharacterPlayer, BeginPlay, PlayerBeginPlayHandle);
	}
	if (GatherConveyorItemDescriptorsHandle.IsValid())
	{
		UNSUBSCRIBE_METHOD(
			AFGConveyorChainSubsystem::GatherAllItemDescriptorsThatCanAppearOnConveyorBelts,
			GatherConveyorItemDescriptorsHandle);
	}
	if (WorldSettingsNotifyBeginPlayHandle.IsValid())
	{
		UNSUBSCRIBE_UOBJECT_METHOD(AFGWorldSettings, NotifyBeginPlay, WorldSettingsNotifyBeginPlayHandle);
	}
	if (RecipeManagerAddAvailableRecipesHandle.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGRecipeManager::AddAvailableRecipes, RecipeManagerAddAvailableRecipesHandle);
	}
	if (RecipeManagerAddAvailableRecipeHandle.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGRecipeManager::AddAvailableRecipe, RecipeManagerAddAvailableRecipeHandle);
	}
	if (SchematicManagerGiveAccessHandle.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGSchematicManager::GiveAccessToSchematics, SchematicManagerGiveAccessHandle);
	}
	if (SchematicManagerBeginPlayHandle.IsValid())
	{
		UNSUBSCRIBE_UOBJECT_METHOD(AFGSchematicManager, BeginPlay, SchematicManagerBeginPlayHandle);
	}
	if (FactoryGetProducingPowerBaseHandle.IsValid())
	{
		UNSUBSCRIBE_UOBJECT_METHOD(AFGBuildableFactory, GetProducingPowerConsumptionBase, FactoryGetProducingPowerBaseHandle);
	}
	if (ExtractorBeginPlayHandle.IsValid())
	{
		UNSUBSCRIBE_UOBJECT_METHOD(AFGBuildableResourceExtractorBase, BeginPlay, ExtractorBeginPlayHandle);
	}
	if (BuildablePostSerializeFromBlueprintHandle.IsValid())
	{
		UNSUBSCRIBE_UOBJECT_METHOD(AFGBuildable, PostSerializedFromBlueprint, BuildablePostSerializeFromBlueprintHandle);
	}
	if (DesignerAfterDismantleHandle.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGBuildableBlueprintDesigner::DismantleCurrentBuildables, DesignerAfterDismantleHandle);
	}
	if (DesignerBeforeDismantleHandle.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGBuildableBlueprintDesigner::DismantleCurrentBuildables, DesignerBeforeDismantleHandle);
	}
	if (DesignerAfterSaveBlueprintHandle.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGBuildableBlueprintDesigner::SaveBlueprint, DesignerAfterSaveBlueprintHandle);
	}
	if (DesignerBeforeSaveBlueprintHandle.IsValid())
	{
		UNSUBSCRIBE_METHOD(AFGBuildableBlueprintDesigner::SaveBlueprint, DesignerBeforeSaveBlueprintHandle);
	}

	for (const TWeakObjectPtr<UMaterialInstanceDynamic>& WeakMID : RootedRepairedKLibMaterials)
	{
		if (UMaterialInstanceDynamic* MID = WeakMID.Get())
		{
			MID->RemoveFromRoot();
		}
	}
	RootedRepairedKLibMaterials.Empty();
	RepairedKLibMaterials.Empty();
	CheckedFreshSaveWorlds.Empty();
	SerializationStashes.Empty();
	BlueprintPreviewActors.Empty();
	PendingBlueprintExtractors.Empty();
	PendingClearDesignerBuildables.Empty();
#endif
}

IMPLEMENT_MODULE(FPEPPlusModule, PEPPlus)
