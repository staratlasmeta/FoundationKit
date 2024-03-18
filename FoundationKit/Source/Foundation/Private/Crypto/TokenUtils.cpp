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
#include "Crypto/TokenUtils.h"

#include "Crypto/Base58.h"

uint32 FTokenUtils::TokenAccountSize = 165;

FString FTokenUtils::TokenProgramId = TEXT("TokenkegQfeZyiNwAJbNbGKPFXCWuBvf9Ss623VQ5DA");
FString FTokenUtils::AssociatedTokenProgramId = TEXT("ATokenGPvbdGVxr1b2hvZbsiqW5xWH25efTNsLJA8knL");

void FTokenUtils::ParseTokenAccountData(const TArray<FString>& Data, FTokenAccount& TokenAccount)
{
	const FString& StringData = Data.IsEmpty() ? TEXT("") : Data[0];
	
	TArray<uint8> decoded;
	decoded.AddZeroed(FBase64::GetDecodedDataSize(StringData));
	FBase64::Decode(StringData, decoded);

	TokenAccount.Mint = FBase58::EncodeBase58Fast(decoded.GetData() + 0, 32);
	TokenAccount.Owner = FBase58::EncodeBase58Fast(decoded.GetData() + 32, 32);
	FMemory::Memcpy(&TokenAccount.Amount, decoded.GetData() + 64, 8);
}
