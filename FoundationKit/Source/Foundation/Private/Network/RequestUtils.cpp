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
*/
#include "Network/RequestUtils.h"

#include "JsonObjectConverter.h"
#include "Network/NetworkRequest.h"
#include "Misc/MessageDialog.h"
#include "SolanaUtils/Utils/Types.h"

TSharedRef<FRequestData> FRequestUtils::RequestAccountInfo(const FString& pubKey)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));

	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"getAccountInfo","params":["%s",{"encoding": "base58"}]})")
		, request->RequestID
		, *pubKey
	);

	return request;
}

FAccountInfoJson FRequestUtils::ParseAccountInfoResponse(const FJsonObject& data)
{
	FAccountInfoJson jsonData;
	if(const TSharedPtr<FJsonObject> result = data.GetObjectField("result"))
	{
		const TSharedPtr<FJsonObject>* JsonObjectPtr;
		if (result->TryGetObjectField("value", JsonObjectPtr))
		{
			if (ensureAlways(JsonObjectPtr->IsValid()))
			{
				FJsonObjectConverter::JsonObjectToUStruct(JsonObjectPtr->ToSharedRef(), &jsonData);
			}
		}
	}
	return jsonData;
}

TSharedRef<FRequestData> FRequestUtils::RequestAccountBalance(const FString& pubKey)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"getBalance","params":["%s",{"commitment": "processed"}]})")
		, request->RequestID
		, *pubKey
	);
	
	return request;
}


double FRequestUtils::ParseAccountBalanceResponse(const FJsonObject& data)
{
	FBalanceResultJson jsonData;
	if(TSharedPtr<FJsonObject> result = data.GetObjectField("result"))
	{
		FJsonObjectConverter::JsonObjectToUStruct(result.ToSharedRef(), &jsonData);
		return jsonData.value;
	}
	return -1;
}

TSharedRef<FRequestData> FRequestUtils::RequestTokenAccount(const FString& pubKey, const FString& mint)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	request->Body = FString::Printf(
	TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"getTokenAccountsByOwner","params":["%s",{"mint": "%s"},{"encoding": "base64"}]})")
		, request->RequestID
		, *pubKey
		, *mint
	);
	
	return request;
}

TSharedRef<FRequestData> FRequestUtils::RequestAllTokenAccounts(const FString& pubKey, const FString& programID)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"getTokenAccountsByOwner","params":["%s",{"programId": "%s"},{"encoding": "jsonParsed"}]})")
		, request->RequestID
		, *pubKey
		, *programID
	);
	
	return request;
}

FTokenAccountArrayJson FRequestUtils::ParseAllTokenAccountsResponse(const FJsonObject& data)
{
	FTokenAccountArrayJson jsonData;
	if(const TSharedPtr<FJsonObject> result = data.GetObjectField("result"))
	{
		FJsonObjectConverter::JsonObjectToUStruct(result.ToSharedRef(), &jsonData);
	}
	return jsonData;
}

TSharedRef<FRequestData> FRequestUtils::RequestProgramAccounts(const FString& programID, const uint32& size, const uint32& memcmp_offset, const FString& memcmp_bytes)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"getProgramAccounts","params":["%s",{"encoding":"base64", "commitment": "processed", "filters":[{"dataSize":%d},{"memcmp":{"offset":%d,"bytes":"%s"}}]}]})")
		, request->RequestID
		, *programID
		, size
		, memcmp_offset
		, *memcmp_bytes
	);
		
	return request;
}

TMap<FString, FProgramAccountJson> FRequestUtils::ParseProgramAccountsResponse(const FJsonObject& data)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TEXT("FRequestUtils::ParseProgramAccountsResponse"));

	TMap<FString, FProgramAccountJson> list;
	TArray<TSharedPtr<FJsonValue>> dataArray = data.GetArrayField("result");
	for(const TSharedPtr<FJsonValue> entry:  dataArray )
	{
		const TSharedPtr<FJsonObject> entryObject = entry->AsObject();
		if( TSharedPtr<FJsonObject> account = entryObject->GetObjectField("account") )
		{
			FProgramAccountJson accountData;
			FJsonObjectConverter::JsonObjectToUStruct( account.ToSharedRef() , &accountData);
			const FString pubKey = entryObject->GetStringField("pubkey");
			list.Add(pubKey, accountData);
		}
	}
	
	return list;
}

TSharedRef<FRequestData> FRequestUtils::RequestMultipleParsedAccounts(const TArray<FString>& pubKey)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	FString list;
	for( FString key: pubKey )
	{
		list.Append(FString::Printf(TEXT(R"("%s")"),*key));

		if(key != pubKey.Last())
		{
			list.Append(",");
		}
	}
		
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method": "getMultipleAccounts","params":[[%s],{"encoding": "jsonParsed"}]})")
		, request->RequestID
		, *list
	);
	
	return request;
}

TSharedRef<FRequestData> FRequestUtils::RequestMultipleAccounts(const TArray<FString>& pubKey)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	FString list;
	for( FString key: pubKey )
	{
		list.Append(FString::Printf(TEXT(R"("%s")"),*key));

		if(key != pubKey.Last())
		{
			list.Append(",");
		}
	}
		
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method": "getMultipleAccounts","params":[[%s],{"dataSlice":{"offset":0,"length":0}}]})")
		, request->RequestID
		, *list
	);
	
	return request;
}

TArray<FAccountInfoJson> FRequestUtils::ParseMultipleAccountsResponse(const FJsonObject& data)
{
	TArray<FAccountInfoJson> jsonData;
	if(TSharedPtr<FJsonObject> result = data.GetObjectField("result"))
	{
		const TArray<TSharedPtr<FJsonValue>>& value = result->GetArrayField("value");
		for (const TSharedPtr<FJsonValue>& Entry : value)
		{
			FAccountInfoJson AccountInfoJson;
			
			const TSharedPtr<FJsonObject>* InnerJsonObjectPtr;
			if (Entry.IsValid() && Entry->TryGetObject(InnerJsonObjectPtr))
			{
				FJsonObjectConverter::JsonObjectToUStruct(InnerJsonObjectPtr->ToSharedRef(), &AccountInfoJson);
			}
			
			jsonData.Add(AccountInfoJson);
		}
	}
	return jsonData;
}

TSharedRef<FRequestData> FRequestUtils::SendTransaction(const FString& transaction)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"sendTransaction","params":["%s",{"preflightCommitment": "processed", "encoding": "base64"}]})")
		, request->RequestID
		, *transaction
	);
	
	return request;
}

FString FRequestUtils::ParseTransactionResponse(const FJsonObject& data)
{
	return data.GetStringField("result");
}

TSharedRef<FRequestData> FRequestUtils::RequestBlockHash()
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	request->Body = FString::Printf(
	TEXT(R"({"id":%d,"jsonrpc":"2.0","method":"getLatestBlockhash","params":[{"commitment":"processed"}]})")
		, request->RequestID
	);
	
	return request;
}

FString FRequestUtils::ParseBlockHashResponse(const FJsonObject& data)
{
	FString hash;
	if(TSharedPtr<FJsonObject> result = data.GetObjectField("result"))
	{
		const TSharedPtr<FJsonObject> value = result->GetObjectField("value");
		hash = value->GetStringField("blockhash");
	}
	return hash;
}

TSharedRef<FRequestData> FRequestUtils::GetTransactionFeeAmount(const FString& transaction)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d,"method":"getFeeForMessage", "params":[%s,{"commitment":"processed"}]})")
		, request->RequestID
		, *transaction
	);
	
	return request;
}

uint64 FRequestUtils::ParseTransactionFeeAmountResponse(const FJsonObject& data)
{
	uint64 fee = 0;
	if(TSharedPtr<FJsonObject> result = data.GetObjectField("result"))
	{
		const TSharedPtr<FJsonObject> value = result->GetObjectField("value");
		fee = static_cast<uint64>(value->GetNumberField("value"));
	}
	return fee;
}

TSharedRef<FRequestData> FRequestUtils::RequestAirDrop(const FString& pubKey)
{
	TSharedRef<FRequestData> request = MakeShareable(new FSolanaNetworkRequest(TEXT("POST")));
	
	request->Body = FString::Printf(
		TEXT(R"({"jsonrpc":"2.0","id":%d, "method":"requestAirdrop", "params":["%s", 1000000000]})")
		, request->RequestID
		, *pubKey
	);
	
	return request;
}

void FRequestUtils::DisplayError(const FString& error)
{
	FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(error), FText::FromString("Error"));
}

void FRequestUtils::DisplayInfo(const FString& info)
{
	FMessageDialog::Open(EAppMsgType::Ok, FText::FromString(info), FText::FromString("Info"));
}
