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
#include "Instructions.h"

class FOUNDATION_API FTransaction : public TSharedFromThis<FTransaction>
{
public:

	FTransaction(const FString& currentBlockHash);
	FTransaction();

	void SetBlockHash(const FString& currentBlockHash);
	void AddInstruction(const FInstructionData& instruction);
	void AddInstructions(const TArray<FInstructionData>& instructions);

	static uint32 LastID;
	uint32 TransactionID = 0;
	
	TArray<uint8> Build();

	const TArray<uint8>& GetTransactionData() const;

	void AddSignature(const FString& SignerPubKey, const TArray<uint8>& Signature, bool bSuccess, const FText& ResultText);
	
	DECLARE_MULTICAST_DELEGATE_FourParams(FOnTransactionSigned, uint32 TransactionID, const TArray<uint8>& SignedTransaction, bool bSuccess, const FText& ResultText);
	FOnTransactionSigned OnTransactionSigned;

private:

	TArray<uint8> CreateTransactionData();
	TArray<uint8> CompileInstructions();

	void UpdateAccountList();
	void UpdateHeaderInfo(const FAccountMeta& accountMeta);

	uint8 GetAccountIndex(const FString& key) const;

	bool HasAllSignersSignatures() const;

	TArray<FInstructionData> Instructions;
	TArray<FAccountMeta> AccountList;
	TArray<FString> Signers;
	
	FString BlockHash;
	TArray<uint8> TransactionData;

	struct FSignature
	{
		TArray<uint8> Data;
		FSignature(const TArray<uint8>& Signature) : Data(Signature) {}
	};
	TMap<FString, FSignature> SignersSignature;

	uint8 RequiredSignatures;
	uint8 ReadOnlySignedAccounts;
	uint8 ReadOnlyUnsignedAccounts;
};
