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
#include "Instructions.h"

#include "SolanaUtils/Account.h"
#include "Crypto/Base58.h"
#include "Crypto/CryptoUtils.h"
#include "SolanaUtils/Utils/Types.h"

constexpr int32 SystemProgramIndex_CreateAccount = 0;
constexpr int32 SystemProgramIndex_Transfer = 2;

constexpr int32 TokenProgramIndex_InitializeAccount = 1;
constexpr int32 TokenProgramIndex_Transfer = 3;
constexpr int32 TokenProgramIndex_TransferChecked = 12;

FString FInstructionUtils::SysvarRentId = TEXT("SysvarRent111111111111111111111111111111111");

FInstructionData FInstructionUtils::TransferLamports(const TArray<uint8>& Sender, const TArray<uint8>& Receiver, uint64 Lamports)
{
	FInstructionData result;

	TArray<uint8> SystemProgramId;
	SystemProgramId.SetNumZeroed(PublicKeySize);
	
	result.ProgramId.Append(SystemProgramId);
	
	result.Keys.Add(FAccountMeta( Sender, true, true));
	result.Keys.Add(FAccountMeta( Receiver, false, true));

	result.Keys.Add(FAccountMeta( result.ProgramId, false, false));
	
	result.Data.Append(FCryptoUtils::Int32ToDataArray(SystemProgramIndex_Transfer));
	result.Data.Append(FCryptoUtils::Int64ToDataArray(Lamports));
	
	return result;
}

FInstructionData FInstructionUtils::CreateAccount(const TArray<uint8>& NewAccount, const TArray<uint8>& Owner, const TArray<uint8>& Source, uint64 AccountSize, uint64 Rent)
{
	FInstructionData result;

	TArray<uint8> systemProgramId;
	systemProgramId.SetNumZeroed(PublicKeySize);
	
	result.ProgramId.Append(systemProgramId);
	
	result.Keys.Add(FAccountMeta( Source, true, true));
	result.Keys.Add(FAccountMeta( NewAccount, true, true));
	
	result.Keys.Add(FAccountMeta( result.ProgramId, false, false));
	
	result.Data.Append(FCryptoUtils::Int32ToDataArray(SystemProgramIndex_CreateAccount));
	result.Data.Append(FCryptoUtils::Int64ToDataArray(Rent));
	result.Data.Append(FCryptoUtils::Int64ToDataArray(AccountSize));
	result.Data.Append( Owner );
	
	return result;
}

FInstructionData FInstructionUtils::InitializeTokenAccount(const FAccount& account, const TArray<uint8>& mint, const FAccount& owner)
{
	FInstructionData result;

	result.ProgramId.Append(FBase58::DecodeBase58(FTokenUtils::TokenProgramId));
	
	result.Keys.Add(FAccountMeta( account.PublicKeyData, false, true));
	result.Keys.Add(FAccountMeta( mint, false, false));
	result.Keys.Add(FAccountMeta( owner.PublicKeyData, false, false));
	result.Keys.Add(FAccountMeta( FBase58::DecodeBase58(SysvarRentId), false, false));

	result.Keys.Add(FAccountMeta( result.ProgramId, false, false));
	
	result.Data.Add(TokenProgramIndex_InitializeAccount);
	
	return result;
}

FInstructionData FInstructionUtils::TransferCheckedTokens(
	const TArray<uint8>& Owner, const TArray<uint8>& Mint,
	const TArray<uint8>& SenderTokenAccount, const TArray<uint8>& ReceiverTokenAccount,
	const TArray<uint8>& Amount, const uint8 Decimals
)
{
	FInstructionData result;
	
	result.ProgramId.Append(FBase58::DecodeBase58(FTokenUtils::TokenProgramId));
	
	result.Keys.Add(FAccountMeta( SenderTokenAccount, false, true));
	result.Keys.Add(FAccountMeta( Mint, false, true));
	result.Keys.Add(FAccountMeta( ReceiverTokenAccount, false, true));
	result.Keys.Add(FAccountMeta( Owner, true, true));
	
	result.Keys.Add(FAccountMeta( result.ProgramId, false, false));

	result.Data.Add(TokenProgramIndex_TransferChecked);
	result.Data.Append(Amount);
	result.Data.Add(Decimals);
	
	return result;
}

FInstructionData FInstructionUtils::CreateAssociatedTokenAccount(
	const TArray<uint8>& Payer, const TArray<uint8>& Owner, const TArray<uint8>& AssociatedTokenAccount, const TArray<uint8>& Mint)
{
	FInstructionData result;

	TArray<uint8> SystemProgramId;
	SystemProgramId.SetNumZeroed(PublicKeySize);
	
	result.ProgramId.Append(FBase58::DecodeBase58(FTokenUtils::AssociatedTokenProgramId));
	
	result.Keys.Add(FAccountMeta( Payer, true, true));
	result.Keys.Add(FAccountMeta( AssociatedTokenAccount, false, true));
	result.Keys.Add(FAccountMeta( Owner, false, false));
	result.Keys.Add(FAccountMeta( Mint, false, false));
	result.Keys.Add(FAccountMeta( SystemProgramId, false, true));
	result.Keys.Add(FAccountMeta( FBase58::DecodeBase58(FTokenUtils::TokenProgramId), false, false));
	result.Keys.Add(FAccountMeta( FBase58::DecodeBase58(SysvarRentId), false, false));
	
	result.Keys.Add(FAccountMeta( FBase58::DecodeBase58(FTokenUtils::AssociatedTokenProgramId), false, false));
	
	return result;
}
