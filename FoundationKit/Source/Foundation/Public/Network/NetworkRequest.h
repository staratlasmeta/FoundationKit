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

#include "..\FoundationSettings.h"
#include "Interfaces/IHttpRequest.h"

struct FOUNDATION_API FRequestData : TSharedFromThis<FRequestData>
{
	FRequestData() : RequestID(++LastID) {}
	FRequestData(const FString& Verb) : RequestID(++LastID), Verb(Verb) {}
	virtual ~FRequestData() = default;

	void SendRequest();
	void CancelRequest();
	virtual void OnResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess) = 0;

	static uint32 LastID;
	
	uint32 RequestID = 0;
	FString Verb;
	FString Body;
	FString URL;
	FString ContentType = TEXT("application/json");
	FHttpRequestPtr HttpRequest = nullptr;
	
	DECLARE_MULTICAST_DELEGATE_FourParams(FRequestCallback, const FJsonObject&, TSharedRef<FRequestData> /*Request*/, bool /*bSuccess*/, const FText& /*ResultText*/);
	FRequestCallback Callback;
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnRequestCompleted, TSharedRef<FRequestData> /*Request*/, bool /*bSuccess*/, const FText& /*ResultText*/);
	FOnRequestCompleted OnRequestCompleted;
};

struct FOUNDATION_API FSolanaNetworkRequest : FRequestData
{
	FSolanaNetworkRequest(const FString& Verb = TEXT("POST"))
		: FRequestData(Verb)
	{
		URL = GetDefault<UFoundationSettings>()->GetNetworkURL();
	}

	virtual void OnResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess) override;
	
};