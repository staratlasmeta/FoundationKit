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
#include "Network/SubscriptionUtils.h"

#include <regex>
#include "JsonObjectConverter.h"
#include "Network/SubscriptionRequest.h"

TSharedRef<FSubscriptionRequest> FSubscriptionUtils::RequestAccountSubscribe(const FString& PubKey)
{
	TSharedRef<FSubscriptionRequest> request = MakeShareable(new FSubscriptionRequest());
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"accountSubscribe","params":["%s", {"commitment":"confirmed"}]})")
		, request->RequestID
		, *PubKey
	);
	
	return request;
}

TSharedRef<FSubscriptionRequest> FSubscriptionUtils::RequestAccountUnsubscribe(uint32 SubscriptionID)
{
	TSharedRef<FSubscriptionRequest> request = MakeShareable(new FSubscriptionRequest());

	request->SubscriptionID = SubscriptionID;
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"accountUnsubscribe","params":[%d]})")
		, request->RequestID
		, request->SubscriptionID
	);
	
	return request;
}

uint64 FSubscriptionUtils::ParseAccountInfoNotification(const FJsonObject& data)
{
	const TSharedPtr<FJsonObject> params = data.GetObjectField("params");
	const TSharedPtr<FJsonObject> result = params->GetObjectField("result");
	const TSharedPtr<FJsonObject> value = result->GetObjectField("value");
	return value->GetNumberField("lamports");
}

TSharedRef<FSubscriptionRequest> FSubscriptionUtils::RequestLogsSubscribe(const FString& PubKey)
{
	TSharedRef<FSubscriptionRequest> request = MakeShareable(new FSubscriptionRequest());
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"logsSubscribe","params":[{"mentions":["%s"]},{"commitment":"confirmed"}]})")
		, request->RequestID
		, *PubKey
	);
	
	return request;
}

TSharedRef<FSubscriptionRequest> FSubscriptionUtils::RequestLogsUnsubscribe(uint32 SubscriptionID)
{
	TSharedRef<FSubscriptionRequest> request = MakeShareable(new FSubscriptionRequest());

	request->SubscriptionID = SubscriptionID;
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"logsUnsubscribe","params":[%d]})")
		, request->RequestID
		, request->SubscriptionID
	);
	
	return request;
}

void FSubscriptionUtils::ParseLog(const FLogsNotificationJson& LogsNotificationJson, OUT TArray<TSharedPtr<FInstructionLog>>& InstructionLog)
{
	static std::regex invoke_regex = std::regex("^Program (\\w+) invoke \\[(\\d+)\\]$");
	static std::regex result_regex = std::regex("^Program (\\w+) (?:success|failed:.*)$");
	static std::regex compute_units_regex = std::regex("^Program (\\w+) consumed \\d+ of \\d+ compute units$");
	
	TSharedPtr<FInstructionLog> CurrentInstLog = nullptr;
	for (const FString& Log : LogsNotificationJson.logs)
	{
		std::string logStdString = std::string(TCHAR_TO_UTF8(*Log));
		std::smatch match;
		
		if (regex_match(logStdString, match, invoke_regex))
		{
			TSharedPtr<FInstructionLog> TempInstLog = MakeShareable(new FInstructionLog);
			TempInstLog->LogInvokeProgram = Log;

			if (match.size() >= 3)
			{
				TempInstLog->ProgramId = FString(match[1].str().c_str());
				TempInstLog->InstructionLevel = FCString::Atoi(*FString(match[2].str().c_str()));
			}
			
			// first level
			if (!CurrentInstLog.IsValid() || TempInstLog->InstructionLevel == 1)
			{
				CurrentInstLog = TempInstLog;
				InstructionLog.Add(CurrentInstLog);
			}
			else
			{
				if (!ensure(CurrentInstLog.IsValid())) continue;
				
				// find same level
				while (TempInstLog->InstructionLevel < CurrentInstLog->InstructionLevel)
				{
					if (!ensure(CurrentInstLog->Parent.IsValid())) continue;
					
					CurrentInstLog = CurrentInstLog->Parent;
				}
				if (TempInstLog->InstructionLevel == CurrentInstLog->InstructionLevel)
				{
					if (!ensure(CurrentInstLog->Parent.IsValid())) continue;
					
					TempInstLog->Parent = CurrentInstLog->Parent;
					TempInstLog->Parent->InnerInstructionsLog.Add(TempInstLog);
					CurrentInstLog = TempInstLog;
				}
				else if (TempInstLog->InstructionLevel > CurrentInstLog->InstructionLevel)
				{
					TempInstLog->Parent = CurrentInstLog;
					CurrentInstLog->InnerInstructionsLog.Add(TempInstLog);
					CurrentInstLog = TempInstLog;
				}
			}
		}
		else if (regex_match(logStdString, match, compute_units_regex))
		{
			if (!ensure(CurrentInstLog.IsValid())) continue;
			CurrentInstLog->LogConsumed = Log;
		}
		else if (regex_match(logStdString, match, result_regex))
		{
			if (!ensure(CurrentInstLog.IsValid())) continue;
			CurrentInstLog->LogResult = Log;
			CurrentInstLog = CurrentInstLog->Parent;
		}
		else
		{
			if (!ensure(CurrentInstLog.IsValid())) continue;
			uint32 LogPosition = CurrentInstLog->InnerInstructionsLog.Num();

			if (!CurrentInstLog->Logs.Contains(LogPosition))
			{
				CurrentInstLog->Logs.Add(LogPosition, {Log});	
			}
			else
			{
				TArray<FString> StringArray = CurrentInstLog->Logs.FindChecked(LogPosition);
				StringArray.Add(Log);
				CurrentInstLog->Logs.Add(LogPosition, StringArray);
			}
		}
	}
}

void FSubscriptionUtils::PrintLog(const FLogsNotificationData& LogsNotificationData)
{
	typedef TArray<FString> FStringArray;

	typedef TFunction<void(const TArray<TSharedPtr<FInstructionLog>>&, const TMap<uint32, FStringArray>&)> LogLambda;

	LogLambda Lambda = [&Lambda](const TArray<TSharedPtr<FInstructionLog>>& ParentInnerInstructionsPtr, const TMap<uint32, FStringArray>& ParentLogs)
	{
		for (int32 Index = 0; Index < ParentInnerInstructionsPtr.Num(); ++Index)
		{
			auto InstructionLogPtr = ParentInnerInstructionsPtr[Index];
			
			if (!ensureAlways(InstructionLogPtr.IsValid())) continue;
			
			FString TabPadding;
			for (uint32 TabIndex = 0; TabIndex < InstructionLogPtr->InstructionLevel-1; ++TabIndex) TabPadding += TEXT("\t");

			FString ParentTabPadding = TEXT("");
			if (InstructionLogPtr->Parent.IsValid())
			{
				for (uint32 TabIndex = 0; TabIndex < InstructionLogPtr->Parent->InstructionLevel-1; ++TabIndex) ParentTabPadding += TEXT("\t");
			}

			if (InstructionLogPtr->InstructionLevel == 1)
			{
				FString StringInvoke = FString::Printf(TEXT("#%d Program (%s) Instruction"), InstructionLogPtr->InstructionLevel, *InstructionLogPtr->ProgramId);
				UE_LOG(LogTemp, Log, TEXT("-------------------------------------------------------------"));
				UE_LOG(LogTemp, Log, TEXT("%s"), *FString::Printf(TEXT("%s"), *StringInvoke));
			}
			else
			{
				FString StringInvoke = FString::Printf(TEXT("@%d Program (%s) Invoked"), InstructionLogPtr->InstructionLevel, *InstructionLogPtr->ProgramId);
				UE_LOG(LogTemp, Log, TEXT("%s"), *FString::Printf(TEXT("%s%s"), *ParentTabPadding, *StringInvoke));
			}

			if (InstructionLogPtr->Logs.Contains(0))
			{
				for (const FString& Log : InstructionLogPtr->Logs.FindChecked(0))
				{
					FString LogTmp = Log;
					LogTmp.ReplaceInline(TEXT("log:"), TEXT("logged:"), ESearchCase::IgnoreCase);
					UE_LOG(LogTemp, Log, TEXT("%s"), *FString::Printf(TEXT("%s%s"), *TabPadding, *LogTmp));
				}
			}

			Lambda(InstructionLogPtr->InnerInstructionsLog, InstructionLogPtr->Logs);

			FString ConsumedTmp = InstructionLogPtr->LogConsumed;
			ConsumedTmp.ReplaceInline(*InstructionLogPtr->ProgramId, TEXT(""), ESearchCase::IgnoreCase);
			ConsumedTmp.ReplaceInline(TEXT(" consumed"), TEXT("consumed:"), ESearchCase::IgnoreCase);
			if (!ConsumedTmp.IsEmpty())
			{
				UE_LOG(LogTemp, Log, TEXT("%s"), *FString::Printf(TEXT("%s%s"), *TabPadding, *ConsumedTmp));
			}
			
			FString ResultTmp = InstructionLogPtr->LogResult;
			ResultTmp.ReplaceInline(*InstructionLogPtr->ProgramId, TEXT("returned"), ESearchCase::IgnoreCase);
			UE_LOG(LogTemp, Log, TEXT("%s"), *FString::Printf(TEXT("%s%s"), *TabPadding, *ResultTmp));
			
			if (ParentLogs.Contains(Index+1))
			{
				if (!ensureAlways(InstructionLogPtr->Parent.IsValid())) continue;
				
				for (const FString& Log : ParentLogs.FindChecked(Index+1))
				{
					FString LogTmp = Log;
					LogTmp.ReplaceInline(TEXT("log:"), TEXT("logged:"), ESearchCase::IgnoreCase);
					UE_LOG(LogTemp, Log, TEXT("%s"), *FString::Printf(TEXT("%s%s"), *ParentTabPadding, *LogTmp));
				}
			}
				
		}
	};

	Lambda(LogsNotificationData.ParsedLog, {});
}

bool FSubscriptionUtils::DoesMatchLogMessage(const FString& Log, const FString& MatchString)
{
	static std::regex regex = std::regex("^Program log: (.*)$");
	const std::string logStdString = std::string(TCHAR_TO_UTF8(*Log));
	std::smatch match;

	const bool bRegexMatch = regex_match(logStdString, match, regex);
	const bool bHasMatched = match.size() >= 2;
	if (!bRegexMatch || !bHasMatched)
	{
		return false;
	}
	
	const FString ExtractedString = FString(UTF8_TO_TCHAR(match[1].str().c_str()));
	return ExtractedString == MatchString;
}

TSharedPtr<FInstructionLog> FSubscriptionUtils::GetFilteredInstructionLog(const FLogsNotificationData& LogsNotificationData, const FString& ProgramId, const FString& MatchString)
{
	for (const TSharedPtr<FInstructionLog>& InstructionLogPtr : LogsNotificationData.ParsedLog)
	{
		if (!ensureAlways(InstructionLogPtr)) continue;
		if (InstructionLogPtr->ProgramId != ProgramId) continue;
		
		if (DoesMatchLogMessage(InstructionLogPtr->GetLevelFirstLog(), MatchString))
		{
			return InstructionLogPtr;
		}
	}

	return nullptr;
	
}

TSharedPtr<FInstructionLog> FSubscriptionUtils::GetFilteredInstructionContainingLog(const FLogsNotificationData& LogsNotificationData, const FString& ProgramId, const FString& MatchString)
{
	for (const TSharedPtr<FInstructionLog>& InstructionLogPtr : LogsNotificationData.ParsedLog)
	{
		if (!ensureAlways(InstructionLogPtr)) continue;
		if (InstructionLogPtr->ProgramId != ProgramId) continue;

		TArray<FString> LevelLogs;
		InstructionLogPtr->GetLevelLogs(LevelLogs);

		for (const FString& Log : LevelLogs)
		{
			if (DoesMatchLogMessage(Log, MatchString))
			{
				return InstructionLogPtr;
			}
		}
	}

	return nullptr;
}

FString FSubscriptionUtils::ExtractDataStringAfterMarker(const TSharedRef<FInstructionLog>& InstructionLogRef, const FString& Marker)
{
	TArray<FString> LevelLogs;
	InstructionLogRef->GetLevelLogs(LevelLogs);

	for (auto Index = 0; Index < LevelLogs.Num(); ++Index)
	{
		const bool bIsNextIndexValid = Index+1 < LevelLogs.Num();
		if (DoesMatchLogMessage(LevelLogs[Index], Marker) && bIsNextIndexValid)
		{
			const FString& DataLogString = LevelLogs[Index+1];

			if (DataLogString.IsEmpty()) return TEXT("");
	
			const FString FullString = FString::Printf(TEXT("^Program log: (.*)$"));
			static std::regex regex = std::regex(TCHAR_TO_UTF8(*FullString));
			const std::string logStdString = std::string(TCHAR_TO_UTF8(*DataLogString));
			std::smatch match;

			if (regex_match(logStdString, match, regex) && match.size() >= 2)
			{
				return UTF8_TO_TCHAR(match[1].str().c_str());
			}
		
			return TEXT("");
		}
	}
	
	return TEXT("");
}

bool FSubscriptionUtils::ExtractDataStringFilteredByFirstLog(OUT FString& Data, const FLogsNotificationData& LogsNotificationData,
	const FString& ProgramId, const FString& InstructionMatchString, const FString& Marker)
{
	const TSharedPtr<FInstructionLog> InstructionLogPtr = GetFilteredInstructionLog(LogsNotificationData, ProgramId, InstructionMatchString);
	
	if (!InstructionLogPtr.IsValid()) return false;
	
	Data = ExtractDataStringAfterMarker(InstructionLogPtr.ToSharedRef(), Marker);
	return !Data.IsEmpty();
}

bool FSubscriptionUtils::ExtractDataStringFilteredByLog(FString& Data, const FLogsNotificationData& LogsNotificationData, const FString& ProgramId, const FString& InstructionMatchString, const FString& Marker)
{
	const TSharedPtr<FInstructionLog> InstructionLogPtr = GetFilteredInstructionContainingLog(LogsNotificationData, ProgramId, InstructionMatchString);
	
	if (!InstructionLogPtr.IsValid()) return false;
	
	Data = ExtractDataStringAfterMarker(InstructionLogPtr.ToSharedRef(), Marker);
	return !Data.IsEmpty();
}

void FSubscriptionUtils::ParseLogsNotification(const FJsonObject& data, OUT FLogsNotificationData& LogsNotificationData)
{
	FLogsNotificationJson LogsNotificationJson;
	
	if (const TSharedPtr<FJsonObject> Params = data.GetObjectField("params"))
	{
		if (const TSharedPtr<FJsonObject> Result = Params->GetObjectField("result"))
		{
			if (const TSharedPtr<FJsonObject> Value = Result->GetObjectField("value"))
			{
				FJsonObjectConverter::JsonObjectToUStruct(Value.ToSharedRef(), &LogsNotificationJson);
			}
		}
	}

	LogsNotificationData.signature = LogsNotificationJson.signature;
	LogsNotificationData.ParsedLog.Empty();
	ParseLog(LogsNotificationJson, LogsNotificationData.ParsedLog);
}

TSharedRef<FSubscriptionRequest> FSubscriptionUtils::RequestProgramSubscribe(const FString& ProgramID, const uint32& DataSize, const uint32& memcmp_offset, const FString& memcmp_bytes)
{
	TSharedRef<FSubscriptionRequest> request = MakeShareable(new FSubscriptionRequest());

	request->Body = FString::Printf(
	TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"programSubscribe","params":["%s",{"encoding":"base64","commitment":"confirmed","filters":[{"dataSize":%d},{"memcmp":{"offset":%d,"bytes":"%s"}}]}]})")
		, request->RequestID
		, *ProgramID
		, DataSize
		, memcmp_offset
		, *memcmp_bytes
	);
	
	return request;
}

TSharedRef<FSubscriptionRequest> FSubscriptionUtils::RequestProgramUnsubscribe(uint32 SubscriptionID)
{
	TSharedRef<FSubscriptionRequest> request = MakeShareable(new FSubscriptionRequest());

	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"programUnsubscribe","params":[%d]})")
		, request->RequestID
		, SubscriptionID
	);
	
	return request;
}

FProgramNotificationJson FSubscriptionUtils::ParseProgramNotification(const FJsonObject& data)
{
	FProgramNotificationJson JsonData;
	
	if (const TSharedPtr<FJsonObject> Params = data.GetObjectField("params"))
	{
		if (const TSharedPtr<FJsonObject> Result = Params->GetObjectField("result"))
		{
			if (const TSharedPtr<FJsonObject> Value = Result->GetObjectField("value"))
			{
				FJsonObjectConverter::JsonObjectToUStruct(Value.ToSharedRef(), &JsonData);
			}
		}
	}
	
	return JsonData;
}

TSharedRef<FSubscriptionRequest> FSubscriptionUtils::RequestSignatureSubscribe(const FString& Signature)
{
	TSharedRef<FSubscriptionRequest> request = MakeShareable(new FSubscriptionRequest());

	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"signatureSubscribe","params":["%s",{"commitment":"confirmed"}]})")
		, request->RequestID
		, *Signature
	);
	
	return request;
}

TSharedRef<FSubscriptionRequest> FSubscriptionUtils::RequestSignatureUnsubscribe(uint32 SubscriptionID)
{
	TSharedRef<FSubscriptionRequest> request = MakeShareable(new FSubscriptionRequest());

	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"signatureUnsubscribe","params":[%d]})")
		, request->RequestID
		, SubscriptionID
	);
	
	return request;
};

bool FSubscriptionUtils::ParseSignatureNotification(const FJsonObject& data)
{
	if (const TSharedPtr<FJsonObject> Params = data.GetObjectField("params"))
	{
		if (const TSharedPtr<FJsonObject> Result = Params->GetObjectField("result"))
		{
			if (const TSharedPtr<FJsonObject> Value = Result->GetObjectField("value"))
			{
				const TSharedPtr<FJsonObject>* ErrObject = nullptr;
				return !Value->TryGetObjectField("err", ErrObject);
			}
		}
	}
	
	return false;
}