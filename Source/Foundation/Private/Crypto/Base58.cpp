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

Author: Jon Sawler
*/
#include "Crypto/Base58.h"

#include "CryptoUtils.h"
#include "Math/BigInt.h"
#include <string>

const char ALPHABET[58] = {
	'1', '2', '3', '4', '5', '6', '7', '8',
	'9', 'A', 'B', 'C', 'D', 'E', 'F', 'G',
	'H', 'J', 'K', 'L', 'M', 'N', 'P', 'Q',
	'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y',
	'Z', 'a', 'b', 'c', 'd', 'e', 'f', 'g',
	'h', 'i', 'j', 'k', 'm', 'n', 'o', 'p',
	'q', 'r', 's', 't', 'u', 'v', 'w', 'x',
	'y', 'z'
};

TArray<uint8> FBase58::DecodeBase58(const FString& encoded)
{
	// Rewritten in the 2026-08 audit (F8). The original kept a dangling TCHAR_TO_UTF8 pointer,
	// accepted characters outside the alphabet (adding -1 to the accumulator), dropped every
	// all-zero 32-bit word instead of only leading zero BYTES, and returned short arrays that
	// callers then zero-padded at the END - so a mistyped address decoded to a different, valid-
	// looking key. This decoder returns an EMPTY array for any invalid input.
	TArray<uint8> result;
	const FTCHARToUTF8 Utf8(*encoded);
	const ANSICHAR* s = Utf8.Get();
	const int32 Len = Utf8.Length();
	if (Len == 0)
	{
		return result;
	}
	static const ANSICHAR* Alphabet = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
	TArray<uint8> bytes; // little-endian accumulator
	int32 zeros = 0;
	bool bCountingZeros = true;
	for (int32 i = 0; i < Len; i++)
	{
		const ANSICHAR* Found = FCStringAnsi::Strchr(Alphabet, s[i]);
		if (!Found || s[i] == '\0')
		{
			return TArray<uint8>(); // invalid character: refuse, never guess
		}
		int32 carry = static_cast<int32>(Found - Alphabet);
		if (bCountingZeros && carry == 0)
		{
			zeros++;
			continue;
		}
		bCountingZeros = false;
		for (int32 k = 0; k < bytes.Num(); k++)
		{
			const int32 v = bytes[k] * 58 + carry;
			bytes[k] = static_cast<uint8>(v & 0xff);
			carry = v >> 8;
		}
		while (carry > 0)
		{
			bytes.Add(static_cast<uint8>(carry & 0xff));
			carry >>= 8;
		}
	}
	result.Reserve(zeros + bytes.Num());
	for (int32 i = 0; i < zeros; i++)
	{
		result.Add(0);
	}
	for (int32 k = bytes.Num() - 1; k >= 0; k--)
	{
		result.Add(bytes[k]);
	}
	return result;
}

FString FBase58::EncodeBase58(const uint8* data, int len)
{
	TBigInt<1024> intData = 0;
	for (int i = 0; i < len; i++)
	{
		intData = intData * 256 + data[i];
	}

	std::string result = "";
	while (intData.IsGreater(0))
	{
		TBigInt<1024> remainder = intData % 58;
		intData /= 58;
		result = ALPHABET[remainder.ToInt()] + result;
	}
	
	for (int i = 0; i < len && data[i] == 0; i++)
	{
		result = '1' + result;
	}
	
	return result.c_str();
}
