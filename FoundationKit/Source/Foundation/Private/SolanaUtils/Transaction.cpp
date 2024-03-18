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

Author: Jon Sawler
*/
#include "SolanaUtils/Transaction.h"

#include "Instructions.h"
#include "Crypto/Base58.h"
#include "Crypto/CryptoUtils.h"

uint32 FTransaction::LastID = 0;

FTransaction::FTransaction(const FString& currentBlockHash) : TransactionID(++LastID)
{
	BlockHash = currentBlockHash;

	RequiredSignatures = 0;
	ReadOnlySignedAccounts = 0;
	ReadOnlyUnsignedAccounts = 0;
}

FTransaction::FTransaction() : TransactionID(++LastID)
{
	RequiredSignatures = 0;
	ReadOnlySignedAccounts = 0;
	ReadOnlyUnsignedAccounts = 0;
}

void FTransaction::SetBlockHash(const FString& currentBlockHash)
{
	BlockHash = currentBlockHash;
}

void FTransaction::AddInstruction(const FInstructionData& instruction)
{
	Instructions.Add(instruction);
	for( const FAccountMeta& data: instruction.Keys)
	{
		int index = AccountList.IndexOfByPredicate([data](const FAccountMeta& entry){ return data.PublicKeyData == entry.PublicKeyData; } );
		if(index == INDEX_NONE)
		{
			AccountList.Add(data);
		}
		else
		{
			if( data.Writable && !AccountList[index].Writable )
			{
				AccountList[index] = data;
			}
		}
	}
	instruction.DataCallback.ExecuteIfBound(AccountList);
}

void FTransaction::AddInstructions(const TArray<FInstructionData>& instructions)
{
	Instructions.Append(instructions);
	for(const FInstructionData& instruction: instructions)
	{
		AddInstruction(instruction);
	}
}

uint8 FTransaction::GetAccountIndex(const FString& key) const
{
	return AccountList.IndexOfByPredicate([key](const FAccountMeta& data)
	{
		return data.PublicKey == key;
	});
}

bool FTransaction::HasAllSignersSignatures() const
{
	if (Signers.Num() != SignersSignature.Num()) return false;

	TSet<FString> SignersPubKeys;
	SignersSignature.GetKeys(SignersPubKeys);
	
	for (const FString& Signer : Signers)
	{
		if (SignersSignature.Contains(Signer) == false)
		{
			return false;
		}
	}
	
	return true;
}

TArray<uint8> FTransaction::Build()
{
	check(!BlockHash.IsEmpty())
	check(TransactionData.IsEmpty())
	
	UpdateAccountList();

	TransactionData = CreateTransactionData();
	
	return TransactionData;
}

const TArray<uint8>& FTransaction::GetTransactionData() const
{
	ensureAlways(!TransactionData.IsEmpty());
	return TransactionData;
}

void FTransaction::AddSignature(const FString& SignerPubKey, const TArray<uint8>& Signature, bool bSuccess, const FText& ResultText)
{
	if (!bSuccess)
	{
		OnTransactionSigned.Broadcast(TransactionID, TransactionData, bSuccess, ResultText);
		return;
	}
	
	SignersSignature.Add(SignerPubKey, Signature);
	
	// if we have all signatures call OnTransactionSigned
	if (HasAllSignersSignatures())
	{
		TArray<uint8> SignedTransaction;
		SignedTransaction.Append(FCryptoUtils::ShortVectorEncodeLength(Signers.Num()));

		for (const FString& Signer : Signers)
		{
			const FSignature& CurrentSignature = SignersSignature.FindChecked(Signer);
			SignedTransaction.Append(CurrentSignature.Data);
		}

		SignedTransaction.Append(TransactionData);
	
		OnTransactionSigned.Broadcast(TransactionID, SignedTransaction, true, FText::FromString(TEXT("OK")));
	}

}

void FTransaction::UpdateAccountList()
{
	TArray<FAccountMeta> SignersAccountMeta;
	for (int i = AccountList.Num()-1; i >= 0; --i)
	{
		const FAccountMeta& AccountMeta = AccountList[i];

		if (AccountMeta.Signer)
		{
			SignersAccountMeta.Add(AccountMeta);
			AccountList.RemoveAt(i);
		}
	}
	Algo::Reverse(SignersAccountMeta);

	// Sort writables to the top of list before reading Signers at the very top
	AccountList.Sort([](const FAccountMeta& A, const FAccountMeta& B) { return A.Writable && !B.Writable; });
	
	for (int i = 0; i < SignersAccountMeta.Num(); ++i)
	{
		const FAccountMeta& SignerAccountMeta = SignersAccountMeta[i];
		Signers.Add(SignerAccountMeta.PublicKey);
		AccountList.Insert(SignerAccountMeta, i);
	}
}

TArray<uint8> FTransaction::CreateTransactionData()
{
    TArray<uint8> accountKeysBuffer;
    for (FAccountMeta& accountMeta : AccountList)
    {
    	//Need to remove feepayer here????
        accountKeysBuffer.Append(accountMeta.PublicKeyData);
		UpdateHeaderInfo(accountMeta);
    }

	TArray<uint8> buffer;
	buffer.Add(RequiredSignatures);
	buffer.Add(ReadOnlySignedAccounts);
	buffer.Add(ReadOnlyUnsignedAccounts);
	
	buffer.Append(FCryptoUtils::ShortVectorEncodeLength(AccountList.Num()));
	buffer.Append(accountKeysBuffer);

	buffer.Append( FBase58::DecodeBase58(BlockHash));

	TArray<uint8> compiledInstructions = CompileInstructions();
	buffer.Append(FCryptoUtils::ShortVectorEncodeLength(Instructions.Num()));
	buffer.Append(compiledInstructions);

	return buffer;
}

TArray<uint8> FTransaction::CompileInstructions()
{
	TArray<uint8> result;
	
	for (FInstructionData& instruction: Instructions)
	{
		const int keyCount = instruction.Keys.Num() - 1;
		TArray<uint8> keyIndices;
		keyIndices.SetNum(keyCount);
	
		for (int i = 0; i < keyCount; i++)
		{
			keyIndices[i] = GetAccountIndex(instruction.Keys[i].PublicKey);
		}

		result.Add(GetAccountIndex(FBase58::EncodeBase58(instruction.ProgramId)));
		result.Append(FCryptoUtils::ShortVectorEncodeLength(keyCount));
		result.Append(keyIndices);
		result.Append(FCryptoUtils::ShortVectorEncodeLength(instruction.Data.Num()));
		result.Append(instruction.Data);
	}

	return result;
}

void FTransaction::UpdateHeaderInfo(const FAccountMeta& accountMeta)
{
	if (accountMeta.Signer)
	{
		RequiredSignatures += 1;
		if (!accountMeta.Writable)
			ReadOnlySignedAccounts += 1;
	}
	else 
	{
		if (!accountMeta.Writable)
			ReadOnlyUnsignedAccounts += 1;
	}
}
