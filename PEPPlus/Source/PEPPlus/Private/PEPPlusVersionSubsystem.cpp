#include "PEPPlusVersionSubsystem.h"

#include "Net/UnrealNetwork.h"
#include "PEPPlusMath.h"
#include "PEPPlusModule.h"

APEPPlusVersionSubsystem::APEPPlusVersionSubsystem()
{
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate;
	bReplicates = true;
	bAlwaysRelevant = true;
}

void APEPPlusVersionSubsystem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APEPPlusVersionSubsystem, mServerSFPlusVariant);
	DOREPLIFETIME(APEPPlusVersionSubsystem, mServerSFPlusVersionString);
}

void APEPPlusVersionSubsystem::Init()
{
	Super::Init();
	PopulateServerVariant();
}

void APEPPlusVersionSubsystem::BeginPlay()
{
	Super::BeginPlay();
	PopulateServerVariant();
}

void APEPPlusVersionSubsystem::PopulateServerVariant()
{
	if (!HasAuthority())
	{
		return;
	}

	const PEPPlusMath::ESFPlusVariant Detected = FPEPPlusModule::EnsureSFPlusVariantDetected(GetWorld());
	const uint8 VariantByte = static_cast<uint8>(Detected);
	const FString& VersionStr = FPEPPlusModule::GetDetectedSFPlusVersionString();

	if (mServerSFPlusVariant != VariantByte || mServerSFPlusVersionString != VersionStr)
	{
		mServerSFPlusVariant = VariantByte;
		mServerSFPlusVersionString = VersionStr;
		ForceNetUpdate();
	}
}

void APEPPlusVersionSubsystem::OnRep_ServerSFPlusVariant()
{
	if (HasAuthority() || mServerSFPlusVariant == 0)
	{
		return;
	}

	if (mServerSFPlusVariant == LastLoggedServerVariant
		&& mServerSFPlusVersionString == LastLoggedServerVersion)
	{
		return;
	}

	LastLoggedServerVariant = mServerSFPlusVariant;
	LastLoggedServerVersion = mServerSFPlusVersionString;

	const PEPPlusMath::ESFPlusVariant LocalVariant = FPEPPlusModule::EnsureSFPlusVariantDetected(GetWorld());
	const PEPPlusMath::ESFPlusVariant ServerVariant = static_cast<PEPPlusMath::ESFPlusVariant>(mServerSFPlusVariant);
	const FString& LocalVersion = FPEPPlusModule::GetDetectedSFPlusVersionString();

	if (ServerVariant != LocalVariant)
	{
		UE_LOG(LogPEPPlus, Error,
			TEXT("CRITICAL MULTIPLAYER VARIANT MISMATCH: Server detected SatisfactoryPlus %hs ('%s') while Client detected %hs ('%s')! Align both client and server to the same SatisfactoryPlus version to avoid Delivery/Slug DNA desync."),
			PEPPlusMath::SFPlusVariantToString(ServerVariant),
			*mServerSFPlusVersionString,
			PEPPlusMath::SFPlusVariantToString(LocalVariant),
			*LocalVersion);
	}
	else
	{
		UE_LOG(LogPEPPlus, Log,
			TEXT("Client/Server SatisfactoryPlus variant parity verified: %hs (server='%s', client='%s')."),
			PEPPlusMath::SFPlusVariantToString(LocalVariant),
			*mServerSFPlusVersionString,
			*LocalVersion);
	}
}
