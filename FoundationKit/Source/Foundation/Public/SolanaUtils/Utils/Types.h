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
Contributers: Daniele Calanna, Riccardo Torrisi, Federico Arona
*/
#pragma once
#include "Algo/MinElement.h"

#include "Types.generated.h"

// |  ENT  | CS | ENT+CS |  MS  |
// +-------+----+--------+------+
// |  128  |  4 |   132  |  12  |
// |  160  |  5 |   165  |  15  |
// |  192  |  6 |   198  |  18  |
// |  224  |  7 |   231  |  21  |
// |  256  |  8 |   264  |  24  |

constexpr int PublicKeySize = 32;
constexpr int PrivateKeySize = 64;

constexpr int Base58PubKeySize = 44;
constexpr int Base58PrKeySize = 88;

USTRUCT()
struct FOUNDATION_API FBalanceContextJson
{
	GENERATED_BODY()
	UPROPERTY()	double slot = 0;
};

USTRUCT()
struct FOUNDATION_API FBalanceResultJson
{
	GENERATED_BODY()
	UPROPERTY()	FBalanceContextJson context;
	UPROPERTY()	double value = 0;
};

USTRUCT()
struct FOUNDATION_API FTokenUIBalanceJson
{
	GENERATED_BODY()

	UPROPERTY()	FString amount;
	UPROPERTY()	double decimals = 0;
	UPROPERTY()	double uiAmount = 0;
	UPROPERTY()	FString uiAmountString;
};

USTRUCT()
struct FOUNDATION_API FTokenInfoBaseJson
{
	GENERATED_BODY()

	UPROPERTY()	bool isNative = false;
	UPROPERTY()	FString mint;
	UPROPERTY()	FString owner;
	UPROPERTY()	FString state;
	UPROPERTY()	FTokenUIBalanceJson tokenAmount;
};

USTRUCT()
struct FOUNDATION_API FTokenInfoJson : public FTokenInfoBaseJson
{
	GENERATED_BODY()

	UPROPERTY()	FString delegate;
	UPROPERTY()	FTokenUIBalanceJson delegatedAmount;
};

USTRUCT()
struct FOUNDATION_API FAccountInfoJson
{
	GENERATED_BODY()

	UPROPERTY()	TArray<FString> data;
	UPROPERTY()	bool executable;
	UPROPERTY()	uint64 lamports;
	UPROPERTY()	FString owner;
	UPROPERTY()	uint64 rentEpoch;

	FAccountInfoJson()
		: executable(false)
		, lamports(0)
		, owner(TEXT(""))
		, rentEpoch(0)
	{}
	
	bool IsValidAccount() const { return !owner.IsEmpty(); } 
};

USTRUCT()
struct FOUNDATION_API FProgramAccountJson
{
	GENERATED_BODY()

	UPROPERTY()	TArray<FString> data;
	UPROPERTY()	bool executable = false;
	UPROPERTY()	uint64 lamports = 0;
	UPROPERTY()	FString owner;
	UPROPERTY()	uint64 rentEpoch = 0;
};

struct FOUNDATION_API FInstructionLog : TSharedFromThis<FInstructionLog>
{
	typedef TArray<FString> FStringArray;
	
	uint32 InstructionLevel = 1;
	FString ProgramId;
	FString LogInvokeProgram;
	TMap<uint32, FStringArray> Logs;
	TArray<TSharedPtr<FInstructionLog>> InnerInstructionsLog;
	FString LogConsumed;
	FString LogResult;
	TSharedPtr<FInstructionLog> Parent = nullptr;
	
	FString GetLevelFirstLog() const;
	void GetLevelLogs(OUT TArray<FString>& LevelLogs) const;
};

USTRUCT()
struct FOUNDATION_API FLogsNotificationJson
{
	GENERATED_BODY()

	UPROPERTY() FString signature;
	UPROPERTY() TArray<FString> logs;
};

struct FOUNDATION_API FLogsNotificationData
{
	FString signature;
	TArray<TSharedPtr<FInstructionLog>> ParsedLog;

	FString GetFirstInstructionProgramId() const;
	TSet<FString> GetAllInstructionsProgramId() const;
	FString GetFirstInstructionLog() const;
};

USTRUCT()
struct FOUNDATION_API FProgramNotificationJson
{
	GENERATED_BODY()

	UPROPERTY() FString pubkey;
	UPROPERTY() FProgramAccountJson account;
};

USTRUCT()
struct FOUNDATION_API FParsedTokenDataJson
{
	GENERATED_BODY()

	UPROPERTY()	FString accountType;
	UPROPERTY()	FTokenInfoJson info;
	UPROPERTY()	uint64 space = 0;
};

USTRUCT()
struct FOUNDATION_API FTokenDataJson
{
	GENERATED_BODY()

	UPROPERTY()	FString program;
	UPROPERTY()	FParsedTokenDataJson parsed;
	UPROPERTY()	uint64 space = 0;
};

USTRUCT()
struct FOUNDATION_API FTokenAccountDataJson
{
	GENERATED_BODY()

	UPROPERTY()	FTokenDataJson data;
	UPROPERTY()	bool executable = false;
	UPROPERTY()	uint64 lamports = 0;
	UPROPERTY()	FString owner;
	UPROPERTY()	uint64 rentEpoch = 0;
};

USTRUCT()
struct FOUNDATION_API FTokenBalanceDataJson
{
	GENERATED_BODY()

	UPROPERTY()	FTokenAccountDataJson account;
	UPROPERTY()	FString pubkey;
};

USTRUCT()
struct FOUNDATION_API FTokenAccountArrayJson
{
	GENERATED_BODY()

	UPROPERTY()	TArray<FTokenBalanceDataJson> value;
};

USTRUCT()
struct FOUNDATION_API FTokenData
{
	GENERATED_BODY()
	
	UPROPERTY()	FString Name;
	UPROPERTY()	FString Mint;
	UPROPERTY()	uint64 Balance = 0;
};

