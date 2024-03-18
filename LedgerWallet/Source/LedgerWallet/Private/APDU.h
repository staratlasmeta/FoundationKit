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

constexpr uint16_t APDU_CHANNEL = 0x0101;
constexpr uint8_t APDU_TAG = 0x05;

constexpr size_t packet_size = 64;
constexpr size_t headerSize = 5;
constexpr size_t headerExtra = 2;
constexpr size_t maxDataSize = packet_size - (headerSize + headerExtra);

class APDU
{

public:
	APDU(uint8_t cla, uint8_t ins, uint8_t p1, uint8_t p2, const ByteArray& data)
		: InstructionClass(cla)
		, Instruction(ins)
		, Parameter1(p1)
		, Parameter2(p2)
		, PayloadSize((uint8_t)data.Size() & 0xFF) {
		memcpy(Payload, data.Get().data(), data.Size());
	}

	~APDU() {}

	ByteArray AsBytes() const;

	static ByteArray WrapApdu(const APDU& command, uint32_t AlignmentSize);
	static ByteArray UnwrapApdu(ByteArray& data);

private:
	
	uint8_t InstructionClass = 0x00;
	uint8_t Instruction = 0x00;
	uint8_t Parameter1 = 0x00;
	uint8_t Parameter2 = 0x00;
	uint8_t PayloadSize = 0;
	uint8_t Payload[0xFF];
};


