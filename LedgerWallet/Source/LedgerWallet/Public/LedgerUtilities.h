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
#include "DeviceInfo.h"

#include "LedgerDevice.h"
#include "LedgerOperationResult.h"

DECLARE_DELEGATE_TwoParams(FOnLedgerPublicKeyReceived, ELedgerOperationResult, FString)
DECLARE_DELEGATE_OneParam(FOnLedgerOpenAppResultReceived, ELedgerOperationResult)
DECLARE_DELEGATE_TwoParams(FOnLedgerSignResultReceived, ELedgerOperationResult, TArray<uint8> /*SignedTransaction*/)

class LEDGERWALLET_API ULedgerUtilities
{
public:
	
	static ELedgerOperationResult StatusToOperationResult(uint16& Status);
	
	static void GetAvailableLedgerDevicesInfo(TArray<FDeviceInfo>& DeviceInfos);
	static TSharedPtr<FLedgerDevice> ConnectLedger(const FString& DevicePath);
	static void DisconnectLedger(FLedgerDevice& LedgerDevice);
	static bool IsSolanaAppOpen(FLedgerDevice& LedgerDevice);
	static void OpenSolanaApp(FLedgerDevice& LedgerDevice, const FOnLedgerOpenAppResultReceived& OnLedgerOpenAppResultReceived);
	static void GetPublicKey(FLedgerDevice& LedgerDevice, uint8 DerivationPathSegments, uint8 AccountIndex, bool bWaitForUserConfirm, const FOnLedgerPublicKeyReceived& OnLedgerPublicKeyReceived);
	static FString GetPublicKey(FLedgerDevice& LedgerDevice, uint8 DerivationPathSegments, uint8 AccountIndex);
	static void SignTransaction(FLedgerDevice& LedgerDevice, uint8 DerivationPathSegments, uint8 AccountIndex, const TArray<uint8>& Transaction, const FOnLedgerSignResultReceived& OnLedgerSignResultReceived);
};
