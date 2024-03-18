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
#include "LedgerDevice.h"
#include "LedgerOperationResult.h"
#include "HAL/Runnable.h"

DECLARE_DELEGATE_OneParam(FOnConfirmPublicKeyOperationCompleted, FString)

class LEDGERWALLET_API FLedgerConfirmPublicKeyRunnable : public FRunnable
{
public:
	FLedgerConfirmPublicKeyRunnable(TSharedRef<FLedgerDevice> LedgerDevice, int32 SegmentsCount, int32 AccountIndex, bool bWaitForUserConfirm, FOnConfirmPublicKeyOperationCompleted OnConfirmPublicKeyOperationCompleted)
		: bRunning(true)
		, LedgerDevice(LedgerDevice)
		, SegmentsCount(SegmentsCount)
		, AccountIndex(AccountIndex)
		, bWaitForUserConfirm(bWaitForUserConfirm)
		, OnConfirmPublicKeyOperationCompleted(OnConfirmPublicKeyOperationCompleted)
	{
		RunnableThread = FRunnableThread::Create(this, TEXT("Async Ledger Confirm Public Key Thread"));
	}
	
	virtual ~FLedgerConfirmPublicKeyRunnable() override;

	
	virtual bool Init() override;
	virtual uint32 Run() override;
	virtual void Exit() override;
	virtual void Stop() override;
	
private:

	void SyncToGameThread(ELedgerOperationResult LedgerOperationResult, FString PublicKey);
	
	FRunnableThread* RunnableThread;
	FThreadSafeBool bRunning;
	TSharedRef<FLedgerDevice> LedgerDevice;
	int32 SegmentsCount;
	int32 AccountIndex;
	bool bWaitForUserConfirm =  true;
	bool bHasGameThreadTaskScheduled = false;

	FOnConfirmPublicKeyOperationCompleted OnConfirmPublicKeyOperationCompleted;
};
