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
#include "LedgerDeviceManager.h"

#include "LedgerDeviceDetectionRunnable.h"
#include "LedgerSignTransactionRunnable.h"
#include "LedgerUtilities.h"

DEFINE_LOG_CATEGORY_STATIC(LogLedgerDeviceManager, Log, All);

void ULedgerDeviceManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LedgerDeviceDetectionRunnable = MakeShared<FLedgerDeviceDetectionRunnable>(FOnDeviceChangeDetected::CreateUObject(this, &ULedgerDeviceManager::OnDeviceChangeDetectedEvent));
}

void ULedgerDeviceManager::Deinitialize()
{
	Super::Deinitialize();
	
	LedgerDeviceDetectionRunnable.Reset();
}

ULedgerDeviceManager& ULedgerDeviceManager::Get(const ULocalPlayer* LocalPlayer)
{
	return *LocalPlayer->GetGameInstance()->GetSubsystem<ULedgerDeviceManager>();
}

ULedgerDeviceManager& ULedgerDeviceManager::Get(const UWorld* World)
{
	return *World->GetGameInstance()->GetSubsystem<ULedgerDeviceManager>();
}

void ULedgerDeviceManager::OnDeviceChangeDetectedEvent(FDeviceInfo Device)
{
#if !UE_BUILD_SHIPPING
	if (Device.IsValid())
	{
		UE_LOG(LogLedgerDeviceManager, Log, TEXT("[%hs] Detected >> %s %s | %s"), __FUNCTION__, *Device.ManufacturerName, *Device.ProductName, *Device.Path);
	}
	else
	{
		UE_LOG(LogLedgerDeviceManager, Log, TEXT("[%hs] Disconnected >> %s %s | %s"), __FUNCTION__, *CurrentDeviceInfo.ManufacturerName, *CurrentDeviceInfo.ProductName, *CurrentDeviceInfo.Path);
	}
#endif

	CurrentDeviceInfo = Device;
	
	if (CurrentDeviceInfo.IsValid()) // new device connected or changed
	{
		OnLedgerDeviceChangeDetected.Broadcast(CurrentDeviceInfo);
	}
	else
	{
		// device disconnected or failed to connect
		ResetCurrentDevice();
	}
}

void ULedgerDeviceManager::ResetCurrentDevice()
{
	CurrentDeviceInfo = FDeviceInfo{};
	if (OnLedgerAccountSigned.IsBound())
	{
		OnLedgerAccountSigned.Execute(TEXT(""), {}, false, FText::FromString(TEXT("Ledger device disconnected.")));
		OnLedgerAccountSigned.Unbind();
	}
	if (SignTransactionRunnable.IsValid())
	{
		SignTransactionRunnable->Stop();
		SignTransactionRunnable.Reset();
	}
	
	OnLedgerDeviceChangeDetected.Broadcast(CurrentDeviceInfo);
}

void ULedgerDeviceManager::SignTransactionAsync(const FString& SignerPubKey, int32 DerivationPathSegments, int32 AccountIndex, const TArray<uint8>& Transaction, const FOnLedgerAccountSigned& InOnLedgerAccountSigned)
{
	if (SignTransactionRunnable.IsValid())
	{
		InOnLedgerAccountSigned.ExecuteIfBound(SignerPubKey, {}, false, FText::FromString(TEXT("Can't sign while device has pending requests.")));
		return;
	}

	TSharedPtr<FLedgerDevice> LedgerDevice;
	if (!GetCurrentLedgerDevice(LedgerDevice))
	{
		InOnLedgerAccountSigned.ExecuteIfBound(SignerPubKey, {}, false, FText::FromString(TEXT("Failed to connect to Ledger device.")));
		return;
	}

	OnLedgerAccountSigned = InOnLedgerAccountSigned;
	SignTransactionRunnable = MakeShared<FLedgerSignTransactionRunnable>(LedgerDevice.ToSharedRef(), SignerPubKey, DerivationPathSegments, AccountIndex, Transaction
		, FOnLedgerAccountSigned::CreateUObject(this, &ThisClass::OnSignTransactionOperationCompletedEvent)
	);
}

void ULedgerDeviceManager::OnSignTransactionOperationCompletedEvent(const FString& SignerPubKey, const TArray<uint8>& Signature, bool bSuccess, const FText& ResultText)
{
	if (OnLedgerAccountSigned.IsBound())
	{
		OnLedgerAccountSigned.Execute(SignerPubKey, Signature, bSuccess, ResultText);
	}
	SignTransactionRunnable.Reset();
}

bool ULedgerDeviceManager::GetCurrentLedgerDeviceInfo(FDeviceInfo& DeviceInfo) const
{
	DeviceInfo = CurrentDeviceInfo;
	return DeviceInfo.IsValid();
}

bool ULedgerDeviceManager::GetCurrentLedgerDevice(OUT TSharedPtr<FLedgerDevice>& LedgerDevice) const
{
	if (!CurrentDeviceInfo.IsValid())
	{
		LedgerDevice = nullptr;
		return false;
	}

	LedgerDevice = ULedgerUtilities::ConnectLedger(CurrentDeviceInfo.Path);
	return LedgerDevice.IsValid() && LedgerDevice->IsDeviceReady();
}

