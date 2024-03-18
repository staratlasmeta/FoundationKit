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

#include <stdint.h>
#include <vector>
#include <string>

class ByteArray
{
public:
	ByteArray() {}

	ByteArray(const std::vector<uint8_t>& data)
		: Data(data){
	}

	explicit ByteArray(size_t size)
		: Data(size) {
	}

	~ByteArray() {

	}

	uint32_t PushBack(uint8_t _byte) {
		Data.push_back(_byte);

		return 1;
	}

	uint32_t PushBack(uint16_t _short) {
		Data.push_back((uint8_t)(_short >> 8u));
		Data.push_back((uint8_t)(_short));

		return 2;
	}

	uint32_t PushBack(uint32_t _int) {
		Data.push_back((uint8_t)(_int >> 24u));
		Data.push_back((uint8_t)(_int >> 16u));
		Data.push_back((uint8_t)(_int >> 8u));
		Data.push_back((uint8_t)(_int));

		return 4;
	}

	uint32_t PushBack(uint8_t* bytes, uint32_t bytesSize) {
		const uint32_t oldEnd = Data.size();
		Data.resize(oldEnd + bytesSize);
		memcpy(&(Data.data()[oldEnd]), bytes, bytesSize);
		return bytesSize;
	}

	uint32_t PushBack(const ByteArray& bytes) {
		const uint32_t oldEnd = Data.size();
		Data.resize(oldEnd + bytes.Size());
		memcpy(&(Data.data()[oldEnd]), bytes.Get().data(), bytes.Size());
		return bytes.Size();
	}

	size_t Size() const {
		return Data.size();
	}

	bool Empty() const {
		return Data.empty();
	}

	void Clear() {
		Data.clear();
	}

	const std::vector<uint8_t>& Get() const {
		return Data;
	}

	std::vector<uint8_t>& Get() {
		return Data;
	}

	uint8_t& operator[] (const uint32_t index) {
		return Data.at(index);
	}

	ByteArray& operator= (ByteArray other) {
		if (*this == other) {
			return *this;
		}

		Data.swap(other.Data);

		return *this;
	}

	bool operator== (const ByteArray& other) const {
		if (Data.size() != other.Data.size()) {
			return false;
		}

		return Data == other.Data;
	}

	bool operator!= (const ByteArray& other) {
		if (Data.size() != other.Data.size()) {
			return true;
		}

		return Data != other.Data;
	}

	std::string AsString() const {
		std::string str(Data.begin(), Data.end());
		return str;
	}
	
	uint8_t AsByte(size_t index = 0) const {
		return Data[index];
	}
	
	uint16_t AsShort(size_t index = 0) const {
		if (index+1 >= Data.size()) { return 0; }
		
		uint16_t shortValue = static_cast<uint16_t>(Data[index + 0]) << 8u |
			static_cast<uint16_t>(Data[index + 1]);
		return shortValue;
	}

private:
	std::vector<uint8_t> Data;
};
