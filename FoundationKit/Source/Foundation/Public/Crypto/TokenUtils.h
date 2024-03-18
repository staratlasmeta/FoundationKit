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

struct FOUNDATION_API FTokenAccount
{
	/* 000 */ FString Mint; // 32 bytes
	/* 032 */ FString Owner; // 32 bytes
	/* 064 */ uint64 Amount; // 8 bytes

	// not yet used
	// /* 072 */ TArray<uint8> Delegate; // 32 + 4 bytes
	// /* 108 */ uint8 State; // 1 bytes
	// /* 109 */ TArray<uint8> IsNative; // 8 + 4 bytes
	// /* 121 */ UINT64 DelegatedAmount; // 8 bytes
	// /* 129 */ TArray<uint8> CloseAuthority; // 32 + 4 bytes

	/* 165 */
};

struct FOUNDATION_API FTokenUtils
{
	static uint32 TokenAccountSize;
	
	static FString TokenProgramId;
	static FString AssociatedTokenProgramId;

	static void ParseTokenAccountData(const TArray<FString>& Data, OUT FTokenAccount& TokenAccount);
};