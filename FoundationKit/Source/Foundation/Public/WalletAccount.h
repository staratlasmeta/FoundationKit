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

#include "SolanaWallet.h"
#include "TokenAccount.h"
#include "SolanaUtils/Account.h"
#include "WalletAccount.generated.h"

class UTokenAccount;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnSendTransactionRequest, bool bSuccess, const FText& ResultText)

/**
 * UWalletAccount
 * 
 * This class abstract a wallet account which is essentially a key pair.
 * We can have either a public key only or both private and public key.
 * The public key of the account represent the address in the network.
 * An account also contains a list of token accounts associated with its keypair.
 * 
 */
UCLASS(BlueprintType)
class FOUNDATION_API UWalletAccount : public UObject
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable)
	USolanaWallet* GetOwningWallet() const { return CastChecked<USolanaWallet>(GetOuter()); }
	
	UFUNCTION(BlueprintCallable)
	FString GetAccountName() const { return AccountData.Name; }

	UFUNCTION(BlueprintCallable)
	FString GetPublicKey() const { return AccountData.PublicKey; }

	uint64 GetLamports() const { return Lamports.Get(0); }
	UFUNCTION(BlueprintCallable)
	double GetSolBalance() const;

	uint64 GetTokenBalance(const FString& TokenMint) const;
	TArray<UTokenAccount*> GetAllTokenAccounts();
	
	void Update();
	void UpdateAccountInfo();
	void UpdateTokenAccounts();

	void UpdateLamportsBalance(uint64 InLamports);
	bool HasTokenAccount(const FString& Mint) const;
	void AddNewTokenAccount(const FString& Mint, const FString& PubKey, uint64 Amount);
	void UpdateTokenBalance(const FString& Mint, uint64 TokenBalance);

	bool HasLamportBeenSet() const { return Lamports.IsSet(); }
	
	UFUNCTION()
	void SetAccountName(const FString& Name);

	UPROPERTY()
	FAccount AccountData;

	UPROPERTY()
	TMap<FString, UTokenAccount*> TokenAccounts;

	DECLARE_EVENT_ThreeParams(UWalletAccount, FOnTokenAccountReceived, UWalletAccount* WalletAccount, bool bSuccess, const FText& ResultText);
	FOnTokenAccountReceived OnRequestAllTokenAccountsCompleted;
	
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAccountNameChanged, UWalletAccount*, WalletAccount, FString, Name);
	UPROPERTY() FOnAccountNameChanged OnAccountNameChanged;

	DECLARE_MULTICAST_DELEGATE_FourParams(FOnSolBalanceChanged, UWalletAccount* /*WalletAccount*/, bool /*bIsInitialization*/, uint64 /*OldBalance*/, uint64 /*NewBalance*/);
	FOnSolBalanceChanged OnLamportsBalanceChanged;
	DECLARE_MULTICAST_DELEGATE_FourParams(FOnTokenBalanceChanged, UTokenAccount* /*TokenAccount*/, bool /*bIsInitialization*/, uint64 /*OldBalance*/, uint64 /*NewBalance*/)
	FOnTokenBalanceChanged OnTokenBalanceChanged;
	DECLARE_MULTICAST_DELEGATE(FOnTokensCleared)
	FOnTokensCleared OnTokensCleared;

private:
	
	void AnyTokenAccountBalanceUpdatedEvent(UTokenAccount* TokenAccount, bool bIsInitialization, uint64 OldBalance, uint64 NewBalance) const;
	
	TOptional<uint64> Lamports;
};
