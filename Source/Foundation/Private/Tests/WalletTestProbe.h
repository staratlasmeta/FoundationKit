// Test support for FoundationSecurityTests.cpp: a dynamic-delegate sink so tests can pin that
// a broadcast did or did NOT fire (a review pass-4 requirement — a refused wipe must not
// announce success). Not part of the plugin's API surface.
#pragma once

#include "CoreMinimal.h"
#include "SolanaWallet.h"
#include "WalletTestProbe.generated.h"

UCLASS()
class UWalletTestProbe : public UObject
{
	GENERATED_BODY()

public:
	int32 WipeCount = 0;
	int32 LockCount = 0;

	void BindTo(USolanaWallet* Wallet)
	{
		Wallet->OnWalletWiped.AddDynamic(this, &UWalletTestProbe::HandleWiped);
		Wallet->OnWalletLocked.AddDynamic(this, &UWalletTestProbe::HandleLocked);
	}

	UFUNCTION()
	void HandleWiped(USolanaWallet* Wallet) { ++WipeCount; }

	UFUNCTION()
	void HandleLocked(USolanaWallet* Wallet) { ++LockCount; }
};
