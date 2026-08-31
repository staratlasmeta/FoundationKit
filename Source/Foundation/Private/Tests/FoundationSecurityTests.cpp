// Automation tests for the 2026-08 wallet-security patches.
//
// Run from the editor: Tools -> Session Frontend -> Automation, filter "Foundation.Security".
// These pin every property the patch set claims, so a later "cleanup" cannot silently regress
// them: the v2 at-rest format round-trips and authenticates, the EXACT legacy v1 format still
// decrypts (fixture produced by the original algorithm: AES-128-GCM, key = raw password
// zero-padded to 16 bytes, effective IV = first 12 of the 16 stored bytes), strict base58,
// import validation, zero-key signing refusal, and the fail-closed lock/save paths.

#include "Misc/AutomationTest.h"

#include "Crypto/CryptoUtils.h"
#include "Crypto/Base58.h"
#include "SolanaUtils/Account.h"
#include "SolanaUtils/Utils/SolanaTypes.h"
#include "SolanaWallet.h"
#include "WalletAccount.h"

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

	// No password, no save slot: the save inside LockWallet(true) MUST fail, and the failed
	// save must not wipe the only in-memory copy of the keys (review P1a).
	Wallet->LockWallet(true);
	TestFalse(TEXT("wallet refused to lock after a failed save"), Wallet->IsWalletLocked());
	TestEqual(TEXT("keys survived the refused lock"),
		Account->AccountData.Sign(SamplePlaintext()).Num(), 64);

	// SetPassword persists as part of its contract; with nowhere to save, it must say so (P1b).
	TestFalse(TEXT("SetPassword reports a failed save"), Wallet->SetPassword(TEXT("password123")));

	// An explicit LockWallet(false) still discards unsaved state on purpose.
	Wallet->LockWallet(false);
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

#endif // WITH_DEV_AUTOMATION_TESTS
