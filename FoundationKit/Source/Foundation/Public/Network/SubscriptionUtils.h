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

#include "CoreMinimal.h"
#include "SolanaUtils/Utils/Types.h"

struct FSubscriptionRequest;

class FOUNDATION_API FSubscriptionUtils
{
	
public:
	
	static TSharedRef<FSubscriptionRequest> RequestAccountSubscribe(const FString& PubKey);
	static TSharedRef<FSubscriptionRequest> RequestAccountUnsubscribe(uint32 SubscriptionID);
	static uint64 ParseAccountInfoNotification(const FJsonObject& data);

	static void ParseLog(const FLogsNotificationJson& LogsNotificationJson, OUT TArray<TSharedPtr<FInstructionLog>>& InstructionLog);
	static void PrintLog(const FLogsNotificationData& LogsNotificationData);
	static bool DoesMatchLogMessage(const FString& Log, const FString& MatchString);
	static TSharedPtr<FInstructionLog> GetFilteredInstructionLog(const FLogsNotificationData& LogsNotificationData, const FString& ProgramId, const FString& MatchString);
	static TSharedPtr<FInstructionLog> GetFilteredInstructionContainingLog(const FLogsNotificationData& LogsNotificationData, const FString& ProgramId, const FString& MatchString);
	static FString ExtractDataStringAfterMarker(const TSharedRef<FInstructionLog>& InstructionLogRef, const FString& Marker);
	static bool ExtractDataStringFilteredByFirstLog(OUT FString& Data, const FLogsNotificationData& LogsNotificationData, const FString& ProgramId, const FString& InstructionMatchString, const FString& Marker);
	static bool ExtractDataStringFilteredByLog(OUT FString& Data, const FLogsNotificationData& LogsNotificationData, const FString& ProgramId, const FString& InstructionMatchString, const FString& Marker);
	
	static TSharedRef<FSubscriptionRequest> RequestLogsSubscribe(const FString& PubKey);
	static TSharedRef<FSubscriptionRequest> RequestLogsUnsubscribe(uint32 SubscriptionID);
	static void ParseLogsNotification(const FJsonObject& data, OUT FLogsNotificationData& LogsNotificationData);

	static TSharedRef<FSubscriptionRequest> RequestProgramSubscribe(const FString& ProgramID, const uint32& DataSize, const uint32& memcmp_offset, const FString& memcmp_bytes);
	static TSharedRef<FSubscriptionRequest> RequestProgramUnsubscribe(uint32 SubscriptionID);
	static FProgramNotificationJson ParseProgramNotification(const FJsonObject& data);

	static TSharedRef<FSubscriptionRequest> RequestSignatureSubscribe(const FString& Signature);
	static TSharedRef<FSubscriptionRequest> RequestSignatureUnsubscribe(uint32 SubscriptionID);
	static bool ParseSignatureNotification(const FJsonObject& data);
};
