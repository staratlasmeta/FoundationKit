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
#include "Crypto/Base58.h"
#include "SolanaUtils/Utils/Types.h"

struct FAccount;

struct FOUNDATION_API FAccountMeta
{
	FAccountMeta(const TArray<uint8>& publicKeyData, bool signer, bool writable)
		: PublicKey(FBase58::EncodeBase58(publicKeyData)),
			PublicKeyData(publicKeyData), Signer(signer), Writable(writable)
	{
		if( PublicKeyData.Num() < PublicKeySize )
		{
			PublicKeyData.AddZeroed( PublicKeySize - PublicKeyData.Num() );
		}
	}
	
	FString PublicKey;
	TArray<uint8> PublicKeyData;
	bool Signer;
	bool Writable;

	bool operator==(const FAccountMeta& B) const
	{
		return
			PublicKey == B.PublicKey &&
			PublicKeyData == B.PublicKeyData &&
			Signer == B.Signer &&
			Writable == B.Writable;
	}
};

DECLARE_DELEGATE_OneParam(FInstructionDataDelegate, const TArray<FAccountMeta>&);
struct FOUNDATION_API FInstructionData
{
	TArray<uint8> ProgramId;
	TArray<FAccountMeta> Keys;
	TArray<uint8> Data;

	FInstructionDataDelegate DataCallback;
};

class FOUNDATION_API FInstructionUtils
{
public:

	static FString SysvarRentId;
	
	static FInstructionData TransferLamports(const TArray<uint8>& Sender, const TArray<uint8>& Receiver, uint64 Lamports);
	static FInstructionData CreateAccount(const TArray<uint8>& NewAccount, const TArray<uint8>& Owner, const TArray<uint8>& Source, uint64 AccountSize, uint64 Rent);
	static FInstructionData InitializeTokenAccount(const FAccount& account, const TArray<uint8>& mint, const FAccount& owner);
	
	static FInstructionData TransferCheckedTokens(const TArray<uint8>& Owner, const TArray<uint8>& Mint, const TArray<uint8>& SenderTokenAccount, const TArray<uint8>& ReceiverTokenAccount, const TArray<uint8>& Amount, const uint8 Decimals);
	static FInstructionData CreateAssociatedTokenAccount(const TArray<uint8>& Payer, const TArray<uint8>& Owner, const TArray<uint8>& AssociatedTokenAccount, const TArray<uint8>& Mint);
};
