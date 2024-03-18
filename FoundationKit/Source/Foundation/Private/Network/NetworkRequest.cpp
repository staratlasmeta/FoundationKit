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
#include "Network/NetworkRequest.h"

#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"

DECLARE_LOG_CATEGORY_CLASS(LogSolanaNetworkRequest, Log, All);

uint32 FRequestData::LastID = 0;

void FRequestData::SendRequest()
{
	HttpRequest = FHttpModule::Get().CreateRequest();
	HttpRequest->SetURL(URL);
	HttpRequest->SetVerb(Verb);
	HttpRequest->SetHeader(TEXT("Content-Type"), ContentType);
	HttpRequest->SetContentAsString(Body);
	
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FRequestData::OnResponse);
	HttpRequest->ProcessRequest();
}

void FRequestData::CancelRequest()
{
	if  (HttpRequest.IsValid())
	{
		HttpRequest->CancelRequest();
	}
	
	Callback.Clear();
}

void FSolanaNetworkRequest::OnResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TEXT("FSolanaNetworkRequest::OnResponse"));

	TSharedPtr<FJsonObject> ParsedJSON;
	FString CallbackMessage = TEXT("OK");

	if(!bSuccess)
	{
		FText Reason;
		if(!Response.IsValid())
		{
			Reason = NSLOCTEXT("SolanaPlugin", "FSolanaNetworkRequest_NoConnection", "Response is not valid.");
		}
		else
		{
			const int32 ResponseCode = Response->GetResponseCode();
			if (ResponseCode == EHttpResponseCodes::Unknown)
			{
				Reason = NSLOCTEXT("SolanaPlugin", "FSolanaNetworkRequest_NoConnection", "Check your internet connection.");
			}
			else
			{
				Reason = GetDescription(StaticCast<EHttpResponseCodes::Type>(ResponseCode));
			}
		}
		CallbackMessage = FText::Format(NSLOCTEXT("SolanaPlugin", "FSolanaNetworkRequest_RequestFailed", "Request failed: {0}"), Reason).ToString();
	}
	else
	{
		const FString ResponseContent = Response->GetContentAsString();
		//UE_LOG(LogSolanaNetworkRequest, Log, TEXT("%s"), *ResponseContent)
		
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<>::Create(ResponseContent);
		if (!FJsonSerializer::Deserialize(Reader, ParsedJSON))
		{
			bSuccess = false;
			CallbackMessage = TEXT("Failed to Parse Response");
		}
		else
		{
			const TSharedPtr<FJsonObject>* ErrorObject;
			if(ParsedJSON->TryGetObjectField("error", ErrorObject))
			{
				const TSharedPtr<FJsonObject> error = ParsedJSON->GetObjectField("error");
				bSuccess = false;
				CallbackMessage = error->GetStringField("message");
			}
		}
	}

	const TSharedRef<FRequestData> SharedRef = SharedThis<FRequestData>(this);
	if (!ParsedJSON.IsValid()) ParsedJSON = MakeShareable(new FJsonObject);
	Callback.Broadcast(*ParsedJSON, SharedRef, bSuccess, FText::FromString(CallbackMessage));
	OnRequestCompleted.Broadcast(SharedRef, bSuccess, FText::FromString(CallbackMessage));
}