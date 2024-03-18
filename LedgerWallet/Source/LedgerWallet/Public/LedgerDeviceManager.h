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

#include "DeviceInfo.h"

#include "Subsystems/GameInstanceSubsystem.h"
#include "LedgerDeviceManager.generated.h"

class FLedgerDeviceDetectionRunnable;
class FLedgerSignTransactionRunnable;
class FLedgerDevice;

DECLARE_DELEGATE_FourParams(FOnLedgerAccountSigned, const FString& /*SignerPubKey*/, const TArray<uint8>& /*SignedTransaction*/, bool /*bSuccess*/, const FText& /*ResultText*/);

UCLASS()
class LEDGERWALLET_API ULedgerDeviceManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

public:
	
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnLedgerDeviceChangeDetected, const FDeviceInfo&)
	FOnLedgerDeviceChangeDetected OnLedgerDeviceChangeDetected;

	static ULedgerDeviceManager& Get(const ULocalPlayer* LocalPlayer);
	static ULedgerDeviceManager& Get(const UWorld* World);

	void SignTransactionAsync(const FString& SignerPubKey, int32 DerivationPathSegments, int32 AccountIndex, const TArray<uint8>& Transaction, const FOnLedgerAccountSigned& InOnLedgerAccountSigned);
	void OnSignTransactionOperationCompletedEvent(const FString& SignerPubKey, const TArray<uint8>& Signature, bool bSuccess, const FText& ResultText);

	bool GetCurrentLedgerDeviceInfo(OUT FDeviceInfo& DeviceInfo) const;
	bool GetCurrentLedgerDevice(OUT TSharedPtr<FLedgerDevice>& LedgerDevice) const;
	
private:
	
	void ResetCurrentDevice();
	void OnDeviceChangeDetectedEvent(FDeviceInfo Device);
	
	FOnLedgerAccountSigned OnLedgerAccountSigned;

	TSharedPtr<FLedgerSignTransactionRunnable> SignTransactionRunnable;
	TSharedPtr<FLedgerDeviceDetectionRunnable> LedgerDeviceDetectionRunnable;

	FDeviceInfo CurrentDeviceInfo;
};
