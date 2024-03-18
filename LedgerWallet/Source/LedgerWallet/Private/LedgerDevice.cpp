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
#include "LedgerDevice.h"

#include "APDU.h"
#include <chrono>   // get tick

#define LEDGER_VID 0x2c97
#define LEDGER_USAGE_PAGE 0xffa0

FLedgerDevice::FLedgerDevice()
{
}

FLedgerDevice::~FLedgerDevice()
{
	Close();
}

bool FLedgerDevice::Open(const char* path)
{
	HIDDevice = hid_open_path(path);
	bDeviceReady = !!HIDDevice;
	
	return bDeviceReady;
}

void FLedgerDevice::Close()
{
	bListenForData = false;
	
	if (!HIDDevice) return;
	hid_close(HIDDevice);
}

void FLedgerDevice::Exchange(const APDU& apdu, const FOnLedgerResponseReceived& OnLedgerResponseReceived, uint32 msTimeout)
{
	if (!HIDDevice || !bDeviceReady)
	{
		OnLedgerResponseReceived.ExecuteIfBound(0x0, {});
		return;
	}
	
	ByteArray apdu_data = APDU::WrapApdu(apdu, 64);

	uint32_t offset = 0;
	while (offset != apdu_data.Size())
	{
		ByteArray data;
		data.PushBack((uint8_t)0);
		for (uint32_t i = 0; i < 64; ++i) {
			data.PushBack(apdu_data[offset + i]);
		}

		if (Write(data) < 0)
		{
			// Error while writing to device
			OnLedgerResponseReceived.ExecuteIfBound(0x0, {});
			return;
		}

		offset += 64;
	}

	CachedOnLedgerResponseReceived = OnLedgerResponseReceived;
	StartListenReadBuffer(msTimeout);
}

TArray<uint8> FLedgerDevice::InstantExchange(const APDU& apdu, uint16_t& Status, int msTimeout)
{
	if (!HIDDevice || !bDeviceReady)
	{
		Status = 0x0;
		return {};
	}
	
	ByteArray apdu_data = APDU::WrapApdu(apdu, 64);

	uint32_t offset = 0;
	while (offset != apdu_data.Size())
	{
		ByteArray data;
		data.PushBack((uint8_t)0);
		for (uint32_t i = 0; i < 64; ++i) {
			data.PushBack(apdu_data[offset + i]);
		}

		if (Write(data) < 0)
		{
			// Error while writing to device
			Status = 0x0;
			return {};
		}

		offset += 64;
	}

	uint32_t dataLength = 0;
	uint32_t swOffset = 0;
		
	ByteArray ReadBuffer;
	ByteArray Result;

	while(Read(ReadBuffer, msTimeout) > 0)
	{
		ByteArray UnwrappedAPDU = APDU::UnwrapApdu(ReadBuffer);
		if (const uint32_t APDUSize = UnwrappedAPDU.Size())
		{
			Result = UnwrappedAPDU;
			swOffset = APDUSize - 2;
			dataLength = APDUSize - 2;
			break;
		}
	}

	Status = Result.AsShort(swOffset);
	
	TArray<uint8> response;
	for (uint32_t i = 0; i < dataLength; ++i)
	{
		response.Add(Result[i]);
	}

	return response;
}

void FLedgerDevice::StartListenReadBuffer(uint32 msTimeout)
{
	bListenForData = true;
	if (bIsListeningForData) return;

	const std::chrono::high_resolution_clock::time_point startTimeout = std::chrono::high_resolution_clock::now();

	bool bTimedOut = std::chrono::high_resolution_clock::now() - startTimeout >= std::chrono::milliseconds(msTimeout);
	
	ByteArray Result;
	TArray<uint8> response;
	uint32_t swOffset = 0;
	
	while(bListenForData && (msTimeout <= 0 || !bTimedOut))
	{
		bIsListeningForData = true;
		uint32_t dataLength = 0;
		
		ByteArray ReadBuffer;

		while(Read(ReadBuffer, 1000) > 0)
		{
			ByteArray UnwrappedAPDU = APDU::UnwrapApdu(ReadBuffer);
			if (const uint32_t APDUSize = UnwrappedAPDU.Size())
			{
				Result = UnwrappedAPDU;
				swOffset = APDUSize - 2;
				dataLength = APDUSize - 2;
				break;
			}
		}

		if (Result.Size() > 0)
		{
			for (uint32_t i = 0; i < dataLength; ++i)
			{
				response.Add(Result[i]);
			}

			break;
		}
		
		bTimedOut = std::chrono::high_resolution_clock::now() - startTimeout >= std::chrono::milliseconds(msTimeout);
	}

	bListenForData = false;
	bIsListeningForData = false;
	const FOnLedgerResponseReceived Callback = CachedOnLedgerResponseReceived;
	CachedOnLedgerResponseReceived = nullptr;

	if (Result.Size())
	{
		Callback.ExecuteIfBound(Result.AsShort(swOffset), response);
	}
	else
	{
		Callback.ExecuteIfBound(bTimedOut ? 0x0002 : 0x0003, response);
	}
}

int FLedgerDevice::Read(ByteArray& out, int msTimeout)
{
	if (!ensureAlways(HIDDevice)) return -1;


	// read into vector, push back onto buffer
	std::vector<uint8_t> buf(ledger_packet_size);

	hid_set_nonblocking(HIDDevice, 0);
	int n = hid_read_timeout(HIDDevice, buf.data(), ledger_packet_size, msTimeout);

	if (n == 0) return 0;
	
	if (n < 0)
	{
		UE_LOG(LogTemp, Log, TEXT("error %s"), hid_error(HIDDevice));
		return -1;
	}
	
	if (n != ledger_packet_size) {
		UE_LOG(LogTemp, Log, TEXT("n != ledger_packet_size"));
		return -1;
	}
	
	for (uint32_t i = 0; i < ledger_packet_size; ++i)
	{
		out.PushBack(buf[i]);
	}

	return out.Size();
}

int FLedgerDevice::Write(const ByteArray& inBuffer)
{
	if (!ensureAlways(HIDDevice)) return -1;
	
	return hid_write(HIDDevice, inBuffer.Get().data(), inBuffer.Size());
}
