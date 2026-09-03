// Automation tests for the 2026-08 wallet-security patches.
//
// Run from the editor: Tools -> Session Frontend -> Automation, filter "Foundation.Security".
// These pin every property the patch set claims, so a later "cleanup" cannot silently regress
// them: the v2 at-rest format round-trips and authenticates, the EXACT legacy v1 format still
// decrypts (fixture produced by the original algorithm: AES-128-GCM, key = raw password
// zero-padded to 16 bytes, effective IV = first 12 of the 16 stored bytes), strict base58,
// import validation, zero-key signing refusal, and the fail-closed lock/save paths.

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

#include "Crypto/CryptoUtils.h"
#include "Crypto/Base58.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "SolanaUtils/Account.h"
#include "SolanaUtils/Utils/SolanaTypes.h"
#include "SolanaWallet.h"
#include "SolanaWalletManager.h"
#include "WalletAccount.h"
#include "WalletTestProbe.h"

#include "Engine/GameInstance.h"

#define UI UI_ST
THIRD_PARTY_INCLUDES_START
#include <openssl/evp.h>
THIRD_PARTY_INCLUDES_END
#undef UI

#if WITH_DEV_AUTOMATION_TESTS

namespace FoundationSecurityTestHelpers
{
	TArray<uint8> Bytes(std::initializer_list<uint8> List)
	{
		return TArray<uint8>(List.begin(), static_cast<int32>(List.size()));
	}

	TArray<uint8> SamplePlaintext()
	{
		const char* Text = "wallet plaintext under test 0123456789";
		return TArray<uint8>(reinterpret_cast<const uint8*>(Text), static_cast<int32>(FCStringAnsi::Strlen(Text)));
	}

	/** A 32-byte seed with a recognisable pattern. */
	TArray<uint8> SampleSeed()
	{
		TArray<uint8> Seed;
		Seed.SetNum(32);
		for (int32 i = 0; i < 32; ++i)
		{
			Seed[i] = static_cast<uint8>(i + 1);
		}
		return Seed;
	}

	/** A unique save slot per test run so parallel/aborted runs never collide, plus cleanup. */
	FString UniqueSlot(const TCHAR* Tag)
	{
		return FString::Printf(TEXT("FoundationTest_%s_%s"), Tag, *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	}

	void DeleteSlot(const FString& Slot)
	{
		UGameplayStatics::DeleteGameInSlot(USolanaWalletManager::GetSlotNamePath(Slot), 0);
	}

	/**
	 * The ORIGINAL v1 encryption, reimplemented byte-for-byte for fixture generation only:
	 * AES-128-GCM, key = raw UTF-8 password zero-padded/truncated to 16 bytes, layout
	 * tag[16] | iv[16] | ciphertext. Upstream's SET_IVLEN(16) ran before cipher selection and
	 * silently failed, so the effective IV is the DEFAULT 12 bytes - i.e. the first 12 of the
	 * 16 stored. This reproduces that: 16 IV bytes are stored, 12 are used.
	 */
	TArray<uint8> EncryptLegacyV1(const TArray<uint8>& Plain, const FString& Password)
	{
		uint8 Key[16] = { 0 };
		const FTCHARToUTF8 Utf8(*Password);
		FMemory::Memcpy(Key, Utf8.Get(), FMath::Min(Utf8.Length(), 16));

		uint8 Iv[16];
		for (int32 i = 0; i < 16; ++i) { Iv[i] = static_cast<uint8>(0x40 + i); }

		TArray<uint8> Out;
		Out.SetNumZeroed(32 + Plain.Num() + 16);
		int Len = 0, Total = 0;
		EVP_CIPHER_CTX* Ctx = EVP_CIPHER_CTX_new();
		bool bOk = Ctx != nullptr;
		bOk = bOk && EVP_EncryptInit_ex(Ctx, EVP_aes_128_gcm(), nullptr, nullptr, nullptr) == 1;
		// Default 12-byte IV length on purpose - see the comment above.
		bOk = bOk && EVP_EncryptInit_ex(Ctx, nullptr, nullptr, Key, Iv) == 1;
		if (bOk && Plain.Num() > 0)
		{
			bOk = EVP_EncryptUpdate(Ctx, Out.GetData() + 32, &Len, Plain.GetData(), Plain.Num()) == 1;
			Total = Len;
		}
		bOk = bOk && EVP_EncryptFinal_ex(Ctx, Out.GetData() + 32 + Total, &Len) == 1;
		if (bOk) { Total += Len; }
		bOk = bOk && EVP_CIPHER_CTX_ctrl(Ctx, EVP_CTRL_GCM_GET_TAG, 16, Out.GetData()) == 1;
		if (Ctx) { EVP_CIPHER_CTX_free(Ctx); }
		if (!bOk)
		{
			return {};
		}
		FMemory::Memcpy(Out.GetData() + 16, Iv, 16);
		Out.SetNum(32 + Total);
		return Out;
	}
}

// ---------------------------------------------------------------- v2 format

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationCryptoV2RoundTripTest,
	"Foundation.Security.Crypto.V2RoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationCryptoV2RoundTripTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const TArray<uint8> Plain = SamplePlaintext();
	const TArray<uint8> Blob = FCryptoUtils::EncryptAES128GCM(Plain, TEXT("correct horse battery staple"));

	TestTrue(TEXT("encryption produced output"), Blob.Num() > 0);
	TestTrue(TEXT("blob is v2 (FKW2 magic)"),
		Blob.Num() > 4 && Blob[0] == 'F' && Blob[1] == 'K' && Blob[2] == 'W' && Blob[3] == '2');

	const TArray<uint8> Back = FCryptoUtils::DecryptAES128GCM(Blob, TEXT("correct horse battery staple"));
	TestTrue(TEXT("round-trip restores the plaintext"), Back == Plain);

	// Two encryptions of the same plaintext must differ (random salt + IV).
	const TArray<uint8> Blob2 = FCryptoUtils::EncryptAES128GCM(Plain, TEXT("correct horse battery staple"));
	TestFalse(TEXT("salt/IV are random per encryption"), Blob == Blob2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationCryptoWrongPasswordTest,
	"Foundation.Security.Crypto.WrongPasswordRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationCryptoWrongPasswordTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const TArray<uint8> Blob = FCryptoUtils::EncryptAES128GCM(SamplePlaintext(), TEXT("right-password"));
	const TArray<uint8> Back = FCryptoUtils::DecryptAES128GCM(Blob, TEXT("wrong-password"));
	TestEqual(TEXT("a wrong password yields EMPTY, never garbage plaintext"), Back.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationCryptoTamperTest,
	"Foundation.Security.Crypto.TamperRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationCryptoTamperTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString Password = TEXT("tamper-test-password");
	const TArray<uint8> Blob = FCryptoUtils::EncryptAES128GCM(SamplePlaintext(), Password);
	// v2 layout: header[38] = magic4 + ver1 + kdf1 + iterations4 + salt16 + iv12, then tag[16], then ct.
	constexpr int32 HeaderLen = 38;

	TArray<uint8> CtFlip = Blob;
	CtFlip[CtFlip.Num() - 1] ^= 0x01;
	TestEqual(TEXT("flipped ciphertext byte -> empty"),
		FCryptoUtils::DecryptAES128GCM(CtFlip, Password).Num(), 0);

	TArray<uint8> TagFlip = Blob;
	TagFlip[HeaderLen] ^= 0x01;
	TestEqual(TEXT("flipped tag byte -> empty"),
		FCryptoUtils::DecryptAES128GCM(TagFlip, Password).Num(), 0);

	TArray<uint8> SaltFlip = Blob; // header is AAD - altering it must fail authentication
	SaltFlip[10] ^= 0x01;
	TestEqual(TEXT("flipped header (salt) byte -> empty"),
		FCryptoUtils::DecryptAES128GCM(SaltFlip, Password).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationCryptoMalformedBlobTest,
	"Foundation.Security.Crypto.MalformedBlobRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationCryptoMalformedBlobTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString Password = TEXT("whatever-password");

	// Truncated v2 (shorter than header+tag) and a sub-32-byte non-v2 blob (the length that used
	// to wrap size()-32) must both fail cleanly.
	TArray<uint8> Blob = FCryptoUtils::EncryptAES128GCM(SamplePlaintext(), Password);
	TArray<uint8> Truncated(Blob.GetData(), 20);
	TestEqual(TEXT("truncated v2 -> empty"), FCryptoUtils::DecryptAES128GCM(Truncated, Password).Num(), 0);

	TArray<uint8> Tiny;
	Tiny.Init(0xAB, 31);
	TestEqual(TEXT("31-byte legacy-shaped garbage -> empty"),
		FCryptoUtils::DecryptAES128GCM(Tiny, Password).Num(), 0);
	TestEqual(TEXT("empty input -> empty"),
		FCryptoUtils::DecryptAES128GCM(TArray<uint8>(), Password).Num(), 0);

	// Iteration bounds: zero and absurd values in the header are refused before key derivation.
	TArray<uint8> ZeroIter = Blob;
	ZeroIter[6] = ZeroIter[7] = ZeroIter[8] = ZeroIter[9] = 0;
	TestEqual(TEXT("iterations=0 -> empty"), FCryptoUtils::DecryptAES128GCM(ZeroIter, Password).Num(), 0);

	TArray<uint8> HugeIter = Blob; // 0x7FFFFFFF iterations
	HugeIter[6] = 0xFF; HugeIter[7] = 0xFF; HugeIter[8] = 0xFF; HugeIter[9] = 0x7F;
	TestEqual(TEXT("absurd iteration count -> empty (CPU-DoS guard)"),
		FCryptoUtils::DecryptAES128GCM(HugeIter, Password).Num(), 0);
	return true;
}

// ---------------------------------------------------------------- legacy v1 fixture

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationCryptoLegacyV1FixtureTest,
	"Foundation.Security.Crypto.LegacyV1FixtureDecrypts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationCryptoLegacyV1FixtureTest::RunTest(const FString& Parameters)
{
	// Produced by the ORIGINAL v1 algorithm (AES-128-GCM; key = "legacy-pass" zero-padded to 16
	// bytes; a 16-byte IV was stored but - because upstream's SET_IVLEN ran before cipher
	// selection and silently failed - only its first 12 bytes were used). Layout: tag[16] |
	// iv[16] | ciphertext. If this test breaks, existing player wallets stop opening.
	static const uint8 FixtureBytes[] = {
		0x14, 0x7c, 0x13, 0xbe, 0x6f, 0xe3, 0xf3, 0x93, 0xfb, 0xde, 0x00, 0x26, 0xee, 0x85, 0x35, 0x5a,
		0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f,
		0x5e, 0x6c, 0x48, 0x4d, 0x10, 0xbf, 0xb8, 0x90, 0x71, 0x5a, 0xee, 0x41, 0x24, 0x31, 0xbf, 0x11,
		0xe2, 0x7a, 0x79, 0xaa, 0x9f, 0x7f, 0xff, 0x36, 0xb4, 0xcc, 0x39, 0xa9, 0xc5, 0x77, 0x57, 0xd6,
		0x29, 0x03, 0xef, 0xb6, 0xe8, 0x04, 0x18, 0x91, 0x69, 0xdf, 0xa6, 0x2e, 0x2a, 0x0b, 0xdb, 0xae,
		0x37, 0xf3, 0x67, 0x72, 0x02 };
	const TArray<uint8> Fixture(FixtureBytes, UE_ARRAY_COUNT(FixtureBytes));

	const char* Expected = "FoundationKit legacy v1 fixture plaintext 0123456789.";
	const TArray<uint8> ExpectedBytes(reinterpret_cast<const uint8*>(Expected),
		static_cast<int32>(FCStringAnsi::Strlen(Expected)));

	TestTrue(TEXT("v1 fixture decrypts under the original password"),
		FCryptoUtils::DecryptAES128GCM(Fixture, TEXT("legacy-pass")) == ExpectedBytes);
	TestEqual(TEXT("v1 fixture with the wrong password -> empty"),
		FCryptoUtils::DecryptAES128GCM(Fixture, TEXT("other-pass")).Num(), 0);

	TArray<uint8> Tampered = Fixture;
	Tampered[0] ^= 0x01; // tag byte
	TestEqual(TEXT("tampered v1 blob -> empty (tag is now actually checked)"),
		FCryptoUtils::DecryptAES128GCM(Tampered, TEXT("legacy-pass")).Num(), 0);
	return true;
}

// ---------------------------------------------------------------- base58

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationBase58StrictTest,
	"Foundation.Security.Base58.StrictDecoding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationBase58StrictTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	// Characters outside the alphabet must yield EMPTY, never fold into a different value.
	TestEqual(TEXT("'0' rejected"), FBase58::DecodeBase58(TEXT("0")).Num(), 0);
	TestEqual(TEXT("'O' rejected"), FBase58::DecodeBase58(TEXT("2O2")).Num(), 0);
	TestEqual(TEXT("'I' rejected"), FBase58::DecodeBase58(TEXT("I")).Num(), 0);
	TestEqual(TEXT("'l' rejected"), FBase58::DecodeBase58(TEXT("l")).Num(), 0);
	TestEqual(TEXT("space rejected"), FBase58::DecodeBase58(TEXT("a b")).Num(), 0);

	// Leading '1's are leading zero bytes.
	TestTrue(TEXT("'11' -> 0x00 0x00"), FBase58::DecodeBase58(TEXT("11")) == Bytes({ 0x00, 0x00 }));

	// Round trip a 32-byte value, including a leading zero byte.
	TArray<uint8> Value = SampleSeed();
	Value[0] = 0x00;
	const FString Encoded = FBase58::EncodeBase58(Value.GetData(), Value.Num());
	TestTrue(TEXT("32-byte round trip with leading zero"), FBase58::DecodeBase58(Encoded) == Value);
	return true;
}

// ---------------------------------------------------------------- account import + signing

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationAccountImportTest,
	"Foundation.Security.Account.StrictImport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationAccountImportTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;

	// A 64-zero-byte key is not an account.
	TArray<uint8> Zeros;
	Zeros.Init(0, 64);
	TestTrue(TEXT("all-zero key rejected"), FAccount::FromPrivateKey(Zeros).PublicKey.IsEmpty());

	// A real keypair imports, and the public half comes from the SEED, not from the input.
	// GenerateKeyPair writes into the buffers it is given - the OUT arrays must be pre-sized
	// (an empty array's GetData() is null and ed25519_create_keypair writes through it).
	TArray<uint8> Pub, Priv;
	Pub.SetNum(32);
	Priv.SetNum(64);
	FCryptoUtils::GenerateKeyPair(SampleSeed(), Pub, Priv);
	TestEqual(TEXT("generated private key is 64 bytes"), Priv.Num(), 64);

	const FAccount Imported = FAccount::FromPrivateKey(Priv);
	TestEqual(TEXT("imported public key matches the seed-derived one"),
		Imported.PublicKey, FBase58::EncodeBase58(Pub.GetData(), Pub.Num()));

	FAccount Signer = Imported;
	const TArray<uint8> Sig = Signer.Sign(SamplePlaintext());
	TestEqual(TEXT("imported account signs (64-byte signature)"), Sig.Num(), 64);

	// A mismatched public half (bytes 32..63) is the double-public-key oracle - refuse it.
	TArray<uint8> Mismatched = Priv;
	Mismatched[40] ^= 0xFF;
	TestTrue(TEXT("seed/public mismatch rejected"),
		FAccount::FromPrivateKey(Mismatched).PublicKey.IsEmpty());

	// A default (zero-seed) account must refuse to sign.
	FAccount ZeroAccount;
	TestEqual(TEXT("zero-seed account refuses to sign"), ZeroAccount.Sign(SamplePlaintext()).Num(), 0);
	return true;
}

// ---------------------------------------------------------------- wallet-level behaviour

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletImportRejectionTest,
	"Foundation.Security.Wallet.ImportRejectionLeavesWalletUntouched",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletImportRejectionTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	USolanaWallet* Wallet = NewObject<USolanaWallet>();

	TestNull(TEXT("garbage import returns null"),
		Wallet->ImportAccountFromPrivateKey(TEXT("definitely-not-a-key!!!")));
	TestEqual(TEXT("no account was registered"), Wallet->GetAccounts().Num(), 0);

	// And a valid key still imports.
	// GenerateKeyPair writes into the buffers it is given - the OUT arrays must be pre-sized
	// (an empty array's GetData() is null and ed25519_create_keypair writes through it).
	TArray<uint8> Pub, Priv;
	Pub.SetNum(32);
	Priv.SetNum(64);
	FCryptoUtils::GenerateKeyPair(SampleSeed(), Pub, Priv);
	const FString ValidKey = FBase58::EncodeBase58(Priv.GetData(), Priv.Num());
	UWalletAccount* Account = Wallet->ImportAccountFromPrivateKey(ValidKey);
	TestNotNull(TEXT("valid import returns an account"), Account);
	TestEqual(TEXT("exactly one account registered"), Wallet->GetAccounts().Num(), 1);
	if (Account)
	{
		TestEqual(TEXT("imported address matches the seed-derived public key"),
			Account->GetPublicKey(), FBase58::EncodeBase58(Pub.GetData(), Pub.Num()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletLockFailClosedTest,
	"Foundation.Security.Wallet.FailedSaveNeverDiscardsKeys",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletLockFailClosedTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	USolanaWallet* Wallet = NewObject<USolanaWallet>();
	FString Mnemonic;
	TestTrue(TEXT("mnemonic generated"), Wallet->GenerateMnemonic(Mnemonic));
	UWalletAccount* Account = Wallet->GenerateNewAccount();
	TestNotNull(TEXT("account generated"), Account);
	if (!Account)
	{
		return false;
	}
	TestEqual(TEXT("fresh account can sign"), Account->AccountData.Sign(SamplePlaintext()).Num(), 64);

	// No password, no save slot: the save inside LockWallet(true) MUST fail, the failure must
	// reach the caller through the return value (review pass 2), and the failed save must not
	// wipe the only in-memory copy of the keys (review P1a).
	TestFalse(TEXT("LockWallet(true) RETURNS the refused lock"), Wallet->LockWallet(true));
	TestFalse(TEXT("wallet refused to lock after a failed save"), Wallet->IsWalletLocked());
	TestEqual(TEXT("keys survived the refused lock"),
		Account->AccountData.Sign(SamplePlaintext()).Num(), 64);

	// SetPassword persists as part of its contract; with nowhere to save, it must say so (P1b).
	TestFalse(TEXT("SetPassword reports a failed save"), Wallet->SetPassword(TEXT("password123")));

	// An explicit LockWallet(false) still discards unsaved state on purpose.
	TestTrue(TEXT("LockWallet(false) returns success"), Wallet->LockWallet(false));
	TestTrue(TEXT("LockWallet(false) locks unconditionally"), Wallet->IsWalletLocked());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletWipeEmptiesTest,
	"Foundation.Security.Wallet.WipeLeavesNoGhostAccounts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletWipeEmptiesTest::RunTest(const FString& Parameters)
{
	USolanaWallet* Wallet = NewObject<USolanaWallet>();
	FString Mnemonic;
	Wallet->GenerateMnemonic(Mnemonic);
	Wallet->GenerateNewAccount();
	TestEqual(TEXT("one account before wipe"), Wallet->GetAccounts().Num(), 1);

	Wallet->WipeWallet();
	TestEqual(TEXT("no accounts after wipe"), Wallet->GetAccounts().Num(), 0);
	TestEqual(TEXT("no public keys after wipe"), Wallet->GetPublicKeys().Num(), 0);
	TestFalse(TEXT("wiped wallet is unlocked and empty, ready for a fresh create/import"),
		Wallet->IsWalletLocked());
	return true;
}

// ---------------------------------------------------------------- persistence (end to end)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletSaveReloadSignTest,
	"Foundation.Security.Persistence.V2SaveReloadUnlockSign",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletSaveReloadSignTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString Slot = UniqueSlot(TEXT("V2RoundTrip"));
	const FString Password = TEXT("round-trip-password-1");

	// Create: slot -> mnemonic -> account -> password (SetPassword persists as its contract).
	USolanaWallet* Wallet = NewObject<USolanaWallet>();
	TestTrue(TEXT("slot set"), Wallet->SetSaveSlotName(Slot));
	FString Mnemonic;
	TestTrue(TEXT("mnemonic generated"), Wallet->GenerateMnemonic(Mnemonic));
	UWalletAccount* Account = Wallet->GenerateNewAccount();
	if (!TestNotNull(TEXT("account generated"), Account)) { DeleteSlot(Slot); return false; }
	const FString Address = Account->GetPublicKey();
	TestTrue(TEXT("SetPassword persisted the wallet"), Wallet->SetPassword(Password));
	TestTrue(TEXT("save exists on disk"), Wallet->DoesWalletSaveExist());

	// The at-rest bytes are the v2 format (UWalletSaveData.Data starts with the FKW2 magic).
	{
		const UWalletSaveData* Raw = Cast<UWalletSaveData>(
			UGameplayStatics::LoadGameFromSlot(USolanaWalletManager::GetSlotNamePath(Slot), 0));
		if (TestNotNull(TEXT("raw save loads"), Raw))
		{
			TestTrue(TEXT("on-disk blob is v2 (FKW2)"), Raw->Data.Num() > 4
				&& Raw->Data[0] == 'F' && Raw->Data[1] == 'K' && Raw->Data[2] == 'W' && Raw->Data[3] == '2');
		}
	}

	// Reload into a COMPLETELY fresh wallet object, as a game restart would.
	USolanaWallet* Reloaded = NewObject<USolanaWallet>();
	TestTrue(TEXT("slot set on fresh wallet"), Reloaded->SetSaveSlotName(Slot));
	TestTrue(TEXT("fresh wallet with an existing save starts locked"), Reloaded->IsWalletLocked());

	FText FailReason;
	TestFalse(TEXT("wrong password refused"), Reloaded->UnlockWallet(TEXT("not-the-password"), FailReason));
	TestFalse(TEXT("wrong-password refusal carries a reason"), FailReason.IsEmpty());
	TestTrue(TEXT("still locked after the refusal"), Reloaded->IsWalletLocked());

	TestTrue(TEXT("correct password unlocks"), Reloaded->UnlockWallet(Password, FailReason));
	TestEqual(TEXT("mnemonic survived the reload"), Reloaded->GetMnemonicString(), Mnemonic);
	UWalletAccount* ReloadedAccount = Reloaded->GetAccountFromPublicKey(Address);
	if (TestNotNull(TEXT("account survived the reload"), ReloadedAccount))
	{
		// The signing-key reconstruction path: raw key bytes are not serialized, they must be
		// rebuilt from the base58 strings on unlock - and sign under the SAME address.
		TestEqual(TEXT("reloaded account signs (64-byte signature)"),
			ReloadedAccount->AccountData.Sign(SamplePlaintext()).Num(), 64);
		TestEqual(TEXT("address unchanged"), ReloadedAccount->GetPublicKey(), Address);
	}

	DeleteSlot(Slot);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletLegacyV1MigrationTest,
	"Foundation.Security.Persistence.LegacyV1WalletUnlocksAndMigrates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletLegacyV1MigrationTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString Slot = UniqueSlot(TEXT("LegacyV1"));
	const FString Password = TEXT("legacy-wallet-pass");

	// Build the save a PRE-PATCH build would have written: a serialized UWalletData encrypted
	// with the original v1 algorithm, wrapped in UWalletSaveData and saved to the slot.
	const FAccount Account = FAccount::FromSeed(SampleSeed());
	if (!TestFalse(TEXT("fixture account is valid"), Account.PublicKey.IsEmpty())) { return false; }
	{
		UWalletData* Legacy = NewObject<UWalletData>();
		Legacy->Accounts.Add(Account);
		Legacy->bLoaded = true;

		TArray<uint8> Serialized;
		FMemoryWriter MemWriter(Serialized);
		FObjectAndNameAsStringProxyArchive Ar(MemWriter, true);
		Ar.ArIsSaveGame = true;
		Legacy->Serialize(Ar);

		UWalletSaveData* SaveData = NewObject<UWalletSaveData>();
		SaveData->Data = EncryptLegacyV1(Serialized, Password);
		if (!TestTrue(TEXT("legacy encryption produced a blob"), SaveData->Data.Num() > 32)) { return false; }
		SaveData->PublicKeys.Add(Account.PublicKey);
		TestTrue(TEXT("legacy save written"), UGameplayStatics::SaveGameToSlot(
			SaveData, USolanaWalletManager::GetSlotNamePath(Slot), 0));
	}

	// A fresh wallet must open it: v1 decrypt path, deserialize, key reconstruction, signing.
	USolanaWallet* Wallet = NewObject<USolanaWallet>();
	TestTrue(TEXT("slot set"), Wallet->SetSaveSlotName(Slot));
	TestTrue(TEXT("legacy save detected -> starts locked"), Wallet->IsWalletLocked());

	FText FailReason;
	TestFalse(TEXT("legacy save refuses the wrong password"),
		Wallet->UnlockWallet(TEXT("wrong-pass"), FailReason));
	TestTrue(TEXT("legacy save unlocks under its original password"),
		Wallet->UnlockWallet(Password, FailReason));

	UWalletAccount* Opened = Wallet->GetAccountFromPublicKey(Account.PublicKey);
	if (TestNotNull(TEXT("legacy account present after unlock"), Opened))
	{
		TestEqual(TEXT("legacy account signs after reconstruction"),
			Opened->AccountData.Sign(SamplePlaintext()).Num(), 64);
	}

	// Re-save migrates the file to v2 in place; the migrated file reopens under the same password.
	TestTrue(TEXT("re-save succeeds"), Wallet->SaveWallet());
	{
		const UWalletSaveData* Raw = Cast<UWalletSaveData>(
			UGameplayStatics::LoadGameFromSlot(USolanaWalletManager::GetSlotNamePath(Slot), 0));
		if (TestNotNull(TEXT("migrated save loads"), Raw))
		{
			TestTrue(TEXT("re-saved blob is v2 (FKW2), no longer v1"), Raw->Data.Num() > 4
				&& Raw->Data[0] == 'F' && Raw->Data[1] == 'K' && Raw->Data[2] == 'W' && Raw->Data[3] == '2');
		}
	}
	USolanaWallet* Reopened = NewObject<USolanaWallet>();
	TestTrue(TEXT("slot set on post-migration wallet"), Reopened->SetSaveSlotName(Slot));
	TestTrue(TEXT("migrated wallet unlocks"), Reopened->UnlockWallet(Password, FailReason));
	UWalletAccount* Migrated = Reopened->GetAccountFromPublicKey(Account.PublicKey);
	if (TestNotNull(TEXT("account survived migration"), Migrated))
	{
		TestEqual(TEXT("migrated account still signs"),
			Migrated->AccountData.Sign(SamplePlaintext()).Num(), 64);
	}

	DeleteSlot(Slot);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletWipeLifecycleTest,
	"Foundation.Security.Persistence.WipeThenImportPersistsAndSigns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletWipeLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString Slot = UniqueSlot(TEXT("WipeLifecycle"));
	const FString Password = TEXT("post-wipe-password");

	USolanaWallet* Wallet = NewObject<USolanaWallet>();
	FString Mnemonic;
	Wallet->GenerateMnemonic(Mnemonic);
	UWalletAccount* Old = Wallet->GenerateNewAccount();
	if (!TestNotNull(TEXT("pre-wipe account generated"), Old)) { return false; }
	const FString OldAddress = Old->GetPublicKey();

	Wallet->WipeWallet();

	// The wipe must leave a COMPLETE empty wallet (review pass 2 P1): the state paths that
	// dereference the wallet data may not crash, and a fresh import must persist in the slot.
	TestTrue(TEXT("SetDerivationPath works after wipe (no null wallet data)"),
		Wallet->SetDerivationPath(USolanaWallet::GetDerivationPaths()[0]));

	TArray<uint8> Seed = SampleSeed();
	Seed[0] = 0xEE; // a different key than anything derived above
	TArray<uint8> Pub, Priv;
	Pub.SetNum(32);
	Priv.SetNum(64);
	FCryptoUtils::GenerateKeyPair(Seed, Pub, Priv);
	UWalletAccount* Imported = Wallet->ImportAccountFromPrivateKey(
		FBase58::EncodeBase58(Priv.GetData(), Priv.Num()));
	if (!TestNotNull(TEXT("post-wipe import succeeds"), Imported)) { return false; }
	const FString NewAddress = Imported->GetPublicKey();
	TestNotEqual(TEXT("imported address differs from the wiped one"), NewAddress, OldAddress);

	TestTrue(TEXT("slot set after wipe"), Wallet->SetSaveSlotName(Slot));
	TestTrue(TEXT("post-wipe wallet persists (SetPassword saves)"), Wallet->SetPassword(Password));
	TestTrue(TEXT("LockWallet(true) succeeds once the save can land"), Wallet->LockWallet(true));
	TestTrue(TEXT("wallet reports locked"), Wallet->IsWalletLocked());

	// Reload from disk and prove it signs under the NEW address, with no ghost of the old one.
	USolanaWallet* Reloaded = NewObject<USolanaWallet>();
	TestTrue(TEXT("slot set on fresh wallet"), Reloaded->SetSaveSlotName(Slot));
	FText FailReason;
	TestTrue(TEXT("reloaded wallet unlocks"), Reloaded->UnlockWallet(Password, FailReason));
	TestEqual(TEXT("exactly one account"), Reloaded->GetAccounts().Num(), 1);
	TestNull(TEXT("old address is gone"), Reloaded->GetAccountFromPublicKey(OldAddress));
	UWalletAccount* Final = Reloaded->GetAccountFromPublicKey(NewAddress);
	if (TestNotNull(TEXT("imported account survived save/reload"), Final))
	{
		TestEqual(TEXT("signs under the imported address"),
			Final->AccountData.Sign(SamplePlaintext()).Num(), 64);
	}

	DeleteSlot(Slot);
	return true;
}

// ---- storage boundary (review pass 3) ------------------------------------------------------

namespace
{
	/** Create a persisted wallet in Slot: mnemonic, one account, password set (== saved). */
	USolanaWallet* MakePersistedWallet(const FString& Slot, const FString& Password, FString& OutAddress)
	{
		USolanaWallet* Wallet = NewObject<USolanaWallet>();
		if (!Wallet->SetSaveSlotName(Slot)) { return nullptr; }
		FString Mnemonic;
		Wallet->GenerateMnemonic(Mnemonic);
		UWalletAccount* Account = Wallet->GenerateNewAccount();
		if (!Account) { return nullptr; }
		OutAddress = Account->GetPublicKey();
		if (!Wallet->SetPassword(Password)) { return nullptr; }
		return Wallet;
	}

	bool SlotExists(const FString& Slot)
	{
		return UGameplayStatics::DoesSaveGameExist(USolanaWalletManager::GetSlotNamePath(Slot), 0);
	}

	/** The at-rest encrypted blob of a slot (empty when absent), for byte-exact "unchanged" checks. */
	TArray<uint8> SlotBytes(const FString& Slot)
	{
		const UWalletSaveData* Raw = Cast<UWalletSaveData>(
			UGameplayStatics::LoadGameFromSlot(USolanaWalletManager::GetSlotNamePath(Slot), 0));
		return Raw ? Raw->Data : TArray<uint8>();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletSlotMoveTest,
	"Foundation.Security.Persistence.SlotMoveIsTransactional",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletSlotMoveTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString SlotA = UniqueSlot(TEXT("MoveA"));
	const FString SlotB = UniqueSlot(TEXT("MoveB"));
	const FString SlotC = UniqueSlot(TEXT("MoveC"));
	const FString SlotD = UniqueSlot(TEXT("MoveD"));
	const FString Password = TEXT("slot-move-password");
	ON_SCOPE_EXIT
	{
		USolanaWallet::StorageWriteOverride = nullptr;
		DeleteSlot(SlotA); DeleteSlot(SlotB); DeleteSlot(SlotC); DeleteSlot(SlotD);
	};

	FString Address;
	USolanaWallet* Wallet = MakePersistedWallet(SlotA, Password, Address);
	if (!TestNotNull(TEXT("persisted wallet created"), Wallet)) { return false; }

	// Happy move: the new file must exist BEFORE the old one goes, and the move reports truth.
	TestTrue(TEXT("move A->B succeeds"), Wallet->SetSaveSlotName(SlotB));
	TestTrue(TEXT("new slot exists after the move"), SlotExists(SlotB));
	TestFalse(TEXT("old slot deleted after the move"), SlotExists(SlotA));
	{
		USolanaWallet* Reloaded = NewObject<USolanaWallet>();
		FText FailReason;
		TestTrue(TEXT("slot set on fresh wallet"), Reloaded->SetSaveSlotName(SlotB));
		TestTrue(TEXT("moved wallet unlocks"), Reloaded->UnlockWallet(Password, FailReason));
		UWalletAccount* Account = Reloaded->GetAccountFromPublicKey(Address);
		if (TestNotNull(TEXT("account survived the move"), Account))
		{
			TestEqual(TEXT("moved wallet signs"), Account->AccountData.Sign(SamplePlaintext()).Num(), 64);
		}
	}

	// Collision: a DIFFERENT wallet already lives at C — the move must refuse, changing nothing.
	FString OtherAddress;
	USolanaWallet* Other = MakePersistedWallet(SlotC, TEXT("other-wallet-pass"), OtherAddress);
	if (!TestNotNull(TEXT("collision wallet created"), Other)) { return false; }
	TestFalse(TEXT("move B->C (occupied) refused"), Wallet->SetSaveSlotName(SlotC));
	TestEqual(TEXT("slot name unchanged after refusal"), Wallet->GetSaveSlotName(), SlotB);
	TestTrue(TEXT("our file untouched"), SlotExists(SlotB));
	TestTrue(TEXT("their file untouched"), SlotExists(SlotC));
	TestFalse(TEXT("wallet not locked by the refusal"), Wallet->IsWalletLocked());

	// Failed write: the re-save under the new name fails — full rollback, old file intact.
	USolanaWallet::StorageWriteOverride = [](USaveGame*, const FString&) { return false; };
	TestFalse(TEXT("move with failing write refused"), Wallet->SetSaveSlotName(SlotD));
	USolanaWallet::StorageWriteOverride = nullptr;
	TestEqual(TEXT("slot name rolled back"), Wallet->GetSaveSlotName(), SlotB);
	TestTrue(TEXT("old file survived the failed move"), SlotExists(SlotB));
	TestFalse(TEXT("no partial file at the target"), SlotExists(SlotD));
	UWalletAccount* Live = Wallet->GetAccountFromPublicKey(Address);
	if (TestNotNull(TEXT("account still present"), Live))
	{
		TestEqual(TEXT("keys survived the failed move"), Live->AccountData.Sign(SamplePlaintext()).Num(), 64);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletOuterMetadataTest,
	"Foundation.Security.Persistence.InjectedOuterKeyDiscardedOnUnlock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletOuterMetadataTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString Slot = UniqueSlot(TEXT("OuterInject"));
	const FString Password = TEXT("outer-inject-pass");
	ON_SCOPE_EXIT { DeleteSlot(Slot); };

	FString Address;
	USolanaWallet* Wallet = MakePersistedWallet(Slot, Password, Address);
	if (!TestNotNull(TEXT("persisted wallet created"), Wallet)) { return false; }

	// The attack: append an address to the UNAUTHENTICATED outer PublicKeys list. The AES-GCM
	// ciphertext (Data) is untouched, so the file still decrypts under the real password.
	TArray<uint8> AttackerSeed = SampleSeed();
	AttackerSeed[0] = 0xA7;
	const FString AttackerAddress = FAccount::FromSeed(AttackerSeed).PublicKey;
	{
		UWalletSaveData* Raw = Cast<UWalletSaveData>(
			UGameplayStatics::LoadGameFromSlot(USolanaWalletManager::GetSlotNamePath(Slot), 0));
		if (!TestNotNull(TEXT("raw save loads"), Raw)) { return false; }
		Raw->PublicKeys.Add(AttackerAddress);
		TestTrue(TEXT("tampered save written"), UGameplayStatics::SaveGameToSlot(
			Raw, USolanaWalletManager::GetSlotNamePath(Slot), 0));
	}

	USolanaWallet* Victim = NewObject<USolanaWallet>();
	TestTrue(TEXT("slot set"), Victim->SetSaveSlotName(Slot));
	TestTrue(TEXT("tampered save detected as a wallet -> locked"), Victim->IsWalletLocked());
	// While LOCKED the outer list is display metadata; the injected address may appear here.
	// What matters is what survives authentication:
	FText FailReason;
	TestTrue(TEXT("correct password unlocks"), Victim->UnlockWallet(Password, FailReason));
	TestEqual(TEXT("only the AUTHENTICATED account survives unlock"), Victim->GetAccounts().Num(), 1);
	TestNull(TEXT("injected address is gone"), Victim->GetAccountFromPublicKey(AttackerAddress));
	TestNotNull(TEXT("genuine account remains"), Victim->GetAccountFromPublicKey(Address));

	// Re-save must NOT launder the injected address into authenticated ciphertext.
	TestTrue(TEXT("re-save succeeds"), Victim->SaveWallet());
	USolanaWallet* Reloaded = NewObject<USolanaWallet>();
	TestTrue(TEXT("slot set on fresh wallet"), Reloaded->SetSaveSlotName(Slot));
	TestEqual(TEXT("outer metadata rewritten clean"), Reloaded->GetAccountsCount(), 1);
	TestTrue(TEXT("reloaded wallet unlocks"), Reloaded->UnlockWallet(Password, FailReason));
	TestEqual(TEXT("one account after the round trip"), Reloaded->GetAccounts().Num(), 1);
	TestNull(TEXT("injected address stayed gone"), Reloaded->GetAccountFromPublicKey(AttackerAddress));
	UWalletAccount* Account = Reloaded->GetAccountFromPublicKey(Address);
	if (TestNotNull(TEXT("genuine account survived"), Account))
	{
		TestEqual(TEXT("and still signs"), Account->AccountData.Sign(SamplePlaintext()).Num(), 64);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletWipeFailureTest,
	"Foundation.Security.Persistence.WipeFailsClosedOnDiskError",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletWipeFailureTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString Slot = UniqueSlot(TEXT("WipeFail"));
	ON_SCOPE_EXIT
	{
		USolanaWallet::StorageDeleteOverride = nullptr;
		DeleteSlot(Slot);
	};

	FString Address;
	USolanaWallet* Wallet = MakePersistedWallet(Slot, TEXT("wipe-fail-pass"), Address);
	if (!TestNotNull(TEXT("persisted wallet created"), Wallet)) { return false; }

	// The disk refuses the delete: the wipe must say so and leave EVERYTHING intact/retryable.
	USolanaWallet::StorageDeleteOverride = [](const FString&) { return false; };
	TestFalse(TEXT("WipeWallet reports the failed disk wipe"), Wallet->WipeWallet());
	TestTrue(TEXT("file still on disk"), SlotExists(Slot));
	TestEqual(TEXT("account survived the failed wipe"), Wallet->GetAccounts().Num(), 1);
	TestFalse(TEXT("mnemonic survived the failed wipe"), Wallet->GetMnemonicString().IsEmpty());
	UWalletAccount* Account = Wallet->GetAccountFromPublicKey(Address);
	if (TestNotNull(TEXT("account still registered"), Account))
	{
		TestEqual(TEXT("keys still sign - the wipe is retryable"),
			Account->AccountData.Sign(SamplePlaintext()).Num(), 64);
	}

	// Disk recovers: the retry completes and only NOW is anything destroyed.
	USolanaWallet::StorageDeleteOverride = nullptr;
	TestTrue(TEXT("retried wipe succeeds"), Wallet->WipeWallet());
	TestFalse(TEXT("file gone"), SlotExists(Slot));
	TestEqual(TEXT("no accounts after the wipe"), Wallet->GetAccounts().Num(), 0);
	TestTrue(TEXT("mnemonic gone"), Wallet->GetMnemonicString().IsEmpty());
	TestFalse(TEXT("wallet unlocked and empty"), Wallet->IsWalletLocked());
	return true;
}

// ---- state machine (review pass 4) ---------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletProbeErrorTest,
	"Foundation.Security.Persistence.ExistenceProbeErrorFailsClosed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletProbeErrorTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString Slot = UniqueSlot(TEXT("ProbeErr"));
	const FString SlotB = UniqueSlot(TEXT("ProbeErrB"));
	ON_SCOPE_EXIT
	{
		USolanaWallet::StorageExistsOverride = nullptr;
		DeleteSlot(Slot); DeleteSlot(SlotB);
	};

	FString Address;
	USolanaWallet* Wallet = MakePersistedWallet(Slot, TEXT("probe-err-pass"), Address);
	if (!TestNotNull(TEXT("persisted wallet created"), Wallet)) { return false; }
	UWalletTestProbe* Probe = NewObject<UWalletTestProbe>();
	Probe->BindTo(Wallet);

	// The storage layer cannot answer the existence question: a boolean probe read this as
	// "absent", skipped the delete, scrubbed memory, broadcast OnWalletWiped and returned true.
	USolanaWallet::StorageExistsOverride = [](const FString&) { return USolanaWallet::ESlotProbeResult::Error; };
	TestFalse(TEXT("wipe fails closed on a probe error"), Wallet->WipeWallet());
	TestEqual(TEXT("NO wipe broadcast on the refusal"), Probe->WipeCount, 0);
	TestFalse(TEXT("mnemonic untouched"), Wallet->GetMnemonicString().IsEmpty());
	TestEqual(TEXT("account untouched"), Wallet->GetAccounts().Num(), 1);
	UWalletAccount* Account = Wallet->GetAccountFromPublicKey(Address);
	if (TestNotNull(TEXT("account still registered"), Account))
	{
		TestEqual(TEXT("keys still sign"), Account->AccountData.Sign(SamplePlaintext()).Num(), 64);
	}

	// A slot change must also refuse on an unanswerable probe rather than misclassify the
	// persisted source as fresh and walk away from its durable file.
	TestFalse(TEXT("slot change fails closed on a probe error"), Wallet->SetSaveSlotName(SlotB));
	TestEqual(TEXT("slot name unchanged"), Wallet->GetSaveSlotName(), Slot);

	// Storage recovers: everything proceeds and only now does the broadcast fire.
	USolanaWallet::StorageExistsOverride = nullptr;
	TestTrue(TEXT("file was never touched"), SlotExists(Slot));
	TestTrue(TEXT("recovered wipe succeeds"), Wallet->WipeWallet());
	TestEqual(TEXT("exactly one wipe broadcast"), Probe->WipeCount, 1);
	TestFalse(TEXT("file gone after the real wipe"), SlotExists(Slot));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletAdoptionRefusalTest,
	"Foundation.Security.Persistence.AdoptionRefusedOverLiveKeys",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletAdoptionRefusalTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString Slot = UniqueSlot(TEXT("AdoptTarget"));
	ON_SCOPE_EXIT { DeleteSlot(Slot); };

	FString TargetAddress;
	USolanaWallet* Persisted = MakePersistedWallet(Slot, TEXT("adopt-target-pass"), TargetAddress);
	if (!TestNotNull(TEXT("target wallet persisted"), Persisted)) { return false; }

	// A LIVE unsaved wallet must not be able to point itself at that file: the old code set
	// bLocked over the resident mnemonic/keys, mixed both wallets' accounts, and a later wipe's
	// already-locked early-out left the mnemonic in memory while claiming the wallet was gone.
	USolanaWallet* Live = NewObject<USolanaWallet>();
	FString Mnemonic;
	Live->GenerateMnemonic(Mnemonic);
	UWalletAccount* LiveAccount = Live->GenerateNewAccount();
	if (!TestNotNull(TEXT("live account created"), LiveAccount)) { return false; }

	TestFalse(TEXT("adoption over live keys refused"), Live->SetSaveSlotName(Slot));
	TestFalse(TEXT("wallet not locked by the refusal"), Live->IsWalletLocked());
	TestEqual(TEXT("slot name unchanged"), Live->GetSaveSlotName(), FString());
	TestEqual(TEXT("mnemonic still present and honest"), Live->GetMnemonicString(), Mnemonic);
	TestEqual(TEXT("exactly the live account, no target stubs"), Live->GetAccounts().Num(), 1);
	TestEqual(TEXT("live keys still sign"), LiveAccount->AccountData.Sign(SamplePlaintext()).Num(), 64);

	// The legitimate path is untouched: an EMPTY wallet object adopts the slot, locked, with
	// display stubs — and a wipe of that LOCKED wallet scrubs and deletes for real.
	USolanaWallet* Fresh = NewObject<USolanaWallet>();
	TestTrue(TEXT("empty wallet adopts the slot"), Fresh->SetSaveSlotName(Slot));
	TestTrue(TEXT("adopted wallet is locked"), Fresh->IsWalletLocked());
	TestEqual(TEXT("one display stub"), Fresh->GetAccountsCount(), 1);
	TestTrue(TEXT("wipe of the locked wallet succeeds"), Fresh->WipeWallet());
	TestFalse(TEXT("file gone"), SlotExists(Slot));
	TestEqual(TEXT("stubs gone"), Fresh->GetAccounts().Num(), 0);
	TestTrue(TEXT("no mnemonic resident"), Fresh->GetMnemonicString().IsEmpty());
	TestFalse(TEXT("unlocked and empty after the wipe"), Fresh->IsWalletLocked());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FFoundationWalletManagerRekeyTest,
	"Foundation.Security.Persistence.ManagerRekeysOnSlotMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFoundationWalletManagerRekeyTest::RunTest(const FString& Parameters)
{
	using namespace FoundationSecurityTestHelpers;
	const FString SlotA = UniqueSlot(TEXT("MgrA"));
	const FString SlotB = UniqueSlot(TEXT("MgrB"));
	const FString SlotC = UniqueSlot(TEXT("MgrC"));
	const FString SlotD = UniqueSlot(TEXT("MgrD"));
	ON_SCOPE_EXIT { DeleteSlot(SlotA); DeleteSlot(SlotB); DeleteSlot(SlotC); DeleteSlot(SlotD); };

	// The manager's ClassWithin is GameInstance; no world is needed for the registry itself.
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	USolanaWalletManager* Manager = NewObject<USolanaWalletManager>(GI);
	const TMap<FString, USolanaWallet*>& Registered = Manager->GetAllRegisteredWallets();

	USolanaWallet* Wallet = Manager->GetOrCreateWallet(SlotA);
	if (!TestNotNull(TEXT("manager created the wallet"), Wallet)) { return false; }
	FString Mnemonic;
	Wallet->GenerateMnemonic(Mnemonic);
	Wallet->GenerateNewAccount();
	TestTrue(TEXT("persisted"), Wallet->SetPassword(TEXT("manager-move-pass")));
	const FString MnemonicA = Wallet->GetMnemonicString();
	const TArray<FString> KeysA = Wallet->GetPublicKeys();
	const TArray<uint8> FileA = SlotBytes(SlotA);
	TestTrue(TEXT("A has a non-empty file"), FileA.Num() > 0);

	// ---- Refusal 1 (review pass 5 P1): the target slot is REGISTERED but not yet SAVED. No file
	// exists at B, so the disk probes alone see a free slot, and the old rekey's TMap::Add would
	// have evicted B - leaving A and B both able to write B's file.
	USolanaWallet* WalletB = Manager->GetOrCreateWallet(SlotB);
	if (!TestNotNull(TEXT("manager created B"), WalletB)) { return false; }
	TestTrue(TEXT("B is a different object"), WalletB != Wallet);
	FString MnemonicSeedB;
	WalletB->GenerateMnemonic(MnemonicSeedB);
	WalletB->GenerateNewAccount();
	TestFalse(TEXT("B is live but UNSAVED (no file)"), SlotExists(SlotB));
	const FString MnemonicB = WalletB->GetMnemonicString();
	const TArray<FString> KeysB = WalletB->GetPublicKeys();
	TestEqual(TEXT("two registered wallets"), Manager->GetRegisteredWalletCount(), 2);

	TestFalse(TEXT("move onto a registered-but-unsaved wallet is REFUSED"), Wallet->SetSaveSlotName(SlotB));
	// Mappings unchanged.
	TestEqual(TEXT("A still registered at A"), Registered.FindRef(SlotA), Wallet);
	TestEqual(TEXT("B still registered at B"), Registered.FindRef(SlotB), WalletB);
	TestEqual(TEXT("still two registered wallets"), Manager->GetRegisteredWalletCount(), 2);
	// Objects unchanged.
	TestEqual(TEXT("A's slot name untouched"), Wallet->GetSaveSlotName(), SlotA);
	TestEqual(TEXT("B's slot name untouched"), WalletB->GetSaveSlotName(), SlotB);
	// Key state unchanged.
	TestEqual(TEXT("A's mnemonic untouched"), Wallet->GetMnemonicString(), MnemonicA);
	TestTrue(TEXT("A's keys untouched"), Wallet->GetPublicKeys() == KeysA);
	TestFalse(TEXT("A still unlocked"), Wallet->IsWalletLocked());
	TestEqual(TEXT("B's mnemonic untouched"), WalletB->GetMnemonicString(), MnemonicB);
	TestTrue(TEXT("B's keys untouched"), WalletB->GetPublicKeys() == KeysB);
	TestFalse(TEXT("B still unlocked"), WalletB->IsWalletLocked());
	// Files unchanged.
	TestTrue(TEXT("A's file byte-identical"), SlotBytes(SlotA) == FileA);
	TestFalse(TEXT("no file appeared at B"), SlotExists(SlotB));

	// ---- Refusal 2: an EMPTY registered wallet adopting a registered wallet's PERSISTED save.
	// The disk sees "adopt an existing file"; the registry sees a live owner. Adopting would
	// orphan B in the manager and leave two objects on one file.
	TestTrue(TEXT("B persisted"), WalletB->SetPassword(TEXT("manager-move-pass-b")));
	const TArray<uint8> FileB = SlotBytes(SlotB);
	TestTrue(TEXT("B has a non-empty file"), FileB.Num() > 0);
	USolanaWallet* WalletC = Manager->GetOrCreateWallet(SlotC);
	if (!TestNotNull(TEXT("manager created C"), WalletC)) { return false; }
	TestEqual(TEXT("three registered wallets"), Manager->GetRegisteredWalletCount(), 3);
	TestEqual(TEXT("C is empty"), WalletC->GetAccounts().Num(), 0);

	TestFalse(TEXT("adopting a registered wallet's save is REFUSED"), WalletC->SetSaveSlotName(SlotB));
	TestEqual(TEXT("A still at A"), Registered.FindRef(SlotA), Wallet);
	TestEqual(TEXT("B still at B"), Registered.FindRef(SlotB), WalletB);
	TestEqual(TEXT("C still at C"), Registered.FindRef(SlotC), WalletC);
	TestEqual(TEXT("still three registered wallets"), Manager->GetRegisteredWalletCount(), 3);
	TestEqual(TEXT("C's slot name untouched"), WalletC->GetSaveSlotName(), SlotC);
	TestEqual(TEXT("C adopted nothing"), WalletC->GetAccounts().Num(), 0);
	TestEqual(TEXT("C has no display keys"), WalletC->GetPublicKeys().Num(), 0);
	TestFalse(TEXT("C not locked by a half-adopt"), WalletC->IsWalletLocked());
	TestEqual(TEXT("B's mnemonic untouched after adopt attempt"), WalletB->GetMnemonicString(), MnemonicB);
	TestTrue(TEXT("B's keys untouched after adopt attempt"), WalletB->GetPublicKeys() == KeysB);
	TestFalse(TEXT("B still unlocked after adopt attempt"), WalletB->IsWalletLocked());
	TestTrue(TEXT("B's file byte-identical"), SlotBytes(SlotB) == FileB);
	TestTrue(TEXT("A's file byte-identical after adopt attempt"), SlotBytes(SlotA) == FileA);
	TestFalse(TEXT("no file appeared at C"), SlotExists(SlotC));

	// ---- A move to a FREE slot still rekeys (pass 4 behaviour): no stale A entry, D resolves to
	// the SAME object, GetOrCreateWallet(D) mints no duplicate, and the neighbours are untouched.
	TestTrue(TEXT("move A->D succeeds"), Wallet->SetSaveSlotName(SlotD));
	TestFalse(TEXT("old key gone from the registry"), Registered.Contains(SlotA));
	TestEqual(TEXT("new key maps to the same object"), Registered.FindRef(SlotD), Wallet);
	TestEqual(TEXT("GetOrCreateWallet(new) returns the SAME object"),
		Manager->GetOrCreateWallet(SlotD), Wallet);
	TestEqual(TEXT("no duplicate registration"), Manager->GetRegisteredWalletCount(), 3);
	TestEqual(TEXT("B unaffected by A's move"), Registered.FindRef(SlotB), WalletB);
	TestEqual(TEXT("C unaffected by A's move"), Registered.FindRef(SlotC), WalletC);
	TestTrue(TEXT("B's file unaffected by A's move"), SlotBytes(SlotB) == FileB);

	Manager->UnregisterWallet(Wallet);
	TestEqual(TEXT("unregister removes only the moved wallet"), Manager->GetRegisteredWalletCount(), 2);
	TestEqual(TEXT("B survives A's unregister"), Registered.FindRef(SlotB), WalletB);
	TestEqual(TEXT("C survives A's unregister"), Registered.FindRef(SlotC), WalletC);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
