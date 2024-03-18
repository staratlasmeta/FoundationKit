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

#include "TokenAccount.generated.h"

/**
 * UTokenAccount
 * 
 * This class abstract a token account that belongs to a wallet account.
 * It has its own address and mint.
 * 
 */
UCLASS(BlueprintType)
class UTokenAccount : public UObject
{
	GENERATED_BODY()

public:
	
	void UpdateTokenAccountData(const FString& InPubkey, const FString& InMint);
	void UpdateBalance(uint64 InBalance);

	uint64 GetTokenBalance() const { return Balance.Get(0); }
	UFUNCTION(BlueprintCallable)
	bool HasBalanceBeenSet() const { return Balance.IsSet(); }
	
	UFUNCTION(BlueprintCallable)
	FString GetTokenAccountPubkey() const { return PubKey; }
	UFUNCTION(BlueprintCallable)
	FString GetTokenMint() const { return Mint; }
	
	DECLARE_MULTICAST_DELEGATE_FourParams(FOnTokenAccountBalanceUpdated, UTokenAccount* /*TokenAccount*/, bool /*bIsInitialization*/, uint64 /*OldBalance*/, uint64 /*NewBalance*/);
	FOnTokenAccountBalanceUpdated OnTokenAccountBalanceUpdated;

private:
	
	FString PubKey;
	FString Mint;
	TOptional<uint64> Balance;
};
