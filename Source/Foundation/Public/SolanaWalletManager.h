/*
Copyright 2022 ATMTA, Inc.

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

	http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

Author: Daniele Calanna
Contributers: Riccardo Torrisi, Federico Arona
*/
#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "SolanaWalletManager.generated.h"

class USolanaWallet;

UCLASS()
class FOUNDATION_API USolanaWalletManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category="Wallet")
	static TArray<FString> GetSaveSlotList();

	UFUNCTION(BlueprintPure, Category="Wallet")
	static bool DoesWalletSaveSlotExist(const FString& SlotName);

	UFUNCTION(BlueprintCallable, Category="Wallet")
	void RegisterAllWalletsFromSaveSlotList();

	UFUNCTION(BlueprintCallable)
	USolanaWallet* CreateNewWallet();

	UFUNCTION(BlueprintCallable)
	USolanaWallet* GetOrCreateWallet(const FString& SlotName);

	UFUNCTION(BlueprintCallable)
	USolanaWallet* GetWallet(const FString& SlotName);
	
	UFUNCTION(BlueprintCallable)
	void RegisterWallet(USolanaWallet* Wallet);

	UFUNCTION(BlueprintCallable)
	void UnregisterWallet(USolanaWallet* Wallet);

	/**
	 * Rekey the registry after a wallet's slot name changed (called by SetSaveSlotName on
	 * success). Without this a moved wallet stayed registered under its OLD slot: GetWallet(old)
	 * answered with a wallet whose slot differs, GetOrCreateWallet(new) minted a duplicate
	 * object for the same file, and UnregisterWallet could never remove the stale entry
	 * (PR #5 review pass 4). No-op for wallets that were never registered.
	 */
	void NotifyWalletSlotChanged(const FString& OldSlotName, USolanaWallet* Wallet);

	/**
	 * Registry preflight for a slot change (PR #5 review pass 5): true unless NewSlotName is
	 * already mapped to a DIFFERENT valid wallet. SetSaveSlotName asks this before touching disk
	 * or object state, so a move or adopt can never land two live objects on one file, and the
	 * rekey above never has to replace a stranger's entry.
	 */
	bool CanRekeyWallet(const FString& NewSlotName, const USolanaWallet* Wallet) const;

	UFUNCTION(BlueprintCallable)
	const TMap<FString, USolanaWallet*>& GetAllRegisteredWallets() const;

	UFUNCTION(BlueprintPure)
	static FString GetSlotNamePath(FString SlotName);

	static FString SlotNamePrefix;

	UFUNCTION(BlueprintPure)
	int32 GetRegisteredWalletCount() const;

private:

	UPROPERTY()
	TMap<FString, USolanaWallet*> Wallets;
};
