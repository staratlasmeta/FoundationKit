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

enum class LEDGERWALLET_API ELedgerOperationResult : uint8
{
	None,
	Error,
	Success,
	DeviceLocked,
	UserRejectedCancelled,
	AppNotInstalled,
	ApplicationNotRunning,
	AnotherApplicationRunning,
	AnotherOperationInProgress,
	OperationInterrupted,
	DeviceNotFound,
	InvalidSignerPubkey
};

class LEDGERWALLET_API FLedgerOperationResultUtils
{
public:
	static FText GetLedgerOperationResultText(ELedgerOperationResult OperationResult)
	{
		switch (OperationResult)
		{
			case ELedgerOperationResult::Error:
				return FText::FromString(TEXT("An error occurred."));
			case ELedgerOperationResult::Success:
				return FText::FromString(TEXT("OK"));
			case ELedgerOperationResult::DeviceLocked:
				return FText::FromString(TEXT("Device is locked."));
			case ELedgerOperationResult::UserRejectedCancelled:
				return FText::FromString(TEXT("Rejected by the user."));
			case ELedgerOperationResult::AppNotInstalled:
				return FText::FromString(TEXT("Solana App is not installed."));
			case ELedgerOperationResult::ApplicationNotRunning:
				return FText::FromString(TEXT("Open the Solana App."));
			case ELedgerOperationResult::AnotherApplicationRunning:
				return FText::FromString(TEXT("Another application is running."));
			case ELedgerOperationResult::AnotherOperationInProgress:
				return FText::FromString(TEXT("Another operation in progress."));
			case ELedgerOperationResult::OperationInterrupted:
				return FText::FromString(TEXT("Operation interrupted."));
			case ELedgerOperationResult::DeviceNotFound:
				return FText::FromString(TEXT("No Device detected."));
			case ELedgerOperationResult::InvalidSignerPubkey:
				return FText::FromString(TEXT("Make sure to connect the right device."));
			default:
				return FText::FromString(TEXT("An error occurred."));
		}
	}
};
