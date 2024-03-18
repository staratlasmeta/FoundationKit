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
#include "LedgerDeviceDetectionRunnable.h"

#include "LedgerUtilities.h"

FLedgerDeviceDetectionRunnable::~FLedgerDeviceDetectionRunnable()
{
	if (RunnableThread)
	{
		RunnableThread->Kill();
		delete RunnableThread;
	}
}

bool FLedgerDeviceDetectionRunnable::Init()
{
	return true;
}

uint32 FLedgerDeviceDetectionRunnable::Run()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(FLedgerDeviceDetectionRunnable::Run)

	while (bRunning)
	{
		TArray<FDeviceInfo> AvailableDevices;
		ULedgerUtilities::GetAvailableLedgerDevicesInfo(AvailableDevices);

		if (CachedDeviceInfo.IsValid())
		{
			if (AvailableDevices.Num() > 0)
			{
				const FDeviceInfo& FirstDeviceInfo = AvailableDevices[0];
				
				if (CachedDeviceInfo != FirstDeviceInfo)  // device changed
				{
					CachedDeviceInfo = FirstDeviceInfo;
					SyncToGameThread(CachedDeviceInfo);
				}
			}
			else // device disconnected
			{
				CachedDeviceInfo = FDeviceInfo{};
				SyncToGameThread(CachedDeviceInfo);
			}
		}
		else if (AvailableDevices.Num() > 0) // device connected
		{
			CachedDeviceInfo = AvailableDevices[0];
			SyncToGameThread(CachedDeviceInfo);
		}
		
		FPlatformProcess::Sleep(0.1f);
	}

	return 0;
}

void FLedgerDeviceDetectionRunnable::Exit()
{
}

void FLedgerDeviceDetectionRunnable::Stop()
{
	bRunning = false;
}

void FLedgerDeviceDetectionRunnable::SyncToGameThread(const FDeviceInfo& InDeviceInfo) const
{
	AsyncTask(ENamedThreads::GameThread, [DeviceInfo = InDeviceInfo, OnDeviceChangeDetected = OnDeviceChangeDetected] () 
	{
		if (OnDeviceChangeDetected.IsBound()) OnDeviceChangeDetected.Execute(DeviceInfo);
	});
}
