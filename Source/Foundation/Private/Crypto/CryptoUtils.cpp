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
#include "CryptoUtils.h"

#include "Crypto/ed25519/ed25519.h"

#define UI UI_ST
THIRD_PARTY_INCLUDES_START
#include <openssl/aes.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include "openssl/pem.h"
#include "openssl/rand.h"
#include "openssl/sha.h"
THIRD_PARTY_INCLUDES_END
#undef UI

#include <cstring>
#include <string>
#include <vector>

using std::string;
using std::vector;

TArray<uint8> FCryptoUtils::SHA256_Digest(const uint8* Data, uint32 Size)
{
	TArray<uint8> hash;
	hash.SetNum(32);
	SHA256(Data, Size, hash.GetData());
	return hash;
}

TArray<uint8> FCryptoUtils::SHA512_Digest(const uint8* Data, uint32 Size)
{
	TArray<uint8> Hash;
	Hash.SetNum(64);
	ed25519_sha512(Data, Size,Hash.GetData());
	return Hash;
}

TArray<uint8> FCryptoUtils::HMAC_SHA512(const TArray<uint8>& Data, const FString& Key)
{
	TArray<uint8> key;
	
	for(int i = 0; i < Key.Len(); i++)
	{
		FString str = Key.Mid(i,1);
		key.Add(*TCHAR_TO_UTF8(*str));
	}

	return HMAC_SHA512(Data, key);
}

TArray<uint8> FCryptoUtils::HMAC_SHA512(const TArray<uint8>& Data, const TArray<uint8>& Key)
{
	EVP_MD_CTX* mdctx = NULL;
	EVP_PKEY* pkey = NULL;
	
	TArray<uint8> Hash;
	Hash.SetNum(EVP_MAX_MD_SIZE);

	size_t md_len = 0; 
	const EVP_MD* evp = EVP_sha512();
	mdctx = EVP_MD_CTX_create();

	if (mdctx)
	{
		pkey = EVP_PKEY_new_mac_key(EVP_PKEY_HMAC, NULL, Key.GetData(), Key.Num());
	};
	
	if (pkey)
	{
		if (1 == EVP_DigestSignInit(mdctx, NULL, evp, NULL, pkey))
		{
			if (1 == EVP_DigestSignUpdate(mdctx, Data.GetData(), Data.Num()))
			{
				if (1 == EVP_DigestSignFinal(mdctx, Hash.GetData(), &md_len))
				{
					Hash.SetNum(md_len);		
				}
			};
		};
	}

	EVP_PKEY_free(pkey);
	
	return Hash;
}

TArray<uint8> FCryptoUtils::GenerateSeed(const char* Mnemonic, int MnemonicSize, const unsigned char* Salt, int SaltSize)
{
	TArray<uint8> seed;
	seed.SetNumZeroed(64);
	PKCS5_PBKDF2_HMAC(Mnemonic, MnemonicSize, Salt, SaltSize, 2048u, EVP_sha512() , 64, seed.GetData());
	return seed;
}

void FCryptoUtils::GenerateKeyPair(const TArray<uint8>& Seed, TArray<uint8>& OutPublicKey, TArray<uint8>& OutPrivateKey)
{
	ed25519_create_keypair(OutPublicKey.GetData(), OutPrivateKey.GetData(), Seed.GetData());
}

void FCryptoUtils::SignMessage(TArray<uint8>& Signature, const TArray<uint8>& Message, const TArray<uint8>& PrivateKey)
{
	ed25519_sign(Signature.GetData(), Message.GetData(), Message.Num(), PrivateKey.GetData());
}

void FCryptoUtils::VerifyMessage(const TArray<uint8>& Signature, const TArray<uint8>& Message,TArray<uint8>& PublicKey)
{
	ed25519_verify(Signature.GetData(), Message.GetData(), Message.Num(), PublicKey.GetData());
}

bool FCryptoUtils::RandomBytes(TArray<uint8>& Salt, int32 Length)
{
	if (Length > 0)
	{
		Salt.SetNum(Length);
		int res = RAND_bytes(Salt.GetData(), Length);
		return res == 1;		
	}

	return (Length == 0);
}

TArray<uint8> FCryptoUtils::Int32ToDataArray(int32 integer)
{
	TArray<uint8> result;
	result.Add((integer & 0xff));
	result.Add((integer >> 8) & 0xff);
	result.Add((integer >> 16) & 0xff);
	result.Add((integer >> 24) & 0xff);
	return result;
}

TArray<uint8> FCryptoUtils::Int64ToDataArray(int64 integer)
{
	TArray<uint8> result;
	result.Add((integer & 0xff));
	result.Add((integer >> 8) & 0xff);
	result.Add((integer >> 16) & 0xff);
	result.Add((integer >> 24) & 0xff);
	result.Add((integer >> 32) & 0xff);
	result.Add((integer >> 40) & 0xff);
	result.Add((integer >> 48) & 0xff);
	result.Add((integer >> 56) & 0xff);
	return result;
}

TArray<uint8> FCryptoUtils::Int32ToDataArrayBE(int32 integer)
{
	TArray<uint8> result;
	result.Add((integer >> 24) & 0xff);
	result.Add((integer >> 16) & 0xff);
	result.Add((integer >> 8) & 0xff);
	result.Add((integer & 0xff));
	return result;
}

TArray<uint32> FCryptoUtils::SplitBytesByBits(const TArray<uint8>& Data, int BitIncrements)
{
	TArray<uint32> Result;
	const TBitArray<> BitArray = BytesToBitArray(Data);
	const int ResultNum = (Data.Num() * 8) / BitIncrements;
	for (size_t Index = 0; Index < ResultNum; Index++)
	{
		uint32 CurrentWord = 0;
		for (int32 BitIndex = 0; BitIndex < BitIncrements; ++BitIndex)
		{
			uint32 DataBit = 0;
			BitArray.GetRange(Index * BitIncrements + BitIndex, 1, &DataBit);
			const bool Bit = DataBit != 0;
			if (Bit)
			{
				CurrentWord = CurrentWord | (1 << ((BitIncrements - 1) - BitIndex));
			}
		}
		Result.Add(CurrentWord);
	}
	return Result;
}
 
TBitArray<> FCryptoUtils::BytesToBitArray(const TArray<uint8>& Data)
{
	TBitArray<> Result;
 
	for (int32 Index = 0; Index < Data.Num(); ++Index)
	{
		const uint8& Word = Data[Index];
		for (int32 BitIndex = 7; BitIndex >= 0; --BitIndex)
		{
			const bool Bit = Word & (1 << BitIndex);
			Result.Add(Bit);
		}
	}
 
	return Result;
}

TArray<uint8> FCryptoUtils::FStringToUint8(const FString& string)
{
	TArray<uint8> result;

	for( int i = 0; i < string.Len(); i++)
	{
		const uint8* character = (uint8*)TCHAR_TO_UTF8(*string.Mid(i,1));
		result.Add( *character );
	}
	
	return result;
}

TArray<uint8> FCryptoUtils::ShortVectorEncodeLength(int32 len)
{
	TArray<uint8> output;
	output.SetNum(10);

	int32 remLen = len;
	int32 cursor = 0;

	for (;;)
	{
		int32 elem = remLen & 0x7f;
		remLen >>= 7;
		if (remLen == 0)
		{
			output[cursor] = elem;
			break;
		}
		elem |= 0x80;
		output[cursor] = elem;
		cursor += 1;
	}

	TArray<uint8> bytes;
	for (int i = 0; i < cursor + 1; i++)
	{
		bytes.Add(output[i]);

	}
	return bytes;
}

namespace
{
	// ---- Wallet-at-rest format v2 (2026-08 security patch; see PATCHES.md) ----
	//
	// v1 (upstream) used the raw UTF-8 password, truncated / zero-padded to 16 bytes, as the
	// AES-128 key: no KDF, no salt. An attacker holding the .sav tries passwords at AES speed, and
	// every wallet with the same password shares one key. It also ignored the GCM tag check on
	// decrypt (a wrong password produced garbage plaintext instead of a failure) and logged the
	// whole ciphertext at Warning level on every encrypt and decrypt.
	//
	// v2 derives a 32-byte key with PBKDF2-HMAC-SHA512 over a random 16-byte salt and uses
	// AES-256-GCM with a 12-byte IV; the header is authenticated as AAD so it cannot be altered.
	// v1 blobs are still readable (SaveWallet re-encrypts them as v2 on the next save).
	//
	//   "FKW2" | version u8 = 2 | kdf u8 = 1 (PBKDF2-HMAC-SHA512) | iterations u32 LE
	//   | salt[16] | iv[12] | tag[16] | ciphertext
	constexpr unsigned char kV2Magic[4] = { 'F', 'K', 'W', '2' };
	constexpr uint32 kV2Iterations = 310000;     // OWASP (2023) floor for PBKDF2-HMAC-SHA512 is 210,000
	constexpr uint32 kV2MaxIterations = 5000000; // refuse absurd values from a crafted file (CPU DoS)
	constexpr int32 kV2SaltLen = 16;
	constexpr int32 kV2IvLen = 12;
	constexpr int32 kV2TagLen = 16;
	constexpr int32 kV2KeyLen = 32;
	constexpr int32 kV2HeaderLen = 4 + 1 + 1 + 4 + kV2SaltLen + kV2IvLen; // 38

	bool DeriveKeyV2(const std::string& Password, const unsigned char* Salt, uint32 Iterations, unsigned char* OutKey)
	{
		return PKCS5_PBKDF2_HMAC(Password.data(), static_cast<int>(Password.size()), Salt, kV2SaltLen,
			static_cast<int>(Iterations), EVP_sha512(), kV2KeyLen, OutKey) == 1;
	}

	std::vector<unsigned char> EncryptV2(const unsigned char* Data, uint32 Length, const std::string& Password)
	{
		std::vector<unsigned char> Out(kV2HeaderLen + kV2TagLen + Length + 16);
		unsigned char* Header = Out.data();
		memcpy(Header, kV2Magic, 4);
		Header[4] = 2;
		Header[5] = 1;
		Header[6] = static_cast<unsigned char>(kV2Iterations & 0xff);
		Header[7] = static_cast<unsigned char>((kV2Iterations >> 8) & 0xff);
		Header[8] = static_cast<unsigned char>((kV2Iterations >> 16) & 0xff);
		Header[9] = static_cast<unsigned char>((kV2Iterations >> 24) & 0xff);
		unsigned char* Salt = Header + 10;
		unsigned char* Iv = Salt + kV2SaltLen;
		if (RAND_bytes(Salt, kV2SaltLen) != 1 || RAND_bytes(Iv, kV2IvLen) != 1)
		{
			return {};
		}
		unsigned char Key[kV2KeyLen];
		if (!DeriveKeyV2(Password, Salt, kV2Iterations, Key))
		{
			return {};
		}
		unsigned char* Tag = Out.data() + kV2HeaderLen;
		unsigned char* Ct = Tag + kV2TagLen;
		int Len = 0, Total = 0;
		EVP_CIPHER_CTX* Ctx = EVP_CIPHER_CTX_new();
		bool Ok = Ctx != nullptr;
		Ok = Ok && EVP_EncryptInit_ex(Ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1;
		Ok = Ok && EVP_CIPHER_CTX_ctrl(Ctx, EVP_CTRL_GCM_SET_IVLEN, kV2IvLen, nullptr) == 1;
		Ok = Ok && EVP_EncryptInit_ex(Ctx, nullptr, nullptr, Key, Iv) == 1;
		Ok = Ok && EVP_EncryptUpdate(Ctx, nullptr, &Len, Header, kV2HeaderLen) == 1; // header as AAD
		if (Ok && Length > 0)
		{
			Ok = EVP_EncryptUpdate(Ctx, Ct, &Len, Data, static_cast<int>(Length)) == 1;
			Total = Len;
		}
		Ok = Ok && EVP_EncryptFinal_ex(Ctx, Ct + Total, &Len) == 1;
		if (Ok) { Total += Len; }
		Ok = Ok && EVP_CIPHER_CTX_ctrl(Ctx, EVP_CTRL_GCM_GET_TAG, kV2TagLen, Tag) == 1;
		if (Ctx) { EVP_CIPHER_CTX_free(Ctx); }
		OPENSSL_cleanse(Key, sizeof(Key));
		if (!Ok)
		{
			OPENSSL_cleanse(Out.data(), Out.size());
			return {};
		}
		Out.resize(kV2HeaderLen + kV2TagLen + Total);
		return Out;
	}

	bool IsV2Blob(const std::vector<unsigned char>& Blob)
	{
		return Blob.size() >= static_cast<size_t>(kV2HeaderLen + kV2TagLen) && memcmp(Blob.data(), kV2Magic, 4) == 0;
	}

	std::vector<unsigned char> DecryptV2(const std::vector<unsigned char>& Blob, const std::string& Password)
	{
		const unsigned char* Header = Blob.data();
		if (Header[4] != 2 || Header[5] != 1)
		{
			return {};
		}
		const uint32 Iterations = static_cast<uint32>(Header[6]) | (static_cast<uint32>(Header[7]) << 8)
			| (static_cast<uint32>(Header[8]) << 16) | (static_cast<uint32>(Header[9]) << 24);
		if (Iterations == 0 || Iterations > kV2MaxIterations)
		{
			return {};
		}
		const unsigned char* Salt = Header + 10;
		const unsigned char* Iv = Salt + kV2SaltLen;
		const unsigned char* Tag = Blob.data() + kV2HeaderLen;
		const unsigned char* Ct = Tag + kV2TagLen;
		const int CtLen = static_cast<int>(Blob.size()) - kV2HeaderLen - kV2TagLen;
		unsigned char Key[kV2KeyLen];
		if (!DeriveKeyV2(Password, Salt, Iterations, Key))
		{
			return {};
		}
		std::vector<unsigned char> Plain(CtLen + 16);
		int Len = 0, Total = 0;
		EVP_CIPHER_CTX* Ctx = EVP_CIPHER_CTX_new();
		bool Ok = Ctx != nullptr;
		Ok = Ok && EVP_DecryptInit_ex(Ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1;
		Ok = Ok && EVP_CIPHER_CTX_ctrl(Ctx, EVP_CTRL_GCM_SET_IVLEN, kV2IvLen, nullptr) == 1;
		Ok = Ok && EVP_DecryptInit_ex(Ctx, nullptr, nullptr, Key, Iv) == 1;
		Ok = Ok && EVP_DecryptUpdate(Ctx, nullptr, &Len, Header, kV2HeaderLen) == 1; // header as AAD
		if (Ok && CtLen > 0)
		{
			Ok = EVP_DecryptUpdate(Ctx, Plain.data(), &Len, Ct, CtLen) == 1;
			Total = Len;
		}
		unsigned char TagCopy[kV2TagLen];
		memcpy(TagCopy, Tag, kV2TagLen);
		Ok = Ok && EVP_CIPHER_CTX_ctrl(Ctx, EVP_CTRL_GCM_SET_TAG, kV2TagLen, TagCopy) == 1;
		// THE check upstream skipped: DecryptFinal fails on a wrong password or a tampered file.
		Ok = Ok && EVP_DecryptFinal_ex(Ctx, Plain.data() + Total, &Len) == 1;
		if (Ok) { Total += Len; }
		if (Ctx) { EVP_CIPHER_CTX_free(Ctx); }
		OPENSSL_cleanse(Key, sizeof(Key));
		if (!Ok)
		{
			OPENSSL_cleanse(Plain.data(), Plain.size());
			return {};
		}
		Plain.resize(Total);
		return Plain;
	}

	// v1 (upstream) layout: tag[16] | iv[16] | ciphertext; AES-128-GCM; key = raw password
	// truncated / zero-padded to 16 bytes. Kept ONLY to read wallets saved before this patch.
	std::vector<unsigned char> DecryptV1(const std::vector<unsigned char>& Blob, const std::string& Password)
	{
		if (Blob.size() < 32)
		{
			return {};
		}
		unsigned char Tag[16];
		unsigned char Iv[16];
		memcpy(Tag, Blob.data(), 16);
		memcpy(Iv, Blob.data() + 16, 16);
		std::vector<unsigned char> Pass(Password.begin(), Password.end());
		Pass.resize(16, '\0');
		const int CtLen = static_cast<int>(Blob.size()) - 32;
		std::vector<unsigned char> Plain(CtLen + 16);
		int Len = 0, Total = 0;
		EVP_CIPHER_CTX* Ctx = EVP_CIPHER_CTX_new();
		bool Ok = Ctx != nullptr;
		Ok = Ok && EVP_DecryptInit_ex(Ctx, EVP_aes_128_gcm(), nullptr, nullptr, nullptr) == 1;
		// Upstream called EVP_CTRL_GCM_SET_IVLEN(16) BEFORE selecting the cipher, which fails silently,
		// so v1 files were really encrypted with the default 12-byte IV (first 12 of the 16 stored).
		// Match that exactly - setting 16 here would make every existing wallet unreadable.
		Ok = Ok && EVP_DecryptInit_ex(Ctx, nullptr, nullptr, Pass.data(), Iv) == 1;
		if (Ok && CtLen > 0)
		{
			Ok = EVP_DecryptUpdate(Ctx, Plain.data(), &Len, Blob.data() + 32, CtLen) == 1;
			Total = Len;
		}
		Ok = Ok && EVP_CIPHER_CTX_ctrl(Ctx, EVP_CTRL_GCM_SET_TAG, 16, Tag) == 1;
		Ok = Ok && EVP_DecryptFinal_ex(Ctx, Plain.data() + Total, &Len) == 1;
		if (Ok) { Total += Len; }
		if (Ctx) { EVP_CIPHER_CTX_free(Ctx); }
		OPENSSL_cleanse(Pass.data(), Pass.size());
		if (!Ok)
		{
			OPENSSL_cleanse(Plain.data(), Plain.size());
			return {};
		}
		Plain.resize(Total);
		return Plain;
	}
}

TArray<uint8> FCryptoUtils::EncryptAES128GCM(const TArray<uint8>& Data, const FString& Password)
{
	// Name kept for API compatibility. Output is the v2 format (PBKDF2 + AES-256-GCM) since the
	// 2026-08 patch. An EMPTY result means encryption failed and nothing must be written.
	std::string Key = std::string(TCHAR_TO_UTF8(*Password));
	const std::vector<unsigned char> Blob = EncryptV2(Data.GetData(), Data.Num(), Key);
	OPENSSL_cleanse(&Key[0], Key.size());
	return TArray<uint8>(Blob.data(), static_cast<int32>(Blob.size()));
}

TArray<uint8> FCryptoUtils::DecryptAES128GCM(const TArray<uint8>& EncryptedData, const FString& Password)
{
	// Never log the blob: upstream printed the full ciphertext at Warning on every call, which
	// put wallet key material (encrypted with a weak key) into every log file players share.
	std::string Key = std::string(TCHAR_TO_UTF8(*Password));
	const std::vector<unsigned char> Blob(EncryptedData.GetData(), EncryptedData.GetData() + EncryptedData.Num());
	const std::vector<unsigned char> Plain = IsV2Blob(Blob) ? DecryptV2(Blob, Key) : DecryptV1(Blob, Key);
	OPENSSL_cleanse(&Key[0], Key.size());
	// EMPTY means authentication failed: wrong password or a tampered / corrupt file.
	return TArray<uint8>(Plain.data(), static_cast<int32>(Plain.size()));
}
