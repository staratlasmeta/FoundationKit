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

DECLARE_DELEGATE_FourParams(FOnLedgerAccountSigned, const FString& /*SignerPubKey*/, const TArray<uint8>& /*SignedTransaction*/, bool /*bSuccess*/, const FText& /*ResultText*/);

class LEDGERWALLET_API FLedgerSignTransactionRunnable : public FRunnable
{
public:
	
	FLedgerSignTransactionRunnable(TSharedRef<FLedgerDevice> LedgerDevice, const FString& SignerPubKey, int32 SegmentsCount, int32 AccountIndex, const TArray<uint8>& Transaction, FOnLedgerAccountSigned OnOperationCompleted)
	: bRunning(true)
	, LedgerDevice(LedgerDevice)
	, SignerPubKey(SignerPubKey)
	, SegmentsCount(SegmentsCount)
	, AccountIndex(AccountIndex)
	, Transaction(Transaction)
	, OnSignTransactionOperationCompleted(OnOperationCompleted)
	{
		RunnableThread = FRunnableThread::Create(this, TEXT("Async Ledger Sign Transaction Thread"));
	}
	
	virtual ~FLedgerSignTransactionRunnable() override;
	
	virtual bool Init() override;
	virtual uint32 Run() override;
	virtual void Exit() override;
	virtual void Stop() override;
	
private:

	void SyncToGameThread(ELedgerOperationResult LedgerOperationResult, TArray<uint8> InSignedTransaction);
	void PubKeyReceivedEvent(ELedgerOperationResult LedgerOperationResult, FString PubKey);
	
	FRunnableThread* RunnableThread;
	FThreadSafeBool bRunning;
	bool bHasGameThreadTaskScheduled = false;
	
	TSharedRef<FLedgerDevice> LedgerDevice;
	FString SignerPubKey;
	int32 SegmentsCount;
	int32 AccountIndex;
	TArray<uint8> Transaction;
	FOnLedgerAccountSigned OnSignTransactionOperationCompleted;
};
