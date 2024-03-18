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
#include "LedgerUtilities.h"

#include "ThirdParty/hidapi/hidapi.h"

#include "APDU.h"
#include "Base58Encoding.h"
#include "ByteArray.h"
#include "DeviceInfo.h"

#define LEDGER_VID 0x2c97

constexpr uint32 HardenedBit = 1 << 31;

constexpr uint16 CODE_SUCCESS = 0x9000;
constexpr uint16 CODE_ERROR = 0x0000;
constexpr uint16 CODE_TIMEOUT = 0x0002;
constexpr uint16 CODE_READ_BUFFER_CLOSED = 0x0003;
constexpr uint16 CODE_DEVICE_LOCKED = 0x5515;
constexpr uint16 CODE_INCORRECT_LENGTH = 0x6700;
constexpr uint16 CODE_USER_REJECTED = 0x6985;
constexpr uint16 CODE_USER_CANCELLED = 0x6982;
constexpr uint16 CODE_USER_CANCELLED2 = 0x5501;
constexpr uint16 CODE_APPLICATION_NOTPRESENT = 0x6807;
constexpr uint16 CODE_APPLICATION_NOTRUNNING = 0x6d02;
constexpr uint16 CODE_ANOTHER_APPLICATION_RUNNINGv1 = 0x6d00;
constexpr uint16 CODE_ANOTHER_APPLICATION_RUNNINGv2 = 0x6e00;
constexpr uint16 CODE_INVALID_DATA = 0x6a80;
constexpr uint16 CODE_INCORRECT_PARAMS = 0x6b00;

constexpr uint8 P2_EXTEND = 0x01;
constexpr uint8 P2_MORE = 0x02;
constexpr uint8 MAX_PAYLOAD = 0xff;
constexpr uint16 MAX_OFFCHAIN_MSG_LEN = 0x04bc;

ELedgerOperationResult ULedgerUtilities::StatusToOperationResult(uint16& Status)
{
	switch (Status)
	{
	case CODE_SUCCESS:
		return ELedgerOperationResult::Success;
	case CODE_DEVICE_LOCKED:
		return ELedgerOperationResult::DeviceLocked;
	case CODE_TIMEOUT:
		return ELedgerOperationResult::AnotherOperationInProgress;
	case CODE_READ_BUFFER_CLOSED:
		return ELedgerOperationResult::OperationInterrupted;
	case CODE_APPLICATION_NOTRUNNING:
		return ELedgerOperationResult::ApplicationNotRunning;
	case CODE_ANOTHER_APPLICATION_RUNNINGv1:
	case CODE_ANOTHER_APPLICATION_RUNNINGv2:
		return ELedgerOperationResult::AnotherApplicationRunning;
	case CODE_APPLICATION_NOTPRESENT:
		return ELedgerOperationResult::AppNotInstalled;
	case CODE_USER_REJECTED:
	case CODE_USER_CANCELLED:
	case CODE_USER_CANCELLED2:
		return ELedgerOperationResult::UserRejectedCancelled;
	case CODE_ERROR:
	case CODE_INCORRECT_PARAMS:
	case CODE_INVALID_DATA:
	case CODE_INCORRECT_LENGTH:
		return ELedgerOperationResult::Error;
	default:
		return ELedgerOperationResult::Error;
	}
}

void ULedgerUtilities::GetAvailableLedgerDevicesInfo(TArray<FDeviceInfo>& DeviceInfos)
{
	DeviceInfos.Empty();
	
	hid_device_info* devs = hid_enumerate(LEDGER_VID, 0);
	hid_device_info* curr_dev = devs;
	
	while (curr_dev)
	{
		FDeviceInfo LedgerDeviceInfo{curr_dev};
		DeviceInfos.Emplace(LedgerDeviceInfo);
		curr_dev = curr_dev->next;
	}

	hid_free_enumeration(devs);
}

TSharedPtr<FLedgerDevice> ULedgerUtilities::ConnectLedger(const FString& DevicePath)
{
	TSharedPtr<FLedgerDevice> LedgerDevice = MakeShareable(new FLedgerDevice());
	ensureAlways(LedgerDevice->Open(TCHAR_TO_ANSI(*DevicePath)));
	return LedgerDevice;
}

void ULedgerUtilities::DisconnectLedger(FLedgerDevice& LedgerDevice)
{
	LedgerDevice.Close();
}

bool ULedgerUtilities::IsSolanaAppOpen(FLedgerDevice& LedgerDevice)
{
	ByteArray data;
	const APDU dataApdu(0xb0, 0x01, 0x00, 0x00, data);

	uint16_t Status;
	TArray<uint8> Result = LedgerDevice.InstantExchange(dataApdu, Status, 1000);
	
	const FString SolanaString = TEXT("Solana");

	if (Status != CODE_SUCCESS || Result.Num() < SolanaString.Len())
	{
		return false;
	}
	
	const uint8 Format = Result[0];
	if (Format != 1)
	{
		return false;
	}

	auto BytesToString = [](const uint8* In, int32 Count)
	{
		FString Result;
		Result.Empty(Count);

		while (Count)
		{
			const int16 Value = *In;
			Result += TCHAR(Value);

			++In;
			Count--;
		}
		
		return Result;
	};
	
	const uint8 NameLength = Result[1];
	const FString ResultString = BytesToString(Result.GetData(), Result.Num());
	const FString AppName = ResultString.Mid(2, NameLength);
	return AppName.Compare(TEXT("Solana"), ESearchCase::IgnoreCase) == 0;
}

void ULedgerUtilities::OpenSolanaApp(FLedgerDevice& LedgerDevice, const FOnLedgerOpenAppResultReceived& OnLedgerOpenAppResultReceived)
{
	const std::string SolanaApp = "Solana";
	std::vector<uint8> data(SolanaApp.begin(), SolanaApp.end());

	const auto OnLedgerResponseReceived = FOnLedgerResponseReceived::CreateLambda([OnLedgerOpenAppResultReceived](uint16_t Status, TArray<uint8> Result)
	{
		OnLedgerOpenAppResultReceived.ExecuteIfBound(StatusToOperationResult(Status));
	});
	
	// APDU public key
	const APDU dataApdu(0xe0, 0xd8, 0x00, 0x00, data);
	LedgerDevice.Exchange(dataApdu, OnLedgerResponseReceived);

}

void ULedgerUtilities::GetPublicKey(FLedgerDevice& LedgerDevice, uint8 DerivationPathSegments, uint8 AccountIndex, bool bWaitForUserConfirm, const FOnLedgerPublicKeyReceived& OnLedgerPublicKeyReceived)
{
	ensureAlways(DerivationPathSegments >= 2 && DerivationPathSegments <= 4);
	DerivationPathSegments = FMath::Clamp(DerivationPathSegments, 2 ,4);
	
	ByteArray data;
	data.PushBack(DerivationPathSegments); // length
	data.PushBack(0x2c | HardenedBit);
	data.PushBack(0x1f5 | HardenedBit);

	if (DerivationPathSegments > 2)
	{
		data.PushBack(AccountIndex | HardenedBit);
		
		if (DerivationPathSegments == 4)
		{
			data.PushBack(0x0 | HardenedBit);
		}
	}

	const auto OnLedgerResponseReceived = FOnLedgerResponseReceived::CreateLambda([OnLedgerPublicKeyReceived](uint16_t Status, TArray<uint8> Result)
	{
		const FString PubKey = Status == CODE_SUCCESS ? FBase58Encoding::EncodeBase58Fast(Result) : FString(TEXT(""));
		OnLedgerPublicKeyReceived.ExecuteIfBound(StatusToOperationResult(Status), PubKey);
	});
	
	// APDU public key
	const APDU dataApdu(0xe0, 0x05, bWaitForUserConfirm ? 0x01 : 0x00, 0x00, data);
	const uint32 Timeout = bWaitForUserConfirm ? 0 : 1*1000;
	LedgerDevice.Exchange(dataApdu, OnLedgerResponseReceived, Timeout);
}

FString ULedgerUtilities::GetPublicKey(FLedgerDevice& LedgerDevice, uint8 DerivationPathSegments, uint8 AccountIndex)
{
	ensureAlways(DerivationPathSegments >= 2 && DerivationPathSegments <= 4);
	DerivationPathSegments = FMath::Clamp(DerivationPathSegments, 2 ,4);
	
	ByteArray data;
	data.PushBack(DerivationPathSegments); // length
	data.PushBack(0x2c | HardenedBit);
	data.PushBack(0x1f5 | HardenedBit);

	if (DerivationPathSegments > 2)
	{
		data.PushBack(AccountIndex | HardenedBit);
		
		if (DerivationPathSegments == 4)
		{
			data.PushBack(0x0 | HardenedBit);
		}
	}
  
	// APDU public key
	const APDU dataApdu(0xe0, 0x05, 0x00, 0x00, data);
	uint16_t Status;
	const TArray<uint8> Result = LedgerDevice.InstantExchange(dataApdu, Status, 1000);

	return Status == CODE_SUCCESS ? FBase58Encoding::EncodeBase58Fast(Result) : FString(TEXT(""));
	
}

void ULedgerUtilities::SignTransaction(FLedgerDevice& LedgerDevice, uint8 DerivationPathSegments, uint8 AccountIndex, const TArray<uint8>& Transaction, const FOnLedgerSignResultReceived& OnLedgerSignResultReceived)
{
	ensureAlways(DerivationPathSegments >= 2 && DerivationPathSegments <= 4);
	DerivationPathSegments = FMath::Clamp(DerivationPathSegments, 2 ,4);
	
	ByteArray data;
	data.PushBack(static_cast<uint8>(1)); // Number of signers
	data.PushBack(DerivationPathSegments); // length
	data.PushBack(0x2c | HardenedBit);
	data.PushBack(0x1f5 | HardenedBit);
	
	if (DerivationPathSegments > 2)
	{
		data.PushBack(AccountIndex | HardenedBit);
		
		if (DerivationPathSegments == 4)
		{
			data.PushBack(0x0 | HardenedBit);
		}
	}

	data.PushBack(const_cast<uint8*>(Transaction.GetData()), Transaction.Num());
  
	// APDU sign transaction
	uint8 p2 = 0;
	uint16 payload_offset = 0;
	
	if (data.Size() > MAX_PAYLOAD)
	{
		while (data.Size() - payload_offset > MAX_PAYLOAD)
		{
			ByteArray data_chunk;
			data_chunk.PushBack(data.Get().data()+payload_offset,MAX_PAYLOAD);
			payload_offset += MAX_PAYLOAD;
			
			const APDU dataApdu(0xe0, 0x06, 0x01, p2 | P2_MORE, data_chunk);

			uint16_t Status;
			TArray<uint8> Result = LedgerDevice.InstantExchange(dataApdu, Status, 1000);
			
			if (Status != CODE_SUCCESS)
			{
				OnLedgerSignResultReceived.ExecuteIfBound(StatusToOperationResult(Status), {});
				return;
			}
			
			p2 |= P2_EXTEND;
		}
	}

	ByteArray data_chunk;
	data_chunk.PushBack(data.Get().data()+payload_offset, (data.Size()-payload_offset));
	
	const auto OnLedgerResponseReceived = FOnLedgerResponseReceived::CreateLambda([OnLedgerSignResultReceived](uint16_t Status, TArray<uint8> Result)
	{
		OnLedgerSignResultReceived.ExecuteIfBound(StatusToOperationResult(Status), Result);
	});
	
	const APDU dataApdu(0xe0, 0x06, 0x01, p2, data_chunk);
	LedgerDevice.Exchange(dataApdu, OnLedgerResponseReceived);
}
