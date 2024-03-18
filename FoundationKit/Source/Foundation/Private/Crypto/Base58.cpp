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

#include <string>

#include "Crypto/CryptoUtils.h"
#include "Math/BigInt.h"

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

typedef TBigInt<1024> int1024;
const int1024 _int1024_58n(58);

TArray<uint8> FBase58::DecodeBase58(const FString& encoded)
{
	TArray<uint8> result;
	
	char* s = TCHAR_TO_UTF8(*encoded);
	FString alphabet = ALPHABET;
	
	int1024 intData;
	for (int i = 0; i < encoded.Len(); ++i)
	{
		int digit = -1;
		unsigned char temp = s[i];
		if (!alphabet.FindChar(temp, digit) || digit < 0 )
		{
			//Error
		}
		intData.MultiplyFast(_int1024_58n);
		intData.Add(digit);
	}
	
	uint32* bits = intData.GetBits();
	const int bitEndIndex = (1024 / 32) - 1;
	for(int k = bitEndIndex; k >= 0 ; k--)
	{
		if(bits[k] != 0)
		{
			result.Append(FCryptoUtils::Int32ToDataArrayBE(bits[k]));
		}
	}

	return result;
}

FString FBase58::EncodeBase58(const TArray<uint8>& data)
{
	if (data.Num() <=32)
	{
		return EncodeBase58Fast(data.GetData(), data.Num());
	}
	return EncodeBase58(data.GetData(), data.Num());
}

typedef TBigInt<1024> int1024;
const int1024 _uint1024_0n(static_cast<int64>(0));
const int1024 _uint1024_256n(256);
const int1024 _uint1024_58n(58);

FString FBase58::EncodeBase58(const uint8* data, int len)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TEXT("FBase58::EncodeBase58"));

	int1024 intData = 0;
	for (int i = 0; i < len; ++i)
	{
		intData.MultiplyFast(_uint1024_256n);
		intData.Add(data[i]);
	}

	std::string result = "";
	int1024 remainder;
	while (intData.IsGreater(_uint1024_0n))
	{
		intData.DivideWithRemainder(_uint1024_58n, remainder);
		result = ALPHABET[remainder.ToInt()] + result;
	}
	
	for (int i = 0; i < len && data[i] == 0; ++i)
	{
		result = '1' + result;
	}
	
	return result.c_str();
}

typedef TBigInt<288> int288;
const int288 _int288_0n(static_cast<int64>(0));
const int288 _int288_256n(256);
const int288 _int288_58n(58);

FString FBase58::EncodeBase58Fast(const uint8* data, int len)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(TEXT("FBase58::EncodeBase58Fast"));

	if (!ensureAlways(len <= 32)) return TEXT("");

	int288 intData = 0;
	for (int i = 0; i < len; ++i)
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
	
	for (int i = 0; i < len && data[i] == 0; ++i)
	{
		result = '1' + result;
	}
	
	return result.c_str();
}
