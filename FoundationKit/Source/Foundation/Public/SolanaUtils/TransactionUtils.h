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
*/
#pragma once
#include "SolanaUtils/Transaction.h"
#include "Utils/TransactionInputTypes.h"

/// default rental rate in lamports/byte-year, based on:
///  10^9 lamports per SOL
///  $1 per SOL
///  $0.01 per megabyte day
///  $3.65 per megabyte year
constexpr uint64 DEFAULT_LAMPORTS_PER_BYTE_YEAR = 3480;
/// default amount of time (in years) the balance has to include rent for
constexpr double DEFAULT_EXEMPTION_THRESHOLD = 2.0;
/// account storage overhead for calculation of base rent
constexpr uint64 ACCOUNT_STORAGE_OVERHEAD = 128;

class FOUNDATION_API FTransactionUtils
{
public:
	
	static TSharedRef<FTransaction> TransferSOLTransaction(const FString& BlockHash, const FString& Sender, const FString& Receiver, uint64 Amount);
	static TSharedRef<FTransaction> TransferTokenTransaction(const FString& BlockHash, const FTransferCheckedTokensTrxInput& Input);
	static TSharedRef<FTransaction> CreateAccountTransaction(const FString& BlockHash, const FAccount& NewAccount, const FString& Owner, const FString& Source, uint64 AccountSize);
	static uint64 GetAccountMinimumBalanceRentExemption(uint64 Bytes)
	{
		return static_cast<double>((ACCOUNT_STORAGE_OVERHEAD + Bytes) * DEFAULT_LAMPORTS_PER_BYTE_YEAR) * DEFAULT_EXEMPTION_THRESHOLD;
	}
};
