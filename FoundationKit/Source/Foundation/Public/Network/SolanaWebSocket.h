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
#include "SubscriptionRequest.h"
#include "WebSocket.h"

#include "SolanaWebSocket.generated.h"

UCLASS()
class FOUNDATION_API USolanaWebSocket : public UWebSocket
{
	GENERATED_BODY()
	
public:
	TSharedRef<FSubscriptionRequest> SubscribeAccount(const FString& AccountPubkey, const FOnSubscriptionResult& OnSubscriptionResult, const FOnSubscriptionNotification& OnSubscriptionNotification);
	void UnsubscribeAccount(uint32 SubscriptionID, const FOnSubscriptionResult& OnSubscriptionResult);

	TSharedRef<FSubscriptionRequest> SubscribeProgram(const FString& ProgramPubKey, const uint32& ProgramDataSize, const uint32& memcmp_offset, const FString& memcmp_bytes, const FOnSubscriptionResult& OnSubscriptionResult, const FOnSubscriptionNotification& OnSubscriptionNotification);
	void UnsubscribeProgram(uint32 SubscriptionID, const FOnSubscriptionResult& OnSubscriptionResult);
	
	TSharedRef<FSubscriptionRequest> SubscribeLog(const FString& Mention, const FOnSubscriptionResult& OnSubscriptionResult, const FOnSubscriptionNotification& OnSubscriptionNotification);
	void UnsubscribeLog(uint32 SubscriptionID, const FOnSubscriptionResult& OnSubscriptionResult);

	TSharedRef<FSubscriptionRequest> SubscribeSignatures(const FString& Signature, const FOnSubscriptionResult& OnSubscriptionResult, const FOnSubscriptionNotification& OnSubscriptionNotification);
	
	virtual void OnConnectionResultEvent(bool bSuccess, const FText& ResultText) override;
	virtual void OnConnectionClosedEvent(bool bWasClean, const FText& ResultText) override;
	virtual void OnMessageReceivedEvent(const FString& Message) override;

private:

	void Heartbeat();
	void StartHeartbeat();
	void StopHeartbeat();
	
	void ParseNotification(const FJsonObject& data);
	void ParseSubUnsubConfirmation(const FJsonObject& data);
	
	FTimerHandle HeartbeatTimer;
	
};
