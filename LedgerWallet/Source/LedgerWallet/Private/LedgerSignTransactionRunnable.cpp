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
#include "LedgerSignTransactionRunnable.h"

#include "LedgerUtilities.h"

FLedgerSignTransactionRunnable::~FLedgerSignTransactionRunnable()
{
	if (RunnableThread)
	{
		RunnableThread->Kill();
		delete RunnableThread;
	}
}

bool FLedgerSignTransactionRunnable::Init()
{
	return true;
}

uint32 FLedgerSignTransactionRunnable::Run()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(FLedgerSignTransactionRunnable::Run)

	ULedgerUtilities::GetPublicKey(*LedgerDevice, SegmentsCount, AccountIndex, false, FOnLedgerPublicKeyReceived::CreateRaw(this, &FLedgerSignTransactionRunnable::PubKeyReceivedEvent));
	
	return 0;
}

void FLedgerSignTransactionRunnable::Exit()
{
}

void FLedgerSignTransactionRunnable::Stop()
{
	bRunning = false;
	LedgerDevice->bListenForData = false;
	SyncToGameThread(ELedgerOperationResult::OperationInterrupted, {});
}

void FLedgerSignTransactionRunnable::SyncToGameThread(ELedgerOperationResult LedgerOperationResult, TArray<uint8> InSignedTransaction)
{
	if (bHasGameThreadTaskScheduled) return;

	bHasGameThreadTaskScheduled = true;
	
	AsyncTask(ENamedThreads::GameThread, [bIsThreadRunning = bRunning, OnOperationCompleted = OnSignTransactionOperationCompleted, OperationResult = LedgerOperationResult, PubKey = SignerPubKey, SignedTransaction = InSignedTransaction] () 
	{
		if (!bIsThreadRunning) return;
		
		if (ensureAlways(OnOperationCompleted.IsBound()))
		{
			OnOperationCompleted.Execute(PubKey, SignedTransaction, OperationResult == ELedgerOperationResult::Success, FLedgerOperationResultUtils::GetLedgerOperationResultText(OperationResult));
		};
	});
}

void FLedgerSignTransactionRunnable::PubKeyReceivedEvent(ELedgerOperationResult LedgerOperationResult, FString PubKey)
{
	const ELedgerOperationResult Result =
		LedgerOperationResult == ELedgerOperationResult::Success && PubKey != SignerPubKey
		? ELedgerOperationResult::InvalidSignerPubkey
		: LedgerOperationResult;

	if (Result == ELedgerOperationResult::Success)
	{
		ULedgerUtilities::SignTransaction(*LedgerDevice, SegmentsCount, AccountIndex, Transaction, FOnLedgerSignResultReceived::CreateRaw(this, &FLedgerSignTransactionRunnable::SyncToGameThread));
	}
	else
	{
		SyncToGameThread(Result, {});
	}
}
