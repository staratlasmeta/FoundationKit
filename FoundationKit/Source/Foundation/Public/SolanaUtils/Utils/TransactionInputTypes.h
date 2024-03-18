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

#include "Crypto/CryptoUtils.h"
#include "Crypto/Base58.h"

struct FOUNDATION_API FTransferCheckedTokensTrxInput
{
	TArray<uint8> Sender;
	TArray<uint8> Receiver;
	TArray<uint8> Mint;
	TArray<uint8> SenderTokenAccount;
	TArray<uint8> ReceiverTokenAccount;
	TArray<uint8> Amount;
	uint8 Decimals;

	bool bInitialized = false;
	bool bCreateReceiveTokenAccount = false;
	
	FTransferCheckedTokensTrxInput(): Decimals(0)
	{
	}

	FTransferCheckedTokensTrxInput(const FString& SenderId, const FString& ReceiverId
	                               , const FString& MintId, const FString& SenderTokenAccountId, const FString& ReceiverTokenAccountId
	                               , uint64 InAmount, uint8 InDecimals)
	{
		bInitialized = true;
		
		Sender = FBase58::DecodeBase58(SenderId);
		Receiver = FBase58::DecodeBase58(ReceiverId);
		Mint = FBase58::DecodeBase58(MintId);
		SenderTokenAccount = FBase58::DecodeBase58(SenderTokenAccountId);
		ReceiverTokenAccount = FBase58::DecodeBase58(ReceiverTokenAccountId);
		Amount = FCryptoUtils::Int64ToDataArray(InAmount);
		Decimals = InDecimals;
	}

	FTransferCheckedTokensTrxInput(const FString& SenderId, const FString& ReceiverId
	, const FString& MintId, uint64 InAmount, uint8 InDecimals)
	{
		bInitialized = true;
		
		Sender = FBase58::DecodeBase58(SenderId);
		Receiver = FBase58::DecodeBase58(ReceiverId);
		Mint = FBase58::DecodeBase58(MintId);
		SenderTokenAccount = FBase58::DecodeBase58(FCryptoUtils::GetAssociatedTokenAddress(SenderId, MintId));
		ReceiverTokenAccount = FBase58::DecodeBase58(FCryptoUtils::GetAssociatedTokenAddress(ReceiverId, MintId));
		Amount = FCryptoUtils::Int64ToDataArray(InAmount);
		Decimals = InDecimals;
	}
};