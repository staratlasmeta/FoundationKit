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
#include "IWebSocket.h"

#include "WebSocket.generated.h"

struct FSubscriptionRequest;

UCLASS(Abstract)
class FOUNDATION_API UWebSocket : public UObject
{
	GENERATED_BODY()

public:
	
	void Init(const FString& InURL);
	virtual void Connect();
	virtual void Close();
	bool IsConnected() const; 

	virtual bool Subscribe(TSharedRef<FSubscriptionRequest> RequestData);
	virtual bool Unsubscribe(TSharedRef<FSubscriptionRequest> RequestData);
	
	TSharedPtr<IWebSocket> WebSocket;
	FString URL;

	virtual void OnConnectionResultEvent(bool bSuccess, const FText& ResultText);
	virtual void OnConnectionClosedEvent(bool bWasClean, const FText& ResultText);
	virtual void OnMessageReceivedEvent(const FString& Message);

	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnWebSocketConnectionResult, bool bSuccess, const FText& ResultText);
	FOnWebSocketConnectionResult OnConnectionResult;
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnWebSocketConnectionClosed, bool bWasClean, const FText& ResultText);
	FOnWebSocketConnectionClosed OnConnectionClosed;
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnWebSocketMessageReceived, const FString& Message);
	FOnWebSocketMessageReceived OnMessageReceived;

protected:

	TMap<int32, TSharedRef<FSubscriptionRequest>> PendingSubscriptionConfirm;
	TMap<int32, TSharedRef<FSubscriptionRequest>> PendingUnsubscriptionConfirm;
	TMap<int32, TSharedRef<FSubscriptionRequest>> ActiveSubscriptions;
};
