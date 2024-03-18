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
#include "APDU.h"

ByteArray APDU::AsBytes() const
{
	ByteArray out;
	out.PushBack(InstructionClass);
	out.PushBack(Instruction);
	out.PushBack(Parameter1);
	out.PushBack(Parameter2);
	out.PushBack(PayloadSize);

	if (PayloadSize > 0) {
		out.PushBack((uint8_t*)Payload, PayloadSize);
	}

	return out;
}

ByteArray APDU::WrapApdu(const APDU& command, uint32_t AlignmentSize)
{
	ByteArray commandBytes = command.AsBytes();

	uint16_t sequenceIdx = 0;
	uint32_t offset = 0;

	ByteArray result;
	result.PushBack((uint16_t)APDU_CHANNEL);
	result.PushBack((uint8_t)APDU_TAG);
	result.PushBack((uint16_t)sequenceIdx);
	result.PushBack((uint16_t)commandBytes.Size());

	sequenceIdx++;

	uint32_t blockSize = commandBytes.Size();
	if (commandBytes.Size() > maxDataSize) {
		blockSize = maxDataSize;
	}

	for (uint32_t i = 0; i < blockSize; ++i) {
		result.PushBack(commandBytes[i + offset]);
	}
	offset = offset + blockSize;

	while (offset != commandBytes.Size()) {
		result.PushBack((uint16_t)APDU_CHANNEL);
		result.PushBack((uint8_t)APDU_TAG);
		result.PushBack((uint16_t)sequenceIdx);

		sequenceIdx++;

		blockSize = commandBytes.Size() - offset;
		if ((commandBytes.Size() - offset) > packet_size - 3 - headerExtra) {
			blockSize = packet_size - 3 - headerExtra;
		}

		for (uint32_t i = 0; i < blockSize; ++i) {
			result.PushBack(command.AsBytes()[i + offset]);
		}

		offset = offset + blockSize;

		// padding with 0 to meet packet Size
		while (result.Size() % packet_size != 0) {
			result.PushBack((uint8_t)0);
		}
	}

	const uint32_t padSize = result.Size() % AlignmentSize;
	if (padSize != 0)
	{
		for (uint32_t i = 0; i < (AlignmentSize - padSize); ++i)
		{
			result.PushBack((uint8_t)0);
		}
	}
	
	return result;
}

ByteArray APDU::UnwrapApdu(ByteArray& data)
{
	uint32_t sequenceIdx = 0;
	uint32_t offset = 0;

	const uint32_t dataLen = data.Size();
	// Data size smaller than header.
	if (dataLen < 5 + headerExtra + 5)
	{
		return {};
	}

	// Invalid APDU channel
	if (data.AsShort(offset) != APDU_CHANNEL)
	{
		return {};
	}
	offset += 2;

	// Invalid APDU tag
	if (data.AsByte(offset) != APDU_TAG)
	{
		return {};
	}
	offset += 1;

	if (data.AsShort(offset) != sequenceIdx)
	{
		// Invalid APDU sequence
		return {};
	}
	offset += 2;

	uint32_t responseLength = data.AsShort(offset);
	offset += 2;

	if (data.Size() < 5 + headerExtra + responseLength) {
		// We're waiting for another frame
		return {};
	}

	uint32_t blockSize = responseLength;
	if (responseLength > packet_size - 5 - headerExtra) {
		blockSize = packet_size - 5 - headerExtra;
	}

	ByteArray result;
	for (uint32_t i = 0; i < blockSize; ++i) {
		result.PushBack(data[offset + i]);
	}
	offset += blockSize;

	while (result.Size() != responseLength) {
		sequenceIdx++;

		if (offset == data.Size()) {
			// Invalid data size
			return {};
		}

		if (data.AsShort(offset) != APDU_CHANNEL) {
			// Invalid APDU channel
			return {};
		}
		offset += 2;

		if (data.AsByte(offset) != APDU_TAG) {
			// Invalid APDU tag
			return {};
		}
		offset += 1;

		if (data.AsShort(offset) != sequenceIdx) {
			// Invalid APDU sequence
			return {};
		}
		offset += 2;

		blockSize = responseLength - result.Size();
		if (responseLength - result.Size() > packet_size - 3 - headerExtra) {
			blockSize = packet_size - 3 - headerExtra;
		}

		for (uint32_t i = 0; i < blockSize; ++i) {
			result.PushBack(data[offset + i]);
		}

		offset += blockSize;
	}

	return result;
}
