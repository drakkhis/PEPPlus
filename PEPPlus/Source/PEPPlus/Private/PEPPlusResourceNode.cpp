#include "PEPPlusResourceNode.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FGClearanceData.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Resources/FGResourceDescriptor.h"

DEFINE_LOG_CATEGORY_STATIC(LogPEPPlusNode, Log, All);

namespace
{
	// FactoryGame DefaultEngine.ini collision channels (used as compile-time constants because
	// SML's Linux stub FactoryGame lib does not export TC_BuildGun/TC_Interact/OC_* externs).
	constexpr ECollisionChannel kChannelHologram = ECC_GameTraceChannel2;
	constexpr ECollisionChannel kChannelResource = ECC_GameTraceChannel3;
	constexpr ECollisionChannel kChannelClearance = ECC_GameTraceChannel4;
	constexpr ECollisionChannel kChannelBuildGun = ECC_GameTraceChannel5;
	constexpr ECollisionChannel kChannelWorldGrid = ECC_GameTraceChannel9;
	constexpr ECollisionChannel kChannelClearanceDetector = ECC_GameTraceChannel10;
	constexpr ECollisionChannel kChannelInteract = ECC_GameTraceChannel13;
} // namespace

APEPPlusResourceNode::APEPPlusResourceNode()
{
	bReplicates = true;
	mResourceNodeType = EResourceNodeType::Node;
	mAmount = EResourceAmount::RA_Infinite;
	mCanPlaceResourceExtractor = true;
	mCanPlacePortableMiner = true;
	mExtractMultiplier = 1;
	mAllowDecal = false;
	mAddToSignificanceManager = false;
	mDoSpawnParticle = false;

	// AFGResourceNodeBase / AFGResourceNode C++ constructors create neither RootComponent nor
	// mBoxComponent (vanilla BP_ResourceNode / SKBK_Node_Ore create them in Blueprint SCS).
	// Without both, AttachToActor fails, the node stays at (0,0,0), and extractor overlap
	// queries (OverlapMultiByObjectType) can never discover this node.
	if (!RootComponent)
	{
		USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PEPPlusNodeRoot"));
		if (SceneRoot)
		{
			SceneRoot->SetMobility(EComponentMobility::Stationary);
			RootComponent = SceneRoot;
		}
	}

	if (!mBoxComponent)
	{
		mBoxComponent = CreateDefaultSubobject<UBoxComponent>(TEXT("PEPPlusNodeBox"));
	}
	if (mBoxComponent)
	{
		mBoxComponent->SetupAttachment(RootComponent);
		mBoxComponent->SetMobility(EComponentMobility::Stationary);
		mBoxComponent->SetCanEverAffectNavigation(false);
		ApplyNodeCollision();
	}

	// Populate purity display text (vanilla populates this only in BP_ResourceNode).
	auto AddPurityText = [this](EResourcePurity Purity, const FText& Label)
	{
		FPurityTextPair Pair;
		Pair.Purity = Purity;
		Pair.Text = Label;
		mPurityTextArray.Add(Pair);
	};
	mPurityTextArray.Reset(3);
	AddPurityText(EResourcePurity::RP_Inpure, NSLOCTEXT("PEPPlus", "PurityImpure", "Impure"));
	AddPurityText(EResourcePurity::RP_Normal, NSLOCTEXT("PEPPlus", "PurityNormal", "Normal"));
	AddPurityText(EResourcePurity::RP_Pure, NSLOCTEXT("PEPPlus", "PurityPure", "Pure"));
}

void APEPPlusResourceNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APEPPlusResourceNode, bIsFluidNode);
	DOREPLIFETIME(APEPPlusResourceNode, mAimBoxHalfExtent);
}

void APEPPlusResourceNode::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		if (const APEPPlusResourceNodeBuildable* OwnerBuildable = Cast<APEPPlusResourceNodeBuildable>(GetOwner()))
		{
			bIsFluidNode = OwnerBuildable->bIsFluidNode;
			mAimBoxHalfExtent = OwnerBuildable->mAimBoxHalfExtent;
		}
		mCanPlacePortableMiner = !bIsFluidNode;
	}

	ApplyNodeCollision();
}

void APEPPlusResourceNode::OnRep_NodeConfig()
{
	mCanPlacePortableMiner = !bIsFluidNode;
	ApplyNodeCollision();
}

void APEPPlusResourceNode::ApplyNodeCollision()
{
	if (!mBoxComponent)
	{
		return;
	}

	// Center slightly above foundation top (Z in [-80, +160] for default 120 half-height) so
	// AFGResourceExtractorHologram::TrySnapToExtractableResource (200 cm OverlapMultiByObjectType
	// sphere) reliably discovers this node whether aiming at the node mesh or the foundation
	// directly beneath it. Ignore BuildGun (matching PEP_Mod's SKBK_Node_Ore) so Dismantle and
	// Sample traces hit APEPPlusResourceNodeBuildable::mNodeMeshComponent, while blocking Interact
	// for hand-mining and Look-At HUD text.
	mBoxComponent->SetBoxExtent(mAimBoxHalfExtent, /*bUpdateOverlaps=*/true);
	mBoxComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 40.0f));
	mBoxComponent->SetCollisionProfileName(TEXT("Resource"));
	mBoxComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	mBoxComponent->SetCollisionResponseToChannel(kChannelInteract, ECR_Block);
	mBoxComponent->SetCollisionResponseToChannel(kChannelHologram, ECR_Overlap);
	mBoxComponent->SetCollisionResponseToChannel(kChannelBuildGun, ECR_Ignore);
	mBoxComponent->SetCollisionResponseToChannel(kChannelClearance, ECR_Ignore);
	mBoxComponent->SetCollisionResponseToChannel(kChannelClearanceDetector, ECR_Ignore);
}

void APEPPlusResourceNode::ConfigureFromBuildable(
	TSubclassOf<UFGResourceDescriptor> InResourceClass,
	EResourcePurity InPurity,
	bool bInIsFluidNode,
	const FVector& InAimBoxHalfExtent)
{
	bIsFluidNode = bInIsFluidNode;
	mAimBoxHalfExtent = InAimBoxHalfExtent;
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
		SetResourceClassOverride(InResourceClass);
		InitResource(InResourceClass, EResourceAmount::RA_Infinite, InPurity);
	}
	SetResourcePurity(InPurity);
	SetResourcePurityOverride(InPurity);

	ApplyNodeCollision();

	FlushNetDormancy();
	ForceNetUpdate();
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
	mAllowColoring = false;
	mAllowPatterning = false;

	// AFGBuildable already creates a default SceneComponent RootComponent; guard with a
	// fallback name only if null so we never duplicate a parent subobject.
	if (!RootComponent)
	{
		USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PEPPlusBuildableRoot"));
		if (SceneRoot)
		{
			SceneRoot->SetMobility(EComponentMobility::Stationary);
			RootComponent = SceneRoot;
		}
	}

	mNodeMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PEPPlusNodeMesh"));
	if (mNodeMeshComponent)
	{
		mNodeMeshComponent->SetupAttachment(RootComponent);
		mNodeMeshComponent->SetMobility(EComponentMobility::Stationary);
		mNodeMeshComponent->SetCollisionProfileName(TEXT("BlockOnlyBuildGun"));
		mNodeMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		mNodeMeshComponent->SetCollisionResponseToChannel(kChannelInteract, ECR_Ignore);
		mNodeMeshComponent->SetCollisionResponseToChannel(kChannelResource, ECR_Ignore);
		mNodeMeshComponent->SetCollisionResponseToChannel(kChannelHologram, ECR_Ignore);
		mNodeMeshComponent->SetCollisionResponseToChannel(kChannelClearance, ECR_Ignore);
		mNodeMeshComponent->SetCollisionResponseToChannel(kChannelClearanceDetector, ECR_Ignore);
		mNodeMeshComponent->SetCollisionResponseToChannel(kChannelWorldGrid, ECR_Ignore);
		mNodeMeshComponent->SetCanEverAffectNavigation(false);
	}

	// Keep clearance flush below Z = 0 (matching PEP_Mod SKBK_Build_OreBuildable's [-16, 0])
	// so extractors placed on top at Z >= 0 experience zero clearance encroachment.
	FFGClearanceData CompactClearance;
	CompactClearance.ClearanceBox = FBox(
		FVector(-mClearanceHalfExtent.X, -mClearanceHalfExtent.Y, -16.0f),
		FVector(mClearanceHalfExtent.X, mClearanceHalfExtent.Y, 0.0f));
	CompactClearance.RelativeTransform = FTransform::Identity;
	CompactClearance.Type = EClearanceType::CT_Soft;
	mClearanceData.Reset();
	mClearanceData.Add(CompactClearance);
}

void APEPPlusResourceNodeBuildable::ConfigureNodeDefaults(
	const FText& DisplayName,
	const FText& Description,
	const TCHAR* ResourceClassPath,
	EResourcePurity Purity,
	bool bFluid,
	const TCHAR* MeshPath,
	const TCHAR* MaterialPath0,
	const FVector& MeshScale,
	const TCHAR* MaterialPath1)
{
	mDisplayName = DisplayName;
	mDescription = Description;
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
		FVector(-mClearanceHalfExtent.X, -mClearanceHalfExtent.Y, -16.0f),
		FVector(mClearanceHalfExtent.X, mClearanceHalfExtent.Y, 0.0f));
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
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComp->SetRelativeScale3D(DefaultBuildable->mNodeMeshScale);
		MeshComp->SetRelativeLocation(DefaultBuildable->mNodeMeshOffset);
	}
}

namespace
{
	const TCHAR* kDescDirt = TEXT("/FicsitFarming/Resources/RawResources/Dirt/Desc_FF_Dirt.Desc_FF_Dirt_C");
	// SF+ maps Desc_FF_Dirt_Wet ("Jar Of Bog Earth") -> Loam (Apple/Mycelia/Cotton seeds)
	// and Desc_FF_Dirt_Fertilized ("Jar Of Peat Soil") -> Peat (Yosse/Banana/Pumpkin seeds).
	const TCHAR* kDescLoam = TEXT("/FicsitFarming/Resources/RawResources/Dirt/Desc_FF_Dirt_Wet.Desc_FF_Dirt_Wet_C");
	const TCHAR* kDescPeat = TEXT("/FicsitFarming/Resources/RawResources/Dirt/Desc_FF_Dirt_Fertilized.Desc_FF_Dirt_Fertilized_C");
	const TCHAR* kDescKerr = TEXT("/KLib/Assets/Ressources/Raw/Nodes/QuantumCystal/Res_KerrCrystal.Res_KerrCrystal_C");
	const TCHAR* kDescOil = TEXT("/Game/FactoryGame/Resource/RawResources/CrudeOil/Desc_LiquidOil.Desc_LiquidOil_C");
	const TCHAR* kDescAlgal = TEXT("/KLib/Assets/Ressources/Raw/Ores/Fluids/BioWater/Res_LiquidBioWater.Res_LiquidBioWater_C");

	const TCHAR* kMeshDirt = TEXT("/FicsitFarming/World/ResourceNodes/Dirt/Mesh/SM_DirtNode.SM_DirtNode");
	const TCHAR* kMatDirt = TEXT("/FicsitFarming/World/ResourceNodes/Dirt/Material/MI_Dirt_Normal.MI_Dirt_Normal");
	const TCHAR* kMatLoam = TEXT("/FicsitFarming/World/ResourceNodes/Dirt/Material/MI_Dirt_Wet.MI_Dirt_Wet");
	const TCHAR* kMatPeat = TEXT("/FicsitFarming/World/ResourceNodes/Dirt/Material/MI_Dirt_Fert.MI_Dirt_Fert");

	const TCHAR* kMeshKerr = TEXT("/KModelLib/Assets/Ressources/Raw/Nodes/KerrNode/SM_KerrNode.SM_KerrNode");
	const TCHAR* kMatKerr = TEXT("/KModelLib/Assets/Ressources/Raw/Nodes/KerrNode/MI_KerrNode_Seamless.MI_KerrNode_Seamless");

	const TCHAR* kMeshOil = TEXT("/Game/FactoryGame/Resource/RawResources/CrudeOil/Mesh/SM_ResourceNode_Oil_01.SM_ResourceNode_Oil_01");
	const TCHAR* kMatOilSlot0 = TEXT("/Game/FactoryGame/Resource/RawResources/CrudeOil/Material/MI_CrudeOil_Node.MI_CrudeOil_Node");
	const TCHAR* kMatOilSlot1 = TEXT("/Game/FactoryGame/Resource/RawResources/CrudeOil/Material/MI_ResourceNode_CrudeOil.MI_ResourceNode_CrudeOil");

	const TCHAR* kMeshAlgal = TEXT("/Game/FactoryGame/Resource/RawResources/FrackingNode/SM_FrackingNode_Small_01.SM_FrackingNode_Small_01");
	const TCHAR* kMatAlgalSlot0 = TEXT("/KModelLib/Assets/Ressources/Raw/Nodes/BioWater/Mesh/MI_FrackingNodes_Water_01_Inst.MI_FrackingNodes_Water_01_Inst");
	const TCHAR* kMatAlgalSlot1 = TEXT("/Game/FactoryGame/Resource/RawResources/FrackingNode/Material/MM_FrackingHole_01.MM_FrackingHole_01");
}

#define DEFINE_PEPPLUS_NODE_CLASS(ClassName, DisplayKey, DisplayText, DescKey, DescText, ResPath, PurityEnum, bFluid, MeshPath, MatPath0, ScaleX, ScaleY, ScaleZ) \
	ClassName::ClassName() \
	{ \
		ConfigureNodeDefaults( \
			NSLOCTEXT("PEPPlus", DisplayKey, DisplayText), \
			NSLOCTEXT("PEPPlus", DescKey, DescText), \
			ResPath, EResourcePurity::PurityEnum, bFluid, MeshPath, MatPath0, FVector(ScaleX, ScaleY, ScaleZ)); \
	}

#define DEFINE_PEPPLUS_NODE_CLASS_2MAT(ClassName, DisplayKey, DisplayText, DescKey, DescText, ResPath, PurityEnum, bFluid, MeshPath, MatPath0, MatPath1, ScaleX, ScaleY, ScaleZ) \
	ClassName::ClassName() \
	{ \
		ConfigureNodeDefaults( \
			NSLOCTEXT("PEPPlus", DisplayKey, DisplayText), \
			NSLOCTEXT("PEPPlus", DescKey, DescText), \
			ResPath, EResourcePurity::PurityEnum, bFluid, MeshPath, MatPath0, FVector(ScaleX, ScaleY, ScaleZ), MatPath1); \
	}

DEFINE_PEPPLUS_NODE_CLASS(APEPPlusDirtImpureBuildable,
	"NodeDirtImpureName", "Dirt Node (Impure)",
	"NodeDirtImpureDesc", "Compact 1x1 buildable Impure Dirt node. Place a Modular Miner on top to extract Dirt for Ficsit Farming.",
	kDescDirt, RP_Inpure, false, kMeshDirt, kMatDirt, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusDirtNormalBuildable,
	"NodeDirtNormalName", "Dirt Node (Normal)",
	"NodeDirtNormalDesc", "Compact 1x1 buildable Normal Dirt node. Place a Modular Miner on top to extract Dirt for Ficsit Farming.",
	kDescDirt, RP_Normal, false, kMeshDirt, kMatDirt, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusDirtPureBuildable,
	"NodeDirtPureName", "Dirt Node (Pure)",
	"NodeDirtPureDesc", "Compact 1x1 buildable Pure Dirt node. Place a Modular Miner on top to extract Dirt for Ficsit Farming.",
	kDescDirt, RP_Pure, false, kMeshDirt, kMatDirt, 0.36, 0.36, 0.25)

DEFINE_PEPPLUS_NODE_CLASS(APEPPlusLoamImpureBuildable,
	"NodeLoamImpureName", "Loam Node (Impure)",
	"NodeLoamImpureDesc", "Compact 1x1 buildable Impure Loam node for Modular Miners (extracts Loam for Apple, Mycelia, and Cotton seeds).",
	kDescLoam, RP_Inpure, false, kMeshDirt, kMatLoam, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusLoamNormalBuildable,
	"NodeLoamNormalName", "Loam Node (Normal)",
	"NodeLoamNormalDesc", "Compact 1x1 buildable Normal Loam node for Modular Miners (extracts Loam for Apple, Mycelia, and Cotton seeds).",
	kDescLoam, RP_Normal, false, kMeshDirt, kMatLoam, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusLoamPureBuildable,
	"NodeLoamPureName", "Loam Node (Pure)",
	"NodeLoamPureDesc", "Compact 1x1 buildable Pure Loam node for Modular Miners (extracts Loam for Apple, Mycelia, and Cotton seeds).",
	kDescLoam, RP_Pure, false, kMeshDirt, kMatLoam, 0.36, 0.36, 0.25)

DEFINE_PEPPLUS_NODE_CLASS(APEPPlusPeatImpureBuildable,
	"NodePeatImpureName", "Peat Node (Impure)",
	"NodePeatImpureDesc", "Compact 1x1 buildable Impure Peat node for Modular Miners (extracts Peat for Yosse, Banana, and Pumpkin seeds).",
	kDescPeat, RP_Inpure, false, kMeshDirt, kMatPeat, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusPeatNormalBuildable,
	"NodePeatNormalName", "Peat Node (Normal)",
	"NodePeatNormalDesc", "Compact 1x1 buildable Normal Peat node for Modular Miners (extracts Peat for Yosse, Banana, and Pumpkin seeds).",
	kDescPeat, RP_Normal, false, kMeshDirt, kMatPeat, 0.36, 0.36, 0.25)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusPeatPureBuildable,
	"NodePeatPureName", "Peat Node (Pure)",
	"NodePeatPureDesc", "Compact 1x1 buildable Pure Peat node for Modular Miners (extracts Peat for Yosse, Banana, and Pumpkin seeds).",
	kDescPeat, RP_Pure, false, kMeshDirt, kMatPeat, 0.36, 0.36, 0.25)

DEFINE_PEPPLUS_NODE_CLASS(APEPPlusKerrImpureBuildable,
	"NodeKerrImpureName", "Kerr Crystal Node (Impure)",
	"NodeKerrImpureDesc", "Compact 1x1 buildable Impure Kerr Crystal node. Place a Modular Miner on top to extract Kerr Crystal.",
	kDescKerr, RP_Inpure, false, kMeshKerr, kMatKerr, 0.40, 0.40, 0.35)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusKerrNormalBuildable,
	"NodeKerrNormalName", "Kerr Crystal Node (Normal)",
	"NodeKerrNormalDesc", "Compact 1x1 buildable Normal Kerr Crystal node. Place a Modular Miner on top to extract Kerr Crystal.",
	kDescKerr, RP_Normal, false, kMeshKerr, kMatKerr, 0.40, 0.40, 0.35)
DEFINE_PEPPLUS_NODE_CLASS(APEPPlusKerrPureBuildable,
	"NodeKerrPureName", "Kerr Crystal Node (Pure)",
	"NodeKerrPureDesc", "Compact 1x1 buildable Pure Kerr Crystal node. Place a Modular Miner on top to extract Kerr Crystal.",
	kDescKerr, RP_Pure, false, kMeshKerr, kMatKerr, 0.40, 0.40, 0.35)

// Vanilla 1.2 LiquidOilNodeData (SM_ResourceNode_Oil_01, unscaled 7.36m x 7.07m) -> 6.26m x 6.01m inside 1x1 foundation.
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusOilImpureBuildable,
	"NodeOilImpureName", "Crude Oil Node (Impure)",
	"NodeOilImpureDesc", "Compact 1x1 buildable Impure Crude Oil node. Place an Oil Extractor on top and connect power and pipelines.",
	kDescOil, RP_Inpure, true, kMeshOil, kMatOilSlot0, kMatOilSlot1, 0.85, 0.85, 0.85)
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusOilNormalBuildable,
	"NodeOilNormalName", "Crude Oil Node (Normal)",
	"NodeOilNormalDesc", "Compact 1x1 buildable Normal Crude Oil node. Place an Oil Extractor on top and connect power and pipelines.",
	kDescOil, RP_Normal, true, kMeshOil, kMatOilSlot0, kMatOilSlot1, 0.85, 0.85, 0.85)
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusOilPureBuildable,
	"NodeOilPureName", "Crude Oil Node (Pure)",
	"NodeOilPureDesc", "Compact 1x1 buildable Pure Crude Oil node. Place an Oil Extractor on top and connect power and pipelines.",
	kDescOil, RP_Pure, true, kMeshOil, kMatOilSlot0, kMatOilSlot1, 0.85, 0.85, 0.85)

// SF+ Node_BioWaterSF+ (SM_FrackingNode_Small_01, unscaled 12.57m x 12.36m) -> 6.03m x 5.93m dead-centered inside 1x1 foundation.
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusAlgalImpureBuildable,
	"NodeAlgalImpureName", "Algal Mass Node (Impure)",
	"NodeAlgalImpureDesc", "Compact 1x1 buildable Impure Algal Mass reservoir. Place SF+'s Algal Mass Extractor on top and connect power and pipelines.",
	kDescAlgal, RP_Inpure, true, kMeshAlgal, kMatAlgalSlot0, kMatAlgalSlot1, 0.48, 0.48, 0.35)
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusAlgalNormalBuildable,
	"NodeAlgalNormalName", "Algal Mass Node (Normal)",
	"NodeAlgalNormalDesc", "Compact 1x1 buildable Normal Algal Mass reservoir. Place SF+'s Algal Mass Extractor on top and connect power and pipelines.",
	kDescAlgal, RP_Normal, true, kMeshAlgal, kMatAlgalSlot0, kMatAlgalSlot1, 0.48, 0.48, 0.35)
DEFINE_PEPPLUS_NODE_CLASS_2MAT(APEPPlusAlgalPureBuildable,
	"NodeAlgalPureName", "Algal Mass Node (Pure)",
	"NodeAlgalPureDesc", "Compact 1x1 buildable Pure Algal Mass reservoir. Place SF+'s Algal Mass Extractor on top and connect power and pipelines.",
	kDescAlgal, RP_Pure, true, kMeshAlgal, kMatAlgalSlot0, kMatAlgalSlot1, 0.48, 0.48, 0.35)

#undef DEFINE_PEPPLUS_NODE_CLASS_2MAT
#undef DEFINE_PEPPLUS_NODE_CLASS
