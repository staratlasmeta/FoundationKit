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

class UWebSocket;

DEFINE_LOG_CATEGORY_STATIC(LogWebSocket, Log, All);

struct FSubscriptionRequest;
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnSubscriptionNotification, const FJsonObject& /*Json*/, TSharedRef<FSubscriptionRequest> /*SubscriptionRequest*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnSubscriptionResult, TSharedRef<FSubscriptionRequest> SubscriptionRequest, bool bSuccess, const FText& ResultText);

struct FOUNDATION_API FSubscriptionRequest : TSharedFromThis<FSubscriptionRequest>
{
	FSubscriptionRequest() : RequestID(++LastID) {}
	virtual ~FSubscriptionRequest() = default;

	static uint32 LastID;

	UWebSocket* SubscriptionOwner = nullptr;
	FString Body = TEXT("");
	uint32 SubscriptionID = 0;
	uint32 RequestID = 0;

	FOnSubscriptionNotification OnSubscriptionNotification;
	FOnSubscriptionResult OnSubscriptionResult;
};