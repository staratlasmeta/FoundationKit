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
Contributers: Daniele Calanna, Riccardo Torrisi
*/
#pragma once

#include "Account.generated.h"

DECLARE_DELEGATE_FourParams(FOnAccountSigned, const FString& /*SignerPubKey*/, const TArray<uint8>& /*Signature*/, bool /*bSuccess*/, const FText& /*ResultText*/);
DECLARE_DELEGATE_FiveParams(FOnHardwareWalletSignatureRequired, const FString& /*SignerPubKey*/, int32 /*DerivationPathSegments*/, int32 /*AccountIndex*/, const TArray<uint8>& /*Transaction*/, const FOnAccountSigned& /*FOnAccountSigned*/);

USTRUCT()
struct FOUNDATION_API FAccount
{
	GENERATED_BODY()

	FAccount();

	UPROPERTY(SaveGame)
	FString Name;

	UPROPERTY(SaveGame)
	TArray<uint32> DerivationSegments;
	
	UPROPERTY(SaveGame)
	int32 GenIndex = -1;

	UPROPERTY(SaveGame)
	bool bImportedFromHardwareWallet = false;

	UPROPERTY(SaveGame)
	FString PublicKey;

	UPROPERTY(SaveGame)
	TArray<uint8> PublicKeyData;

	UPROPERTY(SaveGame)
	TArray<uint8> EncryptedPrivateKeyData;

	TArray<uint8> PrivateKeyData;

	void Sign(const TArray<uint8>& Transaction, const FOnAccountSigned& OnAccountSigned) const;
	void Verify(const TArray<uint8>& Transaction, const TArray<uint8>& Signature);

	static FAccount RandomAccount();
	
	static FAccount FromSeed(const TArray<uint8>& Seed);

	static FAccount FromPrivateKey(const FString& PrivateKey);
	static FAccount FromPrivateKey(const TArray<uint8>& PrivateKey);

	static FAccount FromPublicKey(const FString& PrivateKey);
	static FAccount FromPublicKey(const TArray<uint8>& PublicKey);

	static FAccount FromHardwareWallet(const FString& PublicKey, const TArray<uint32> DerivationPathSegments, int32 GenIndex, const FOnHardwareWalletSignatureRequired& OnHardwareWalletSignatureRequired);
	void SetOnHardwareWalletSignatureRequired(const FOnHardwareWalletSignatureRequired& InOnHardwareWalletSignatureRequired);
	bool IsOnHardwareWalletSignatureRequiredBound() const { return OnHardwareWalletSignatureRequired.IsBound(); };
	
	static bool IsBase58PrivateKey(const FString& Key);
	static bool IsBytePrivateKey(const FString& Key);

	static TArray<uint8> FStringToByteKey(const FString& Key);

	static FString GetShortDisplayablePublicKey(const FString& PublicKey, const int32 InitialCharsCount = 6, const int32 FinalCharsCount = 4);

	void MakeSerializable(const FString& EncryptionPassword);
	TArray<uint8> GetPrivateKeyData(const FString& Password) const;
	FString GetPrivateKey(const FString& Password) const;

private:
	FOnHardwareWalletSignatureRequired OnHardwareWalletSignatureRequired;
};
