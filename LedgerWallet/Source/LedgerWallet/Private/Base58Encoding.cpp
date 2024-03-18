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
#include "Base58Encoding.h"

#include <string>

#include "Math/BigInt.h"

constexpr char ALPHABET[58] = {
	'1', '2', '3', '4', '5', '6', '7', '8',
	'9', 'A', 'B', 'C', 'D', 'E', 'F', 'G',
	'H', 'J', 'K', 'L', 'M', 'N', 'P', 'Q',
	'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y',
	'Z', 'a', 'b', 'c', 'd', 'e', 'f', 'g',
	'h', 'i', 'j', 'k', 'm', 'n', 'o', 'p',
	'q', 'r', 's', 't', 'u', 'v', 'w', 'x',
	'y', 'z'
};

typedef TBigInt<288> int288;
const int288 _int288_0n(static_cast<int64>(0));
const int288 _int288_256n(256);
const int288 _int288_58n(58);

typedef TBigInt<1024> int1024;
const int1024 _int1024_58n(58);

TArray<uint8> Int32ToDataArrayBE(int32 integer)
{
	TArray<uint8> result;
	result.Add((integer >> 24) & 0xff);
	result.Add((integer >> 16) & 0xff);
	result.Add((integer >> 8) & 0xff);
	result.Add((integer & 0xff));
	return result;
}

TArray<uint8> FBase58Encoding::DecodeBase58(const FString& encoded)
{
	TArray<uint8> result;
	
	char* s = TCHAR_TO_UTF8(*encoded);
	const FString alphabet = ALPHABET;
	
	int1024 intData;
	for (int i = 0; i < encoded.Len(); i++)
	{
		int digit = -1;
		unsigned char temp = s[i];
		if (!ensureAlways(alphabet.FindChar(temp, digit) || digit < 0))
		{
			//Error
		}
		intData.MultiplyFast(_int1024_58n);
		intData.Add(digit);
	}
	
	const uint32* bits = intData.GetBits();
	const int bitEndIndex = (1024 / 32) - 1;
	for(int k = bitEndIndex; k >= 0 ; k--)
	{
		if(bits[k] != 0)
		{
			result.Append(Int32ToDataArrayBE(bits[k]));
		}
	}

	return result;
}

FString FBase58Encoding::EncodeBase58Fast(const TArray<uint8>& data)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TEXT("FBase58::EncodeBase58Fast"));

	if (!ensureAlways(data.Num() <= 32)) return TEXT("");

	int288 intData = 0;
	for (int i = 0; i < data.Num(); ++i)
	{
		intData.MultiplyFast(_int288_256n);
		intData.Add(data[i]);
	}

	std::string result = "";
	int288 remainder;
	while (intData.IsGreater(_int288_0n))
	{
		intData.DivideWithRemainder(_int288_58n, remainder) ;
		result = ALPHABET[remainder.ToInt()] + result;
	}
	
	for (int i = 0; i < data.Num() && data[i] == 0; ++i)
	{
		result = '1' + result;
	}
	
	return result.c_str();
}
