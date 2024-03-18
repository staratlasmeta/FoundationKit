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
#include "LedgerConfirmPublicKeyRunnable.h"

#include "LedgerUtilities.h"

FLedgerConfirmPublicKeyRunnable::~FLedgerConfirmPublicKeyRunnable()
{
	if (RunnableThread)
	{
		RunnableThread->Kill();
		delete RunnableThread;
	}
}

bool FLedgerConfirmPublicKeyRunnable::Init()
{
	return true;
}

uint32 FLedgerConfirmPublicKeyRunnable::Run()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(FLedgerConfirmPublicKeyRunnable::Run)

	ULedgerUtilities::GetPublicKey(*LedgerDevice, SegmentsCount, AccountIndex, bWaitForUserConfirm, FOnLedgerPublicKeyReceived::CreateRaw(this, &FLedgerConfirmPublicKeyRunnable::SyncToGameThread));
	
	return 0;
}

void FLedgerConfirmPublicKeyRunnable::Exit()
{
}

void FLedgerConfirmPublicKeyRunnable::Stop()
{
	bRunning = false;
	LedgerDevice->bListenForData = false;
	SyncToGameThread(ELedgerOperationResult::OperationInterrupted, TEXT(""));
}

void FLedgerConfirmPublicKeyRunnable::SyncToGameThread(ELedgerOperationResult LedgerOperationResult, FString PublicKey)
{
	if (bHasGameThreadTaskScheduled) return;

	bHasGameThreadTaskScheduled = true;
	AsyncTask(ENamedThreads::GameThread, [OnConfirmPublicKeyOperationCompleted = OnConfirmPublicKeyOperationCompleted, PublicKey] () 
	{
		if (OnConfirmPublicKeyOperationCompleted.IsBound())
		{
			OnConfirmPublicKeyOperationCompleted.Execute(PublicKey);
		}
	});
}
