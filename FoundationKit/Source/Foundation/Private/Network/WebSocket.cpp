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
#include "Network/WebSocket.h"
#include "WebSocketsModule.h"
#include "Network/SubscriptionRequest.h"

void UWebSocket::Init(const FString& InURL)
{
	if (!FModuleManager::Get().IsModuleLoaded(("WebSockets")))
	{
		FModuleManager::Get().LoadModule("WebSockets");
	}
	
	URL = InURL;
	WebSocket = FWebSocketsModule::Get().CreateWebSocket(URL);
	UE_LOG(LogWebSocket, Log, TEXT("[%s] Creating WS"), *this->URL);
}

void UWebSocket::Connect()
{
	if (!ensureAlways(WebSocket.IsValid())) { return; }
	if (!ensureAlways(!WebSocket->IsConnected())) { return; }

	WebSocket->OnConnected().AddWeakLambda(this, [this]()
	{
		UE_LOG(LogWebSocket, Log, TEXT("[%s] WS Connected"), *this->URL);
		OnConnectionResultEvent(true, FText::FromString(TEXT("OK")));
	});

	WebSocket->OnConnectionError().AddWeakLambda(this, [this](const FString& Error)
	{
		UE_LOG(LogWebSocket, Error, TEXT("[%s] WS Connection Error %s"), *URL, *Error);
		OnConnectionResultEvent(false, FText::FromString(Error));
	});
	
	/*
	WebSocket->OnRawMessage().AddWeakLambda(this, [this](const void* Data, SIZE_T Size, SIZE_T BytesRemaining) 
	{
		UE_LOG(LogWebSocket, Log, TEXT("[%s] WS Raw Message Received"), *URL);
		OnRawMessageReceivedEvent(this, TEXT("RAW MESSAGE"));
	});
	*/
	
	WebSocket->OnClosed().AddWeakLambda(this, [this](int32 StatusCode, const FString& Reason, bool bWasClean)
	{
		if (bWasClean)
		{
			UE_LOG(LogWebSocket, Log, TEXT("[%s] WS Closed with Reason [%s]"), *URL, *Reason);
		}
		else
		{
			UE_LOG(LogWebSocket, Error, TEXT("[%s] WS Closed with Reason [%s]"), *URL, *Reason);
		}
		OnConnectionClosedEvent(bWasClean, FText::FromString(Reason));
	});

	WebSocket->OnMessage().AddWeakLambda(this, [this](const FString& Message)
	{
		 UE_LOG(LogWebSocket, Log, TEXT("[%s] WS Message Received [%s]"), *URL, *Message);
		OnMessageReceivedEvent(Message);
	});
	
	UE_LOG(LogWebSocket, Log, TEXT("[%s] WS Connecting..."), *URL);
	WebSocket->Connect();
}

void UWebSocket::Close()
{
	if (!ensureAlways(WebSocket.IsValid())) { return; }
	if (!WebSocket->IsConnected()) { return; }
	
	UE_LOG(LogWebSocket, Log, TEXT("[%s] Closing WS"), *this->URL);
	WebSocket->Close();
}

bool UWebSocket::IsConnected() const
{
	if (!ensureAlways(WebSocket.IsValid())) { return false; }
	return WebSocket->IsConnected();
}

bool UWebSocket::Subscribe(TSharedRef<FSubscriptionRequest> RequestData)
{
	if (!ensureAlways(WebSocket.IsValid()))
	{
		UE_LOG(LogWebSocket, Error, TEXT("[%s]<%d> WS Subscription failed: Invalid WebSocket."), *URL, RequestData->RequestID);
		RequestData->OnSubscriptionResult.Broadcast(RequestData, false, FText::FromString(TEXT("Subscription failed: Invalid WebSocket.")));
		return false;
	}

	// TODO maybe just return false
	if (!ensureAlways(!IsValid(RequestData->SubscriptionOwner)))
	{
		UE_LOG(LogWebSocket, Error, TEXT("[%s]<%d> WS subscription request has already been sent."), *URL, RequestData->RequestID);
		RequestData->OnSubscriptionResult.Broadcast(RequestData, false, FText::FromString(TEXT("Subscription request has already been sent.")));
		return false;
	}
	
	// TODO maybe just return false
	if (!WebSocket->IsConnected())
	{
		UE_LOG(LogWebSocket, Error, TEXT("[%s]<%d> WS is not connected."), *URL, RequestData->RequestID);
		RequestData->OnSubscriptionResult.Broadcast(RequestData, false, FText::FromString(TEXT("Websocket is not connected.")));
		return false;
	}
	
	PendingSubscriptionConfirm.Add(RequestData->RequestID, RequestData);

	RequestData->SubscriptionOwner = this;
	WebSocket->Send(RequestData->Body);

	return true;
}

bool UWebSocket::Unsubscribe(TSharedRef<FSubscriptionRequest> RequestData)
{
	if (!ensureAlways(WebSocket.IsValid()))
	{
		UE_LOG(LogWebSocket, Error, TEXT("[%s]<%d> WS Unsubscription failed: Invalid WebSocket."), *URL, RequestData->RequestID);
		RequestData->OnSubscriptionResult.Broadcast(RequestData, false, FText::FromString(TEXT("Unsubscription failed: Invalid WebSocket.")));
		return false;
	}

	
	if (!ensureAlways(!IsValid(RequestData->SubscriptionOwner)))
	{
		UE_LOG(LogWebSocket, Error, TEXT("[%s]<%d> WS Unsubscription request has already been sent."), *URL, RequestData->RequestID);
		RequestData->OnSubscriptionResult.Broadcast(RequestData, false, FText::FromString(TEXT("Unsubscription request has already been sent.")));
		return false;
	}
	
	if (!WebSocket->IsConnected())
	{
		UE_LOG(LogWebSocket, Error, TEXT("[%s]<%d> WS is not connected."), *URL, RequestData->RequestID);
		RequestData->OnSubscriptionResult.Broadcast(RequestData, false, FText::FromString(TEXT("Websocket is not connected.")));
		return false;
	}

	UE_LOG(LogWebSocket, Log, TEXT("[%s]<%d> WS Requesting Unsubscription."), *URL, RequestData->RequestID);
	RequestData->OnSubscriptionNotification.Clear();
	PendingUnsubscriptionConfirm.Add(RequestData->RequestID, RequestData);
	
	RequestData->SubscriptionOwner = this;
	WebSocket->Send(RequestData->Body);
	
	return true;
}

void UWebSocket::OnConnectionResultEvent(bool bSuccess, const FText& ResultText)
{
	OnConnectionResult.Broadcast(bSuccess, ResultText);
}

void UWebSocket::OnConnectionClosedEvent(bool bWasClean, const FText& ResultText)
{
	WebSocket->OnConnected().Clear();
	WebSocket->OnConnectionError().Clear();
	WebSocket->OnRawMessage().Clear();
	WebSocket->OnMessage().Clear();
	WebSocket->OnClosed().Clear();

	if (PendingSubscriptionConfirm.Num() > 0)
	{
		UE_LOG(LogWebSocket, Warning, TEXT("[%s] WS closed with pending Subscription."), *URL);
		TArray<TSharedRef<FSubscriptionRequest>> PendingSubscriptionRequests;
		PendingSubscriptionConfirm.GenerateValueArray(PendingSubscriptionRequests);
		for (const TSharedRef<FSubscriptionRequest>& SubscriptionRequest : PendingSubscriptionRequests)
		{
			SubscriptionRequest->OnSubscriptionResult.Broadcast(SubscriptionRequest, false, FText::FromString(TEXT("Websocket was closed.")));
		}
	}
	if (PendingUnsubscriptionConfirm.Num() > 0)
	{
		UE_LOG(LogWebSocket, Warning, TEXT("[%s] WS closed with pending Unsubscription."), *URL);
		TArray<TSharedRef<FSubscriptionRequest>> PendingUnsubscriptionRequests;
		PendingUnsubscriptionConfirm.GenerateValueArray(PendingUnsubscriptionRequests);
		for (const TSharedRef<FSubscriptionRequest>& UnsubscriptionRequest : PendingUnsubscriptionRequests)
		{
			UnsubscriptionRequest->OnSubscriptionResult.Broadcast(UnsubscriptionRequest, false, FText::FromString(TEXT("Websocket was closed.")));
		}
	}
	
	PendingSubscriptionConfirm.Empty();
	ActiveSubscriptions.Empty();
	PendingUnsubscriptionConfirm.Empty();
	
	OnConnectionClosed.Broadcast(bWasClean, ResultText);
}

void UWebSocket::OnMessageReceivedEvent(const FString& Message)
{
	OnMessageReceived.Broadcast(Message);
}