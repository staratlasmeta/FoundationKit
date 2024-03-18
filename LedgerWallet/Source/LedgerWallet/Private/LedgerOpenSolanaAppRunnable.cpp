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
#include "LedgerOpenSolanaAppRunnable.h"

#include "LedgerUtilities.h"

FLedgerOpenSolanaAppRunnable::~FLedgerOpenSolanaAppRunnable()
{
	if (RunnableThread)
	{
		RunnableThread->Kill();
		delete RunnableThread;
	}
}

bool FLedgerOpenSolanaAppRunnable::Init()
{
	return true;
}

uint32 FLedgerOpenSolanaAppRunnable::Run()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(FLedgerOpenSolanaAppRunnable::Run)

	ULedgerUtilities::OpenSolanaApp(*LedgerDevice, FOnLedgerOpenAppResultReceived::CreateRaw(this, &FLedgerOpenSolanaAppRunnable::SyncToGameThread));
	
	return 0;
}

void FLedgerOpenSolanaAppRunnable::Exit()
{
}

void FLedgerOpenSolanaAppRunnable::Stop()
{
	bRunning = false;
	LedgerDevice->bListenForData = false;
	SyncToGameThread(ELedgerOperationResult::OperationInterrupted);
}

void FLedgerOpenSolanaAppRunnable::SyncToGameThread(ELedgerOperationResult LedgerOperationResult)
{
	if (bHasGameThreadTaskScheduled) return;

	bHasGameThreadTaskScheduled = true;
	
	AsyncTask(ENamedThreads::GameThread, [OnOperationCompleted = OnOpenSolanaAppOperationCompleted, OperationResult = LedgerOperationResult] () 
	{
		if (OnOperationCompleted.IsBound()) OnOperationCompleted.Execute(OperationResult);
	});
}
