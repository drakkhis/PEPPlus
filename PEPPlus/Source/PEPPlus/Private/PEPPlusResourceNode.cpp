#include "PEPPlusResourceNode.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FGClearanceData.h"
#include "Materials/MaterialInterface.h"
#include "Resources/FGResourceDescriptor.h"

DEFINE_LOG_CATEGORY_STATIC(LogPEPPlusNode, Log, All);

APEPPlusResourceNode::APEPPlusResourceNode()
{
	mResourceNodeType = EResourceNodeType::Node;
	mAmount = EResourceAmount::RA_Infinite;
	mCanPlaceResourceExtractor = true;
	mCanPlacePortableMiner = true;
	mExtractMultiplier = 1;
	mAllowDecal = false;
	mAddToSignificanceManager = false;
	mDoSpawnParticle = false;
}

void APEPPlusResourceNode::ConfigureFromBuildable(
	TSubclassOf<UFGResourceDescriptor> InResourceClass,
	EResourcePurity InPurity,
	bool bInIsFluidNode,
	const FVector& InAimBoxHalfExtent)
{
	bIsFluidNode = bInIsFluidNode;
	mResourceNodeType = EResourceNodeType::Node;
	mAmount = EResourceAmount::RA_Infinite;
	mCanPlaceResourceExtractor = true;
	mCanPlacePortableMiner = !bInIsFluidNode;
	mExtractMultiplier = 1;
	mAllowDecal = false;
	mAddToSignificanceManager = false;
	mDoSpawnParticle = false;

	if (InResourceClass)
	{
		SetResourceClass(InResourceClass);
		InitResource(InResourceClass, EResourceAmount::RA_Infinite, InPurity);
	}
	SetResourcePurity(InPurity);

	if (mBoxComponent)
	{
		mBoxComponent->SetBoxExtent(InAimBoxHalfExtent, /*bUpdateOverlaps=*/true);
		mBoxComponent->SetRelativeLocation(FVector(0.0f, 0.0f, InAimBoxHalfExtent.Z));
		mBoxComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		mBoxComponent->SetCollisionObjectType(ECC_WorldDynamic);
		mBoxComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
		mBoxComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		mBoxComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
		mBoxComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
	}
}

FVector APEPPlusResourceNode::GetPlacementLocation(const FVector& HitLocation) const
{
	(void)HitLocation;
	return GetActorLocation();
}

void APEPPlusResourceNode::UpdateUseState_Implementation(
	AFGCharacterPlayer* ByCharacter,
	const FVector& AtLocation,
	UPrimitiveComponent* ComponentHit,
	FUseState& OutUseState)
{
	if (bIsFluidNode)
	{
		OutUseState.SetUseState(UFGUseState_NonConveyorResource::StaticClass());
		return;
	}
	Super::UpdateUseState_Implementation(ByCharacter, AtLocation, ComponentHit, OutUseState);
}

APEPPlusResourceNodeBuildable::APEPPlusResourceNodeBuildable()
{
	mHologramClass = APEPPlusResourceNodeHologram::StaticClass();

	mNodeMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PEPPlusNodeMesh"));
	if (mNodeMeshComponent)
	{
		mNodeMeshComponent->SetupAttachment(RootComponent);
		mNodeMeshComponent->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		mNodeMeshComponent->SetCanEverAffectNavigation(false);
	}

	FFGClearanceData CompactClearance;
	CompactClearance.ClearanceBox = FBox(
		FVector(-mClearanceHalfExtent.X, -mClearanceHalfExtent.Y, 0.0f),
		FVector(mClearanceHalfExtent.X, mClearanceHalfExtent.Y, mClearanceHalfExtent.Z * 2.0f));
	CompactClearance.RelativeTransform = FTransform::Identity;
	CompactClearance.Type = EClearanceType::CT_Soft;
	mClearanceData.Reset();
	mClearanceData.Add(CompactClearance);
}

void APEPPlusResourceNodeBuildable::ConfigureNodeDefaults(
	const TCHAR* ResourceClassPath,
	EResourcePurity Purity,
	bool bFluid,
	const TCHAR* MeshPath,
	const TCHAR* MaterialPath0,
	const FVector& MeshScale,
	const TCHAR* MaterialPath1)
{
	mResourceDescriptorClass = TSoftClassPtr<UFGResourceDescriptor>(FSoftObjectPath(ResourceClassPath));
	mResourcePurity = Purity;
	bIsFluidNode = bFluid;
	mNodeMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(MeshPath));
	mNodeMaterials.Reset();
	if (MaterialPath0 && MaterialPath0[0] != TEXT('\0'))
	{
		mNodeMaterials.Add(TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(MaterialPath0)));
	}
	if (MaterialPath1 && MaterialPath1[0] != TEXT('\0'))
	{
		mNodeMaterials.Add(TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(MaterialPath1)));
	}
	mNodeMeshScale = MeshScale;
}

void APEPPlusResourceNodeBuildable::ApplyVisuals()
{
	if (mNodeMeshComponent)
	{
		if (!mNodeMesh.IsNull())
		{
			if (UStaticMesh* Mesh = mNodeMesh.LoadSynchronous())
			{
				mNodeMeshComponent->SetStaticMesh(Mesh);
			}
		}

		for (int32 SlotIdx = 0; SlotIdx < mNodeMaterials.Num(); ++SlotIdx)
		{
			if (!mNodeMaterials[SlotIdx].IsNull())
			{
				if (UMaterialInterface* Mat = mNodeMaterials[SlotIdx].LoadSynchronous())
				{
					mNodeMeshComponent->SetMaterial(SlotIdx, Mat);
				}
			}
		}

		mNodeMeshComponent->SetRelativeScale3D(mNodeMeshScale);
		mNodeMeshComponent->SetRelativeLocation(mNodeMeshOffset);
	}

	FFGClearanceData CompactClearance;
	CompactClearance.ClearanceBox = FBox(
		FVector(-mClearanceHalfExtent.X, -mClearanceHalfExtent.Y, 0.0f),
		FVector(mClearanceHalfExtent.X, mClearanceHalfExtent.Y, mClearanceHalfExtent.Z * 2.0f));
	CompactClearance.RelativeTransform = FTransform::Identity;
	CompactClearance.Type = EClearanceType::CT_Soft;
	mClearanceData.Reset();
	mClearanceData.Add(CompactClearance);
}

void APEPPlusResourceNodeBuildable::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyVisuals();
}

void APEPPlusResourceNodeBuildable::SpawnOrRefreshNode()
{
	if (bSuppressNodeSpawn || HasAnyFlags(RF_ClassDefaultObject) || !HasAuthority())
	{
		return;
	}

	if (IsValid(mSpawnedNode) && !mSpawnedNode->IsActorBeingDestroyed())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	UClass* LoadedResClass = !mResourceDescriptorClass.IsNull()
		? mResourceDescriptorClass.LoadSynchronous()
		: nullptr;
	if (!LoadedResClass || !LoadedResClass->IsChildOf(UFGResourceDescriptor::StaticClass()))
	{
		UE_LOG(LogPEPPlusNode, Warning,
			TEXT("APEPPlusResourceNodeBuildable %s (%s) has no valid mResourceDescriptorClass."),
			*GetName(),
			*GetClass()->GetName());
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	APEPPlusResourceNode* Node = World->SpawnActor<APEPPlusResourceNode>(
		APEPPlusResourceNode::StaticClass(),
		GetActorLocation(),
		GetActorRotation(),
		SpawnParams);
	if (!Node)
	{
		return;
	}

	Node->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	Node->ConfigureFromBuildable(
		TSubclassOf<UFGResourceDescriptor>(LoadedResClass),
		mResourcePurity.GetValue(),
		bIsFluidNode,
		mAimBoxHalfExtent);
	mSpawnedNode = Node;
}

void APEPPlusResourceNodeBuildable::DestroySpawnedNode()
{
	if (APEPPlusResourceNode* Node = mSpawnedNode.Get())
	{
		if (IsValid(Node) && !Node->IsActorBeingDestroyed())
		{
			if (Node->IsOccupied())
			{
				Node->SetIsOccupied(false);
			}
			Node->Destroy();
		}
	}
	mSpawnedNode = nullptr;
}

void APEPPlusResourceNodeBuildable::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisuals();
	SpawnOrRefreshNode();
}

void APEPPlusResourceNodeBuildable::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DestroySpawnedNode();
	Super::EndPlay(EndPlayReason);
}

void APEPPlusResourceNodeHologram::BeginPlay()
{
	Super::BeginPlay();

	const APEPPlusResourceNodeBuildable* DefaultBuildable =
		Cast<APEPPlusResourceNodeBuildable>(GetBuildClass() ? GetBuildClass()->GetDefaultObject() : nullptr);
	if (!DefaultBuildable)
	{
		return;
	}

	UStaticMesh* Mesh = !DefaultBuildable->mNodeMesh.IsNull()
		? DefaultBuildable->mNodeMesh.LoadSynchronous()
		: nullptr;

	UStaticMeshComponent* SnapVis = mClearanceSnapMeshVisualization.Get();
	UStaticMeshComponent* GuidelineVis = mInstancedGuidelineMeshComponent.Get();

	TInlineComponentArray<UStaticMeshComponent*> MeshComps(this);
	for (UStaticMeshComponent* MeshComp : MeshComps)
	{
		if (!MeshComp || MeshComp == SnapVis || MeshComp == GuidelineVis)
		{
			continue;
		}
		if (Mesh)
		{
			MeshComp->SetStaticMesh(Mesh);
		}
		MeshComp->SetRelativeScale3D(DefaultBuildable->mNodeMeshScale);
		MeshComp->SetRelativeLocation(DefaultBuildable->mNodeMeshOffset);
	}
}

namespace
{
	const TCHAR* kDescDirt = TEXT("/FicsitFarming/Resources/RawResources/Dirt/Desc_FF_Dirt.Desc_FF_Dirt_C");
	const TCHAR* kDescLoam = TEXT("/FicsitFarming/Resources/RawResources/Dirt/Desc_FF_Dirt_Fertilized.Desc_FF_Dirt_Fertilized_C");
	const TCHAR* kDescPeat = TEXT("/FicsitFarming/Resources/RawResources/Dirt/Desc_FF_Dirt_Wet.Desc_FF_Dirt_Wet_C");
	const TCHAR* kDescKerr = TEXT("/KLib/Assets/Ressources/Raw/Nodes/QuantumCystal/Res_KerrCrystal.Res_KerrCrystal_C");
	const TCHAR* kDescOil = TEXT("/Game/FactoryGame/Resource/RawResources/CrudeOil/Desc_LiquidOil.Desc_LiquidOil_C");
	const TCHAR* kDescAlgal = TEXT("/KLib/Assets/Ressources/Raw/Ores/Fluids/BioWater/Res_LiquidBioWater.Res_LiquidBioWater_C");

	const TCHAR* kMeshDirt = TEXT("/FicsitFarming/World/ResourceNodes/Dirt/Mesh/SM_DirtNode.SM_DirtNode");
	const TCHAR* kMatDirt = TEXT("/FicsitFarming/World/ResourceNodes/Dirt/Material/MI_Dirt_Normal.MI_Dirt_Normal");
	const TCHAR* kMatLoam = TEXT("/FicsitFarming/World/ResourceNodes/Dirt/Material/MI_Dirt_Fert.MI_Dirt_Fert");
	const TCHAR* kMatPeat = TEXT("/FicsitFarming/World/ResourceNodes/Dirt/Material/MI_Dirt_Wet.MI_Dirt_Wet");

	const TCHAR* kMeshKerr = TEXT("/KModelLib/Assets/Ressources/Raw/Nodes/KerrNode/SM_KerrNode.SM_KerrNode");
	const TCHAR* kMatKerr = TEXT("/KModelLib/Assets/Ressources/Raw/Nodes/KerrNode/MI_KerrNode_Seamless.MI_KerrNode_Seamless");

	const TCHAR* kMeshOil = TEXT("/Game/FactoryGame/Resource/RawResources/CrudeOil/Mesh/SM_ResourceNode_Oil_01.SM_ResourceNode_Oil_01");
	const TCHAR* kMatOilSlot0 = TEXT("/Game/FactoryGame/Resource/RawResources/CrudeOil/Material/MI_CrudeOil_Node.MI_CrudeOil_Node");
	const TCHAR* kMatOilSlot1 = TEXT("/Game/FactoryGame/Resource/RawResources/CrudeOil/Material/MI_ResourceNode_CrudeOil.MI_ResourceNode_CrudeOil");

	const TCHAR* kMeshAlgal = TEXT("/Game/FactoryGame/Resource/RawResources/FrackingNode/SM_FrackingNode_Small_01.SM_FrackingNode_Small_01");
	const TCHAR* kMatAlgalSlot0 = TEXT("/KModelLib/Assets/Ressources/Raw/Nodes/BioWater/Mesh/MI_FrackingNodes_Water_01_Inst.MI_FrackingNodes_Water_01_Inst");
	const TCHAR* kMatAlgalSlot1 = TEXT("/Game/FactoryGame/Resource/RawResources/FrackingNode/Material/MM_FrackingHole_01.MM_FrackingHole_01");
}

#define DEFINE_PEPPLUS_NODE_CLASS(ClassName, ResPath, PurityEnum, bFluid, MeshPath, MatPath0, ScaleX, ScaleY, ScaleZ) \
	ClassName::ClassName() \
	{ \
		ConfigureNodeDefaults(ResPath, EResourcePurity::PurityEnum, bFluid, MeshPath, MatPath0, FVector(ScaleX, ScaleY, ScaleZ)); \
	}

#define DEFINE_PEPPLUS_NODE_CLASS_2MAT(ClassName, ResPath, PurityEnum, bFluid, MeshPath, MatPath0, MatPath1, ScaleX, ScaleY, ScaleZ) \
	ClassName::ClassName() \
	{ \
		ConfigureNodeDefaults(ResPath, EResourcePurity::PurityEnum, bFluid, MeshPath, MatPath0, FVector(ScaleX, ScaleY, ScaleZ), MatPath1); \
	}

DEFINE_PEPPLUS_NODE_CLASS(APEPPlusDirtImpureBuildable, kDescDirt, RP_Inpure, false, kMeshDirt, kMatDirt, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusDirtNormalBuildable, kDescDirt, RP_Normal, false, kMeshDirt, kMatDirt, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusDirtPureBuildable,   kDescDirt, RP_Pure,   false, kMeshDirt, kMatDirt, 0.36, 0.36, 0.25)

DEFINE_PEPPLUS_NODE_CLASS(APEPPlusLoamImpureBuildable, kDescLoam, RP_Inpure, false, kMeshDirt, kMatLoam, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusLoamNormalBuildable, kDescLoam, RP_Normal, false, kMeshDirt, kMatLoam, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusLoamPureBuildable,   kDescLoam, RP_Pure,   false, kMeshDirt, kMatLoam, 0.36, 0.36, 0.25)

DEFINE_PEPPLUS_NODE_CLASS(APEPPlusPeatImpureBuildable, kDescPeat, RP_Inpure, false, kMeshDirt, kMatPeat, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusPeatNormalBuildable, kDescPeat, RP_Normal, false, kMeshDirt, kMatPeat, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusPeatPureBuildable,   kDescPeat, RP_Pure,   false, kMeshDirt, kMatPeat, 0.36, 0.36, 0.25)

DEFINE_PEPPLUS_NODE_CLASS(APEPPlusKerrImpureBuildable, kDescKerr, RP_Inpure, false, kMeshKerr, kMatKerr, 0.40, 0.40, 0.35)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusKerrNormalBuildable, kDescKerr, RP_Normal, false, kMeshKerr, kMatKerr, 0.40, 0.40, 0.35)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusKerrPureBuildable,   kDescKerr, RP_Pure,   false, kMeshKerr, kMatKerr, 0.40, 0.40, 0.35)

// Vanilla 1.2 LiquidOilNodeData (SM_ResourceNode_Oil_01, unscaled 7.36m x 7.07m) -> 6.26m x 6.01m inside 1x1 foundation.
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusOilImpureBuildable,  kDescOil,  RP_Inpure, true, kMeshOil, kMatOilSlot0, kMatOilSlot1, 0.85, 0.85, 0.85)
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusOilNormalBuildable,  kDescOil,  RP_Normal, true, kMeshOil, kMatOilSlot0, kMatOilSlot1, 0.85, 0.85, 0.85)
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusOilPureBuildable,    kDescOil,  RP_Pure,   true, kMeshOil, kMatOilSlot0, kMatOilSlot1, 0.85, 0.85, 0.85)

// SF+ Node_BioWaterSF+ (SM_FrackingNode_Small_01, unscaled 12.57m x 12.36m) -> 6.03m x 5.93m dead-centered inside 1x1 foundation.
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusAlgalImpureBuildable, kDescAlgal, RP_Inpure, true, kMeshAlgal, kMatAlgalSlot0, kMatAlgalSlot1, 0.48, 0.48, 0.35)
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusAlgalNormalBuildable, kDescAlgal, RP_Normal, true, kMeshAlgal, kMatAlgalSlot0, kMatAlgalSlot1, 0.48, 0.48, 0.35)
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusAlgalPureBuildable,   kDescAlgal, RP_Pure,   true, kMeshAlgal, kMatAlgalSlot0, kMatAlgalSlot1, 0.48, 0.48, 0.35)

#undef DEFINE_PEPPLUS_NODE_CLASS_2MAT
#undef DEFINE_PEPPLUS_NODE_CLASS
