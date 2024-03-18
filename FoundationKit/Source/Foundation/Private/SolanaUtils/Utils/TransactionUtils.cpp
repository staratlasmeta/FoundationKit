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
#include "SolanaUtils/TransactionUtils.h"
#include "Instructions.h"
#include "SolanaUtils/Transaction.h"
#include "SolanaUtils/Account.h"

TSharedRef<FTransaction> FTransactionUtils::TransferSOLTransaction(const FString& BlockHash, const FString& Sender, const FString& Receiver, uint64 Amount)
{
	const FAccount SenderAccount = FAccount::FromPublicKey(Sender);
	const FAccount ReceiverAccount = FAccount::FromPublicKey(Receiver);
	
	TSharedRef<FTransaction> Transaction = MakeShared<FTransaction>(BlockHash);
	Transaction->AddInstruction(FInstructionUtils::TransferLamports(SenderAccount.PublicKeyData, ReceiverAccount.PublicKeyData, Amount));
	Transaction->Build();
	return Transaction;
}

TSharedRef<FTransaction> FTransactionUtils::TransferTokenTransaction(const FString& BlockHash, const FTransferCheckedTokensTrxInput& Input)
{
	TSharedRef<FTransaction> Transaction = MakeShared<FTransaction>(BlockHash);

	if(Input.bCreateReceiveTokenAccount) 
	{
		Transaction->AddInstruction(FInstructionUtils::CreateAssociatedTokenAccount(Input.Sender, Input.Receiver, Input.ReceiverTokenAccount, Input.Mint));
	}
	Transaction->AddInstruction(FInstructionUtils::TransferCheckedTokens(Input.Sender, Input.Mint, Input.SenderTokenAccount, Input.ReceiverTokenAccount, Input.Amount, Input.Decimals));

	Transaction->Build();

	return Transaction;
}

TSharedRef<FTransaction> FTransactionUtils::CreateAccountTransaction(const FString& BlockHash, const FAccount& NewAccount, const FString& Owner, const FString& Source, uint64 AccountSize)
{
	TSharedRef<FTransaction> Transaction = MakeShared<FTransaction>(BlockHash);

	ensureAlways(NewAccount.PrivateKeyData.Num() > 0);
	
	const FAccount& SourceAccount = FAccount::FromPublicKey(Source);

	const uint64 Rent = GetAccountMinimumBalanceRentExemption(AccountSize);
	Transaction->AddInstruction(FInstructionUtils::CreateAccount( NewAccount.PublicKeyData, FBase58::DecodeBase58(Owner), SourceAccount.PublicKeyData, AccountSize, Rent));
	Transaction->Build();
	
	NewAccount.Sign(Transaction->GetTransactionData(), FOnAccountSigned::CreateThreadSafeSP(Transaction, &FTransaction::AddSignature));
	
	return Transaction;
}
