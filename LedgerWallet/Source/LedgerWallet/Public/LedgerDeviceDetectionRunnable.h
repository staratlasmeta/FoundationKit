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
#include "HAL/Runnable.h"

class FLedgerDevice;

DECLARE_DELEGATE_OneParam(FOnDeviceChangeDetected, FDeviceInfo)

class LEDGERWALLET_API FLedgerDeviceDetectionRunnable : public FRunnable
{
public:
	FLedgerDeviceDetectionRunnable(FOnDeviceChangeDetected OnDeviceChangeDetected)
		: bRunning(true)
		, OnDeviceChangeDetected(OnDeviceChangeDetected)
		, CachedDeviceInfo{FDeviceInfo{}}
	{
		RunnableThread = FRunnableThread::Create(this, TEXT("Async Ledger Device Detection Thread"));
	}
	
	virtual ~FLedgerDeviceDetectionRunnable() override;

	
	virtual bool Init() override;
	virtual uint32 Run() override;
	virtual void Exit() override;
	virtual void Stop() override;
	
private:

	void SyncToGameThread(const FDeviceInfo& InDeviceInfo) const;
	
	FRunnableThread* RunnableThread;
	FThreadSafeBool bRunning;
	
	FOnDeviceChangeDetected OnDeviceChangeDetected;

	FDeviceInfo CachedDeviceInfo;
};
