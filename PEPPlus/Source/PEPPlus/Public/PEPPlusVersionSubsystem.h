#pragma once

#include "CoreMinimal.h"
#include "Subsystem/ModSubsystem.h"
#include "PEPPlusVersionSubsystem.generated.h"

/**
 * Lightweight replicated SML ModSubsystem that broadcasts the server's detected
 * SatisfactoryPlus variant (2026.4.826 vs 2026.4.851+) to remote clients and
 * logs an explicit Error if client and server disagree on the active variant.
 */
UCLASS()
class PEPPLUS_API APEPPlusVersionSubsystem : public AModSubsystem
{
	GENERATED_BODY()

public:
	APEPPlusVersionSubsystem();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

protected:
	virtual void Init() override;

private:
	void PopulateServerVariant();

	UFUNCTION()
	void OnRep_ServerSFPlusVariant();

	UPROPERTY(ReplicatedUsing = OnRep_ServerSFPlusVariant)
	uint8 mServerSFPlusVariant = 0;

	UPROPERTY(ReplicatedUsing = OnRep_ServerSFPlusVariant)
	FString mServerSFPlusVersionString;

	uint8 LastLoggedServerVariant = 0;
	FString LastLoggedServerVersion;
};
