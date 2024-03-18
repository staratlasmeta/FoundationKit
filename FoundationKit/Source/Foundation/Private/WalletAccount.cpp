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
#include "WalletAccount.h"

#include "JsonObjectConverter.h"
#include "TokenAccount.h"
#include "Network/NetworkRequest.h"
#include "Network/RequestManager.h"
#include "Network/RequestUtils.h"
#include "SolanaUtils/TransactionUtils.h"

void UWalletAccount::SetAccountName(const FString& Name)
{
	if (AccountData.Name != Name)
	{
		AccountData.Name = Name;
		OnAccountNameChanged.Broadcast(this, Name);
	}
}

void UWalletAccount::Update()
{
	UpdateAccountInfo();
	UpdateTokenAccounts();
}

void UWalletAccount::UpdateAccountInfo()
{
	const TSharedRef<FRequestData> request = FRequestUtils::RequestAccountInfo(AccountData.PublicKey);
	request->Callback.AddWeakLambda(this, [this](const FJsonObject& Json, TSharedRef<FRequestData> RequestData, bool bSuccess, const FText& ResultText)
	{
		const FAccountInfoJson response = FRequestUtils::ParseAccountInfoResponse(Json);
		UpdateLamportsBalance(response.lamports);
	});
	FRequestManager::SendRequest(request);
}

void UWalletAccount::UpdateTokenAccounts()
{
	const TSharedRef<FRequestData> GetAllTokenAccountsRequest = FRequestUtils::RequestAllTokenAccounts(AccountData.PublicKey, FTokenUtils::TokenProgramId);
	GetAllTokenAccountsRequest->Callback.AddWeakLambda(this, [this](const FJsonObject& Json, TSharedRef<FRequestData> RequestData, bool bSuccess, const FText& ResultText)
	{
		if (!bSuccess)
		{
			OnRequestAllTokenAccountsCompleted.Broadcast(this, false, ResultText);
			return;
		}

		TokenAccounts.Empty();
		OnTokensCleared.Broadcast();
		
		const FTokenAccountArrayJson& JsonTokenAccounts = FRequestUtils::ParseAllTokenAccountsResponse(Json);
		if (JsonTokenAccounts.value.Num() > 0) 
		{
			for (const FTokenBalanceDataJson& Item: JsonTokenAccounts.value)
			{
				const FTokenInfoJson& TokenInfo = Item.account.data.parsed.info;

				uint64 TmpBalance = 0;
				LexFromString(TmpBalance, *TokenInfo.tokenAmount.amount);
				AddNewTokenAccount(TokenInfo.mint, Item.pubkey, TmpBalance);
			}
		}

		OnRequestAllTokenAccountsCompleted.Broadcast(this, true, ResultText);
	});
	FRequestManager::SendRequest(GetAllTokenAccountsRequest);
}

void UWalletAccount::AddNewTokenAccount(const FString& Mint, const FString& PubKey, uint64 Amount)
{
	UTokenAccount* TokenAccount = TokenAccounts.Contains(Mint) ? TokenAccounts[Mint] : NewObject<UTokenAccount>(this);
	TokenAccount->OnTokenAccountBalanceUpdated.RemoveAll(this);
	TokenAccount->OnTokenAccountBalanceUpdated.AddUObject(this, &ThisClass::AnyTokenAccountBalanceUpdatedEvent);
	TokenAccount->UpdateTokenAccountData(PubKey, Mint);
	TokenAccount->UpdateBalance(Amount);

	TokenAccounts.Add(TokenAccount->GetTokenMint(), TokenAccount);	
}

void UWalletAccount::AnyTokenAccountBalanceUpdatedEvent(UTokenAccount* TokenAccount, bool bIsInitialization, uint64 OldBalance, uint64 NewBalance) const
{
	if (!ensureAlways(IsValid(TokenAccount))) { return; }
	if (!ensureAlways(TokenAccount->GetOuter() == this)) { return; }
	
	OnTokenBalanceChanged.Broadcast(TokenAccount, bIsInitialization, OldBalance, NewBalance);
}

void UWalletAccount::UpdateLamportsBalance(uint64 InLamports)
{
	const bool bInitialization = !HasLamportBeenSet();
	const uint64 OldBalance = Lamports.Get(0);
	Lamports = InLamports;
	OnLamportsBalanceChanged.Broadcast(this, bInitialization, OldBalance, Lamports.Get(0));
}

bool UWalletAccount::HasTokenAccount(const FString& Mint) const
{
	UTokenAccount *const * TokenAccountSearch = TokenAccounts.Find(Mint);
	return TokenAccountSearch && IsValid(*TokenAccountSearch);
}

void UWalletAccount::UpdateTokenBalance(const FString& Mint, uint64 TokenBalance)
{
	UTokenAccount** TokenAccountSearch = TokenAccounts.Find(Mint);
	if (TokenAccountSearch && IsValid(*TokenAccountSearch))
	{
		UTokenAccount* TokenAccount = *TokenAccountSearch;
		TokenAccount->UpdateBalance(TokenBalance);
	}
}

double UWalletAccount::GetSolBalance() const
{
	return Lamports.Get(0.f) / 1e9;
}

uint64 UWalletAccount::GetTokenBalance(const FString& TokenMint) const
{
	const UTokenAccount* const * TokenAccountSearch = TokenAccounts.Find(TokenMint);
	if (TokenAccountSearch && IsValid(*TokenAccountSearch))
	{
		return (*TokenAccountSearch)->GetTokenBalance();
	}
	return 0.f;
}

TArray<UTokenAccount*> UWalletAccount::GetAllTokenAccounts()
{
	TArray<UTokenAccount*> Result;
	TokenAccounts.GenerateValueArray(Result);
	return  Result;
}
