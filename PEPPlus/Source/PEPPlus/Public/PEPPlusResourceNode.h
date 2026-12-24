#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "Hologram/FGBuildableHologram.h"
#include "Resources/FGResourceNode.h"
#include "PEPPlusResourceNode.generated.h"

class UBoxComponent;
class UFGResourceDescriptor;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Concrete, lifecycle-owned AFGResourceNode spawned by APEPPlusResourceNodeBuildable.
 * Compiled natively against Satisfactory 1.2.6 / SML 3.12.1 with zero unrooted transient assets.
 */
UCLASS()
class PEPPLUS_API APEPPlusResourceNode : public AFGResourceNode
{
	GENERATED_BODY()

public:
	APEPPlusResourceNode();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void ConfigureFromBuildable(
		TSubclassOf<UFGResourceDescriptor> InResourceClass,
		EResourcePurity InPurity,
		bool bInIsFluidNode,
		const FVector& InAimBoxHalfExtent);

	// Owned & recreated by parent buildable on BeginPlay -> never serialize orphan copies.
	virtual bool ShouldSave_Implementation() const override { return false; }

	virtual FVector GetPlacementLocation(const FVector& HitLocation) const override;
	virtual void UpdateUseState_Implementation(
		AFGCharacterPlayer* ByCharacter,
		const FVector& AtLocation,
		UPrimitiveComponent* ComponentHit,
		FUseState& OutUseState) override;

private:
	void ApplyNodeCollision();

	UFUNCTION()
	void OnRep_NodeConfig();

	UPROPERTY(ReplicatedUsing = OnRep_NodeConfig)
	bool bIsFluidNode = false;

	UPROPERTY(ReplicatedUsing = OnRep_NodeConfig)
	FVector mAimBoxHalfExtent = FVector(240.0f, 240.0f, 120.0f);
};

/**
 * Data-driven, 1x1-foundation-compact, Blueprint-Designer-ready buildable resource node.
 * KDataForge `.building.yml` subclasses configure descriptor, purity, mesh, materials, and scale.
 */
UCLASS(Blueprintable)
class PEPPLUS_API APEPPlusResourceNodeBuildable : public AFGBuildable
{
	GENERATED_BODY()

public:
	APEPPlusResourceNodeBuildable();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintPure, Category = "PEPPlus|Node")
	APEPPlusResourceNode* GetSpawnedNode() const { return mSpawnedNode.Get(); }

	void ApplyVisuals();
	void SpawnOrRefreshNode();
	void DestroySpawnedNode();

protected:
	void ConfigureNodeDefaults(
		const FText& DisplayName,
		const FText& Description,
		const TCHAR* ResourceClassPath,
		EResourcePurity Purity,
		bool bFluid,
		const TCHAR* MeshPath,
		const TCHAR* MaterialPath0,
		const FVector& MeshScale,
		const TCHAR* MaterialPath1 = nullptr);

public:

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "PEPPlus|Node")
	TSoftClassPtr<UFGResourceDescriptor> mResourceDescriptorClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "PEPPlus|Node")
	TEnumAsByte<EResourcePurity> mResourcePurity = EResourcePurity::RP_Inpure;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "PEPPlus|Node")
	bool bIsFluidNode = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "PEPPlus|Node")
	TSoftObjectPtr<UStaticMesh> mNodeMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "PEPPlus|Node")
	TArray<TSoftObjectPtr<UMaterialInterface>> mNodeMaterials;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "PEPPlus|Node")
	FVector mNodeMeshScale = FVector(0.35f, 0.35f, 0.25f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "PEPPlus|Node")
	FVector mNodeMeshOffset = FVector(0.0f, 0.0f, 0.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "PEPPlus|Node")
	FVector mClearanceHalfExtent = FVector(320.0f, 320.0f, 80.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "PEPPlus|Node")
	FVector mAimBoxHalfExtent = FVector(240.0f, 240.0f, 120.0f);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PEPPlus|Node")
	TObjectPtr<UStaticMeshComponent> mNodeMeshComponent;

	/** Set true by Blueprint preview hook so hologram previews never spawn live resource nodes. */
	UPROPERTY(Transient)
	bool bSuppressNodeSpawn = false;

private:
	UPROPERTY(Transient)
	TObjectPtr<APEPPlusResourceNode> mSpawnedNode;
};

/**
 * Hologram for APEPPlusResourceNodeBuildable that mirrors the CDO's configured mesh,
 * materials, scale, offset, and compact 1x1 clearance box.
 */
UCLASS()
class PEPPLUS_API APEPPlusResourceNodeHologram : public AFGBuildableHologram
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
};

UCLASS()
class PEPPLUS_API APEPPlusDirtImpureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusDirtImpureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusDirtNormalBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusDirtNormalBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusDirtPureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusDirtPureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusLoamImpureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusLoamImpureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusLoamNormalBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusLoamNormalBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusLoamPureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusLoamPureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusPeatImpureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusPeatImpureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusPeatNormalBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusPeatNormalBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusPeatPureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusPeatPureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusKerrImpureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusKerrImpureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusKerrNormalBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusKerrNormalBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusKerrPureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusKerrPureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusOilImpureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusOilImpureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusOilNormalBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusOilNormalBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusOilPureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusOilPureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusAlgalImpureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusAlgalImpureBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusAlgalNormalBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusAlgalNormalBuildable();
};

UCLASS()
class PEPPLUS_API APEPPlusAlgalPureBuildable : public APEPPlusResourceNodeBuildable
{
	GENERATED_BODY()
public:
	APEPPlusAlgalPureBuildable();
};
