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
#include "Network/SolanaWebSocket.h"

#include "Network/NetworkRequest.h"
#include "Network/SubscriptionUtils.h"

TSharedRef<FSubscriptionRequest> USolanaWebSocket::SubscribeAccount(const FString& AccountPubkey, const FOnSubscriptionResult& OnSubscriptionResult, const FOnSubscriptionNotification& OnSubscriptionNotification)
{
	TSharedRef<FSubscriptionRequest> AccountSubscribeRequest = FSubscriptionUtils::RequestAccountSubscribe(AccountPubkey);
	AccountSubscribeRequest->OnSubscriptionNotification = OnSubscriptionNotification;
	AccountSubscribeRequest->OnSubscriptionResult = OnSubscriptionResult;
	
	Subscribe(AccountSubscribeRequest);

	return AccountSubscribeRequest;
}

void USolanaWebSocket::UnsubscribeAccount(uint32 SubscriptionID, const FOnSubscriptionResult& OnSubscriptionResult)
{
	const TSharedRef<FSubscriptionRequest> AccountUnsubscribeRequest = FSubscriptionUtils::RequestAccountUnsubscribe(SubscriptionID);
	AccountUnsubscribeRequest->OnSubscriptionResult = OnSubscriptionResult;
	Unsubscribe(AccountUnsubscribeRequest);
}

TSharedRef<FSubscriptionRequest> USolanaWebSocket::SubscribeProgram(const FString& ProgramPubKey, const uint32& ProgramDataSize, const uint32& memcmp_offset, const FString& memcmp_bytes, const FOnSubscriptionResult& OnSubscriptionResult, const FOnSubscriptionNotification& OnSubscriptionNotification)
{
	TSharedRef<FSubscriptionRequest> ProgramSubscribeRequest = FSubscriptionUtils::RequestProgramSubscribe(ProgramPubKey, ProgramDataSize, memcmp_offset, memcmp_bytes);
	ProgramSubscribeRequest->OnSubscriptionNotification = OnSubscriptionNotification;
	ProgramSubscribeRequest->OnSubscriptionResult = OnSubscriptionResult;
	Subscribe(ProgramSubscribeRequest);

	return ProgramSubscribeRequest;
}

void USolanaWebSocket::UnsubscribeProgram(uint32 SubscriptionID, const FOnSubscriptionResult& OnSubscriptionResult)
{
	const TSharedRef<FSubscriptionRequest> ProgramUnsubscribeRequest = FSubscriptionUtils::RequestProgramUnsubscribe(SubscriptionID);
	ProgramUnsubscribeRequest->OnSubscriptionResult = OnSubscriptionResult;
	
	Unsubscribe(ProgramUnsubscribeRequest);
}

TSharedRef<FSubscriptionRequest> USolanaWebSocket::SubscribeLog(const FString& Mention, const FOnSubscriptionResult& OnSubscriptionResult, const FOnSubscriptionNotification& OnSubscriptionNotification)
{
	TSharedRef<FSubscriptionRequest> LogSubscribeRequest = FSubscriptionUtils::RequestLogsSubscribe(Mention);
	LogSubscribeRequest->OnSubscriptionNotification = OnSubscriptionNotification;
	LogSubscribeRequest->OnSubscriptionResult = OnSubscriptionResult;
	
	Subscribe(LogSubscribeRequest);

	return LogSubscribeRequest;
}

void USolanaWebSocket::UnsubscribeLog(uint32 SubscriptionID, const FOnSubscriptionResult& OnSubscriptionResult)
{
	const TSharedRef<FSubscriptionRequest> LogUnsubscribeRequest = FSubscriptionUtils::RequestLogsUnsubscribe(SubscriptionID);
	LogUnsubscribeRequest->OnSubscriptionResult = OnSubscriptionResult;
	Unsubscribe(LogUnsubscribeRequest);
}

TSharedRef<FSubscriptionRequest> USolanaWebSocket::SubscribeSignatures(const FString& Signature, const FOnSubscriptionResult& OnSubscriptionResult, const FOnSubscriptionNotification& OnSubscriptionNotification)
{
	const TSharedRef<FSubscriptionRequest> SignatureSubscribeRequest = FSubscriptionUtils::RequestSignatureSubscribe(Signature);
	SignatureSubscribeRequest->OnSubscriptionNotification = OnSubscriptionNotification;
	SignatureSubscribeRequest->OnSubscriptionResult = OnSubscriptionResult;
	Subscribe(SignatureSubscribeRequest);

	return SignatureSubscribeRequest;
}

void USolanaWebSocket::StartHeartbeat()
{
	UE_LOG(LogWebSocket, Verbose, TEXT("[%s] WS Starting Heartbeat"), *URL);
	GetWorld()->GetTimerManager().SetTimer(
		HeartbeatTimer, this, &ThisClass::Heartbeat,
		GetDefault<UFoundationSettings>()->HeartbeatRate,
		true,10.f
	);
}

void USolanaWebSocket::StopHeartbeat()
{
	UE_LOG(LogWebSocket, Log, TEXT("[%s] WS Stopping Heartbeat"), *URL);
	HeartbeatTimer.Invalidate();
}

void USolanaWebSocket::Heartbeat()
{
	if(WebSocket.IsValid() && WebSocket->IsConnected())
	{
		//UE_LOG(LogWebSocket, Log, TEXT("[%s] WS Heartbeat"), *URL);
		WebSocket->Send(TEXT("ping"));
	}
}

void USolanaWebSocket::OnConnectionResultEvent(bool bSuccess, const FText& ResultText)
{
	UWebSocket::OnConnectionResultEvent(bSuccess, ResultText);
	
	if (bSuccess)
	{
		StartHeartbeat();	
	}
}

void USolanaWebSocket::OnConnectionClosedEvent(bool bWasClean, const FText& ResultText)
{
	StopHeartbeat();
	
	Super::OnConnectionClosedEvent(bWasClean, ResultText);
}

void USolanaWebSocket::OnMessageReceivedEvent(const FString& Message)
{
	Super::OnMessageReceivedEvent(Message);

	TSharedPtr<FJsonObject> ParsedJSON;
	TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<>::Create(Message);

	if (!ensureAlways(FJsonSerializer::Deserialize(Reader, ParsedJSON)))
	{
		return;
	}

	if (!ensureAlways(ParsedJSON.IsValid()))
	{
		return;
	}
	
	int32 RequestID;
	if(ParsedJSON->HasField("id") && ParsedJSON->TryGetNumberField("id", RequestID))
	{
		ParseSubUnsubConfirmation(*ParsedJSON);
		return;
	}
	FString Method;
	if (ParsedJSON->HasField("method") && ParsedJSON->TryGetStringField("method", Method))
	{
		ParseNotification(*ParsedJSON);
		return;
	}
}

void USolanaWebSocket::ParseSubUnsubConfirmation(const FJsonObject& data)
{
	const int RequestID = data.GetIntegerField("id");

	if(PendingSubscriptionConfirm.Contains(RequestID))
	{
		const TSharedRef<FSubscriptionRequest> Request = PendingSubscriptionConfirm.FindAndRemoveChecked(RequestID);
		
		if (const int32 SubscriptionID = data.GetIntegerField("result"))
		{
			Request->SubscriptionID = SubscriptionID;
			ActiveSubscriptions.Add(SubscriptionID, Request);

			//UE_LOG(LogWebSocket, Log, TEXT("[%s]<%d> WS Request Subscription confirmed [%d]"), *URL, RequestID, SubscriptionID);
			Request->OnSubscriptionResult.Broadcast(Request, true, FText::FromString(TEXT("OK")));
		}
		else
		{
			UE_LOG(LogWebSocket, Error, TEXT("[%s]<%d> WS Subscription failed"), *URL, RequestID);
			Request->OnSubscriptionResult.Broadcast(Request, false, FText::FromString(TEXT("Subscription failed.")));
		}
	}
	else if (PendingUnsubscriptionConfirm.Contains(RequestID))
	{
		const TSharedRef<FSubscriptionRequest> Request = PendingUnsubscriptionConfirm.FindAndRemoveChecked(RequestID);
		
		if(data.GetBoolField("result"))
		{
			// Delete the object from hashmap
			const int32 SubscriptionID = Request->SubscriptionID;
			ActiveSubscriptions.Remove(SubscriptionID);
			
			UE_LOG(LogWebSocket, Log, TEXT("[%s]<%d> WS Request Unsubscription confirmed [%d]"), *URL, RequestID, SubscriptionID);
			Request->OnSubscriptionResult.Broadcast(Request, true, FText::FromString(TEXT("OK")));
		}
		else
		{
			UE_LOG(LogWebSocket, Error, TEXT("[%s]<%d> WS Unsubscription failed"), *URL, RequestID);
			Request->OnSubscriptionResult.Broadcast(Request, false, FText::FromString(TEXT("Unsubscription failed.")));
		}
			
	}
}

void USolanaWebSocket::ParseNotification(const FJsonObject& data)
{
	bool bSuccess = true;
	FString ResultMessage = TEXT("OK");
	
	const TSharedPtr<FJsonObject>* ParamsObject;
	if (data.TryGetObjectField("params", ParamsObject))
	{
		check(ParamsObject && ParamsObject->IsValid());

		int32 SubscriptionNumber;
		if (ParamsObject->Get()->TryGetNumberField("subscription", SubscriptionNumber))
		{
			if (ensureAlways(ActiveSubscriptions.Contains(SubscriptionNumber)))
			{
				TSharedRef<FSubscriptionRequest> SubscriptionRequest = ActiveSubscriptions.FindChecked(SubscriptionNumber);
				SubscriptionRequest->OnSubscriptionNotification.Broadcast(data, SubscriptionRequest);
			}
			else
			{
				bSuccess = false;
				ResultMessage = TEXT("Could not found a subscription for this update.");
			}
		}
		else
		{
			bSuccess = false;
			ResultMessage = TEXT("Json object parsing error.");
		}
	}
	else if(const TSharedPtr<FJsonObject> ErrorObject = data.GetObjectField("error"))
	{
		bSuccess = false;
		ResultMessage = ErrorObject->GetStringField("message");
	}

	if (!bSuccess)
	{
		UE_LOG(LogWebSocket, Error, TEXT("[%s] WS Failed to parse notification: %s."), *URL, *ResultMessage);
	}
}
