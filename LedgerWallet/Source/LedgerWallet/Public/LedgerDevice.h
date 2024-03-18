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

#include "ByteArray.h"

#include "ThirdParty/hidapi/hidapi.h"

constexpr size_t ledger_packet_size = 64;

class APDU;

DECLARE_DELEGATE_TwoParams(FOnLedgerResponseReceived, uint16_t /*ResultStatus*/, TArray<uint8> /*Result*/)

class LEDGERWALLET_API FLedgerDevice
{
public:
	
	FLedgerDevice();
	~FLedgerDevice();

	bool IsDeviceReady() const { return bDeviceReady; }
	bool Open(const char *path);
	void Close();

	void Exchange(const APDU& apdu, const FOnLedgerResponseReceived& OnLedgerResponseReceived, uint32 msTimeout = 0);
	TArray<uint8> InstantExchange(const APDU& apdu, uint16_t& Status, int msTimeout = -1);
	
	bool bListenForData = true;

private:
	
	int Read(ByteArray& outBuffer, int msTimeout = 0);
	int Write(const ByteArray& inBuffer);
	void StartListenReadBuffer(uint32 msTimeout);
	bool bIsListeningForData = false;

	FOnLedgerResponseReceived CachedOnLedgerResponseReceived;
	hid_device* HIDDevice = nullptr;
	bool bDeviceReady = false;
};
