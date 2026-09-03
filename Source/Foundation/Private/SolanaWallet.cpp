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

Author: Daniele Calanna
Contributers: Riccardo Torrisi, Federico Arona
*/

#include "SolanaWallet.h"

#include "SolanaWalletManager.h"
#include "Kismet/GameplayStatics.h"
#include "PlatformFeatures.h"
#include "SaveGameSystem.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"

#include "Crypto/CryptoUtils.h"
#include "Crypto/FEd25519Bip39.h"

#include "WalletAccount.h"
#include "Network/RequestManager.h"
#include "Network/RequestUtils.h"
#include "SolanaUtils/Account.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsPlatformApplicationMisc.h"
#endif

TArray<uint32> FDerivationPath::GetDerivationPathSegments(uint32 Index)
{
	TArray<uint32> Result = Segments;
	if (Result.Num() > IncreasingIndex)
	{
		Result[IncreasingIndex] = Index;
	}
	return Result;
}

bool FDerivationPath::operator==(const FDerivationPath& Other) const
{
	return Segments == Other.Segments && DerivationPath.Equals(DerivationPath);
}

FText USolanaWallet::WalletLockedText = NSLOCTEXT("Foundation", "SolanaWallet_WalletLocked", "Wallet is locked.");
FText USolanaWallet::InvalidMnemonic = NSLOCTEXT("Foundation", "SolanaWallet_InvalidMnemonic", "Invalid Mnemonic.");

#if WITH_DEV_AUTOMATION_TESTS
TFunction<bool(const FString&)> USolanaWallet::StorageDeleteOverride;
TFunction<bool(USaveGame*, const FString&)> USolanaWallet::StorageWriteOverride;
TFunction<USolanaWallet::ESlotProbeResult(const FString&)> USolanaWallet::StorageExistsOverride;
#endif

bool USolanaWallet::DeleteSaveInSlot(const FString& SlotNamePath)
{
#if WITH_DEV_AUTOMATION_TESTS
	if (StorageDeleteOverride)
	{
		return StorageDeleteOverride(SlotNamePath);
	}
#endif
	return UGameplayStatics::DeleteGameInSlot(SlotNamePath, 0);
}

bool USolanaWallet::WriteSaveToSlot(USaveGame* SaveData, const FString& SlotNamePath)
{
#if WITH_DEV_AUTOMATION_TESTS
	if (StorageWriteOverride)
	{
		return StorageWriteOverride(SaveData, SlotNamePath);
	}
#endif
	return UGameplayStatics::SaveGameToSlot(SaveData, SlotNamePath, 0);
}

USolanaWallet::ESlotProbeResult USolanaWallet::ProbeSlot(const FString& SlotNamePath)
{
#if WITH_DEV_AUTOMATION_TESTS
	if (StorageExistsOverride)
	{
		return StorageExistsOverride(SlotNamePath);
	}
#endif
	ISaveGameSystem* SaveSystem = IPlatformFeaturesModule::Get().GetSaveGameSystem();
	if (!SaveSystem)
	{
		return ESlotProbeResult::Error;
	}
	switch (SaveSystem->DoesSaveGameExistWithResult(*SlotNamePath, 0))
	{
	case ISaveGameSystem::ESaveExistsResult::OK:
		return ESlotProbeResult::Exists;
	case ISaveGameSystem::ESaveExistsResult::Corrupt:
		// A corrupt file still OCCUPIES the slot: a collision check must see it and a wipe must
		// still delete it. Only true absence is Absent.
		return ESlotProbeResult::Exists;
	case ISaveGameSystem::ESaveExistsResult::DoesNotExist:
		return ESlotProbeResult::Absent;
	default:
		return ESlotProbeResult::Error;
	}
}

void USolanaWallet::NotifyManagerOfSlotChange(const FString& OldSlotName)
{
	if (USolanaWalletManager* Manager = GetTypedOuter<USolanaWalletManager>())
	{
		Manager->NotifyWalletSlotChanged(OldSlotName, this);
	}
}

USolanaWallet::USolanaWallet()
{
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		CurrentSaveData = NewObject<UWalletData>();
	}
}

bool USolanaWallet::SetSaveSlotName(FString NewSaveSlotName)
{
	if (IsWalletLocked()) { return false; }
	if (SaveSlotName == NewSaveSlotName) { return false; }
	if (NewSaveSlotName.IsEmpty()) { return false; }

	// Registry preflight (review pass 5 P1), before ANY disk or object-state mutation: if the
	// owning manager already maps NewSaveSlotName to a different live wallet, refuse. The disk
	// probes below cannot see a registered-but-unsaved wallet (no file yet), and adopting a
	// registered wallet's save would leave two objects able to write the same file.
	if (const USolanaWalletManager* Manager = GetTypedOuter<USolanaWalletManager>())
	{
		if (!Manager->CanRekeyWallet(NewSaveSlotName, this)) { return false; }
	}

	// Probe BOTH slots up front, with not-found kept distinct from storage error (review
	// pass 4): the boolean DoesSaveGameExist cannot tell "absent" from "the storage layer could
	// not answer", and misreading an errored probe as absence here either loses the durable
	// wallet (treating a persisted source as fresh) or overwrites a stranger's file. Any Error
	// aborts before ANY state — memory or disk — is touched.
	ESlotProbeResult OldProbe = ESlotProbeResult::Absent;
	if (!SaveSlotName.IsEmpty())
	{
		OldProbe = ProbeSlot(USolanaWalletManager::GetSlotNamePath(SaveSlotName));
		if (OldProbe == ESlotProbeResult::Error) { return false; }
	}
	const ESlotProbeResult NewProbe = ProbeSlot(USolanaWalletManager::GetSlotNamePath(NewSaveSlotName));
	if (NewProbe == ESlotProbeResult::Error) { return false; }

	if (OldProbe == ESlotProbeResult::Exists)
	{
		// MOVING a persisted wallet. Transactional (review pass 3 P1): write the new slot
		// first; only a successful write deletes the old file; a failed write rolls back with
		// nothing changed on disk.
		if (NewProbe == ESlotProbeResult::Exists)
		{
			// A different wallet already lives there. Refuse; overwriting would destroy it and
			// "adopting" it would strand this wallet's file under the old name.
			return false;
		}

		const FString OldSlotName = SaveSlotName;
		SaveSlotName = NewSaveSlotName;
		if (!SaveWallet())
		{
			SaveSlotName = OldSlotName;
			return false;
		}
		// The new file exists and decrypts under the current password before the old one goes.
		// A failed delete leaves a stale (still encrypted) copy behind, which is recoverable —
		// the opposite failure mode of the pre-pass-3 code — so it does not fail the move.
		if (!DeleteSaveInSlot(USolanaWalletManager::GetSlotNamePath(OldSlotName)))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("SetSaveSlotName: moved wallet to '%s' but could not delete the old save '%s'."),
				*NewSaveSlotName, *OldSlotName);
		}
		NotifyManagerOfSlotChange(OldSlotName);
		return true;
	}

	if (NewProbe == ESlotProbeResult::Exists)
	{
		// ADOPTING an existing save. Refuse when LIVE source state exists (review pass 4 P1):
		// the old code locked the object over a resident mnemonic and signing keys — reporting
		// locked while GetMnemonicString() still answered — and a subsequent wipe's
		// already-locked early-out then skipped scrubbing them. A caller opening another wallet
		// uses a fresh object (USolanaWalletManager::GetOrCreateWallet does exactly that).
		if (!Mnemonic.Mnemonic.IsEmpty() || Accounts.Num() > 0)
		{
			return false;
		}

		// Stage and validate BEFORE committing: the old order committed the name and bLocked,
		// then returned false on a corrupt file, leaving a half-adopted object.
		const UWalletSaveData* SaveData = Cast<UWalletSaveData>(
			UGameplayStatics::LoadGameFromSlot(USolanaWalletManager::GetSlotNamePath(NewSaveSlotName), 0));
		if (!IsValid(SaveData)) { return false; } // corrupt / foreign .sav — adopt nothing

		const FString OldSlotName = SaveSlotName;
		SaveSlotName = NewSaveSlotName;
		bLocked = true;
		// Display metadata ONLY until the password authenticates it — see UnlockWallet's
		// authenticated rebuild.
		PublicKeys = SaveData->PublicKeys;
		for (const auto& PublicKey : PublicKeys)
		{
			UWalletAccount* Account = NewObject<UWalletAccount>(this);
			Account->AccountData.PublicKey = PublicKey;
			Accounts.Add(PublicKey, Account);
		}
		NotifyManagerOfSlotChange(OldSlotName);
		return true;
	}

	// A fresh slot with nothing on disk: just take the name.
	const FString OldSlotName = SaveSlotName;
	SaveSlotName = NewSaveSlotName;
	bLocked = false;
	NotifyManagerOfSlotChange(OldSlotName);
	return true;
}

bool USolanaWallet::DoesWalletSaveExist() const
{
	return UGameplayStatics::DoesSaveGameExist(USolanaWalletManager::GetSlotNamePath(SaveSlotName), 0);
}

bool USolanaWallet::GenerateMnemonic(FString& MnemonicString)
{
	if (IsWalletLocked())
	{
		MnemonicString = TEXT("");
		return false;
	}

	// If we already have a mnemonic or the wallet exists on disk we don't generate a new mnemonic.
	if (!Mnemonic.Mnemonic.IsEmpty())
	{
		MnemonicString = Mnemonic.Mnemonic;
		return false;
	}

	InitMnemonic(FMnemonic(24));
	MnemonicString = Mnemonic.Mnemonic;
	return true;
}

bool USolanaWallet::RestoreMnemonic(FString InMnemonic, FText& FailReason)
{
	FailReason = FText::GetEmpty();
	if (IsWalletLocked())
	{
		FailReason = WalletLockedText;
		return false;
	}

	// If we already have a mnemonic or the wallet exists on disk we don't restore a mnemonic.
	if (!Mnemonic.Mnemonic.IsEmpty())
	{
		FailReason = InvalidMnemonic;
		return false;
	}

	if (!IsMnemonicValid(InMnemonic))
	{
		FailReason = InvalidMnemonic;
		return false;
	}

	InitMnemonic(InMnemonic);
	return true;
}

bool USolanaWallet::IsMnemonicValid(FString Mnemonic)
{
	return FMnemonic::IsMnemonic(Mnemonic);
}

FString USolanaWallet::GetMnemonicString() const
{
	return Mnemonic.Mnemonic;
}

bool USolanaWallet::SetPassword(FString NewPassword)
{
	if (IsWalletLocked())
	{
		return false;
	}

	// A wallet encrypted under an empty password has an all-zero key: plaintext on disk (F2 in the
	// 2026-08 audit). Eight is a floor, not a recommendation; the PBKDF2 in CryptoUtils does the
	// stretching, but no stretching helps an empty string.
	if (NewPassword.Len() < 8)
	{
		return false;
	}

	CurrentPassword = NewPassword;

	// Persist under the new password, and TELL THE CALLER if that failed - otherwise a failed
	// password change leaves the file on disk encrypted under the OLD password while this
	// reports success (review P1b). The new password stays set in memory so a caller can fix
	// the underlying problem (e.g. set a save slot) and save again.
	return SaveWallet();
}

bool USolanaWallet::SaveWallet()
{
	if (SaveSlotName.IsEmpty()) { return false; }
	if (IsWalletLocked()) { return false; }
	if (!IsValid(CurrentSaveData)) { return false; }

	CurrentSaveData->bLoaded = true;

	CurrentSaveData->Accounts.Empty();
	for (auto& [PublicKey, Account] : Accounts)
	{
		CurrentSaveData->Accounts.Add(Account->AccountData);
	}

	if (CurrentPassword.IsEmpty())
	{
		// Reachable from SetSaveSlotName / LockWallet(true) / Blueprint before SetPassword. Never
		// write a wallet that is encrypted under the all-zero key.
		return false;
	}
	UWalletSaveData* SaveData = NewObject<UWalletSaveData>();

	FMemoryWriter MemWriter(SaveData->Data);

	FObjectAndNameAsStringProxyArchive Ar(MemWriter, true);
	Ar.ArIsSaveGame = true;

	CurrentSaveData->Serialize(Ar);
	SaveData->Data = FCryptoUtils::EncryptAES128GCM(SaveData->Data, CurrentPassword);
	if (SaveData->Data.Num() == 0)
	{
		// Encryption failed (RNG / KDF / cipher). Writing an empty file would destroy the wallet.
		return false;
	}
	SaveData->PublicKeys = PublicKeys;
	return WriteSaveToSlot(SaveData, USolanaWalletManager::GetSlotNamePath(SaveSlotName));
}

bool USolanaWallet::UnlockWallet(FString Password, FText& FailReason)
{
	FailReason = FText::GetEmpty();
	
	if (!IsWalletLocked())
	{
		if (CurrentPassword != Password)
		{
			FailReason = NSLOCTEXT("Foundation", "SolanaWallet_UnlockWallet_WrongPassword", "Wrong Password.");
		}
		
		return CurrentPassword == Password;
	}

	if (!DoesWalletSaveExist())
	{
		FailReason = NSLOCTEXT("Foundation", "SolanaWallet_UnlockWallet_MissingSaveSlot", "Missing Wallet Save File.");
		return false;
	}

	UWalletSaveData* SaveData = Cast<UWalletSaveData>(UGameplayStatics::LoadGameFromSlot(USolanaWalletManager::GetSlotNamePath(SaveSlotName), 0));
	if (!IsValid(SaveData)) // a corrupt or foreign .sav is a user-facing error, not an ensure
	{
		FailReason = NSLOCTEXT("Foundation", "SolanaWallet_UnlockWallet_InvalidData", "Invalid Data.");
		return false;
	}

	SaveData->Data = FCryptoUtils::DecryptAES128GCM(SaveData->Data, Password);
	if (SaveData->Data.Num() == 0)
	{
		// Authenticated decryption failed: wrong password, or the file was tampered with.
		FailReason = NSLOCTEXT("Foundation", "SolanaWallet_UnlockWallet_InvalidPassword", "Invalid Password");
		return false;
	}

	FMemoryReader MemReader(SaveData->Data);

	FObjectAndNameAsStringProxyArchive Ar(MemReader, true);
	Ar.ArIsSaveGame = true;

	UWalletData* WalletSaveData = NewObject<UWalletData>();
	WalletSaveData->Serialize(Ar);
	if (!WalletSaveData->bLoaded)
	{
		FailReason = NSLOCTEXT("Foundation", "SolanaWallet_UnlockWallet_InvalidPassword", "Invalid Password");
		return false;
	}

	CurrentPassword = Password;
	CurrentSaveData = WalletSaveData;

	// Rebuild the account map EXCLUSIVELY from the authenticated (AES-GCM-verified) wallet
	// data. The outer UWalletSaveData::PublicKeys list sits outside the ciphertext, so it is
	// attacker-writable in this plugin's file-tampering threat model; the stubs SetSaveSlotName
	// creates from it are locked-DISPLAY metadata only. Before this rebuild, an injected outer
	// address survived unlock inside `Accounts` and the next SaveWallet() laundered it into the
	// authenticated ciphertext for good (PR #5 review pass 3 P1). Pre-unlock stub objects for
	// GENUINE accounts are reused so UI references stay valid; everything else is dropped.
	TMap<FString, UWalletAccount*> PreUnlockStubs = MoveTemp(Accounts);
	Accounts.Empty();

	PublicKeys.Empty();
	for (int32 i = 0; i < CurrentSaveData->Accounts.Num(); ++i)
	{
		// Only the base58 strings are UPROPERTY(SaveGame); the raw key byte arrays come back from
		// the archive as the constructor's zeros. Without this, every account signs with an
		// all-zero seed after a restart (F5 in the 2026-08 audit). Rebuild the bytes from the
		// strings, keeping the saved name / derivation index.
		FAccount& AccountData = CurrentSaveData->Accounts[i];
		if (!AccountData.PrivateKey.IsEmpty())
		{
			FAccount Rebuilt = FAccount::FromPrivateKey(AccountData.PrivateKey);
			Rebuilt.Name = AccountData.Name;
			Rebuilt.GenIndex = AccountData.GenIndex;
			AccountData = Rebuilt;
		}
		else if (!AccountData.PublicKey.IsEmpty())
		{
			FAccount Rebuilt = FAccount::FromPublicKey(AccountData.PublicKey);
			Rebuilt.Name = AccountData.Name;
			Rebuilt.GenIndex = AccountData.GenIndex;
			AccountData = Rebuilt;
		}
		const FString& PublicKey = AccountData.PublicKey;
		if (PublicKey.IsEmpty())
		{
			continue; // an authenticated entry with no address is unusable; never register it
		}
		UWalletAccount* Account;
		if (UWalletAccount* const* AccountPtr = PreUnlockStubs.Find(PublicKey))
		{
			Account = *AccountPtr;
		}
		else
		{
			Account = NewObject<UWalletAccount>(this);
		}
		Accounts.Add(PublicKey, Account);
		Account->AccountData = AccountData;
		PublicKeys.Add(Account->AccountData.PublicKey);
	}

	Mnemonic = WalletSaveData->Mnemonic;
	OnMnemonicUpdated.Broadcast(Mnemonic.Mnemonic);

	bLocked = false;
	OnWalletUnlocked.Broadcast(this);

	return true;
}

bool USolanaWallet::LockWallet(bool bSaveWallet)
{
	if (IsWalletLocked()) { return true; }

	if (bSaveWallet)
	{
		// Fail CLOSED. Locking clears the mnemonic and every private key below; if the save did
		// not actually land (no password yet, no slot, RNG/KDF/cipher/disk failure) that wipe
		// destroys the only copy of the keys (review P1a). Refuse to lock instead - the return
		// value tells the caller directly (review pass 2), and IsWalletLocked() agrees. An
		// explicit LockWallet(false) remains the way to deliberately discard unsaved state.
		if (!SaveWallet())
		{
			return false;
		}
	}

	if (IsValid(CurrentSaveData))
	{
		CurrentSaveData->MarkAsGarbage();
		CurrentSaveData = nullptr;
	}

	CurrentPassword.Empty();

	Mnemonic = FMnemonic();

	for (auto& [PublicKey, Account] : Accounts)
	{
		// TODO Account->TokenAccounts.Empty();
		Account->AccountData = FAccount::FromPublicKey(PublicKey);
	}

	bLocked = true;
	OnWalletLocked.Broadcast(this);
	return true;
}

bool USolanaWallet::WipeWallet()
{
	// The DISK wipe comes first, and any failure aborts before anything in memory is touched:
	// a permissions/I-O failure must leave the wallet fully intact and the wipe retryable, not
	// broadcast success over a recoverable file (review pass 3 P1). The existence probe keeps
	// "absent" distinct from "the storage layer could not answer" — a boolean probe treated an
	// errored lookup as absence and skipped the delete while still reporting success (review
	// pass 4 P1). Error = return false with NOTHING mutated and NO broadcast.
	if (!SaveSlotName.IsEmpty())
	{
		switch (ProbeSlot(USolanaWalletManager::GetSlotNamePath(SaveSlotName)))
		{
		case ESlotProbeResult::Error:
			return false;
		case ESlotProbeResult::Exists:
			if (!DeleteSaveInSlot(USolanaWalletManager::GetSlotNamePath(SaveSlotName)))
			{
				return false;
			}
			break;
		case ESlotProbeResult::Absent:
			break;
		}
	}

	// FULL scrub, inline — deliberately NOT via LockWallet(false): its already-locked early-out
	// would skip clearing a resident mnemonic/password on a wallet that is bLocked (found by the
	// pass-4-prompted state sweep). Account objects are scrubbed before the map is emptied
	// because external references (UI) may still hold them; a wiped wallet must leave no key
	// material reachable anywhere.
	for (auto& [PublicKey, Account] : Accounts)
	{
		Account->AccountData = FAccount();
	}
	Accounts.Empty();
	PublicKeys.Empty();
	Mnemonic = FMnemonic();
	CurrentPassword.Empty();
	if (IsValid(CurrentSaveData))
	{
		CurrentSaveData->MarkAsGarbage();
	}
	// Rebuild the COMPLETE empty-wallet state, exactly as the constructor does (review pass 2
	// P1: a null CurrentSaveData made SaveWallet always fail and three paths deref null).
	CurrentSaveData = NewObject<UWalletData>();
	bLocked = false;
	OnWalletWiped.Broadcast(this);
	return true;
}

bool USolanaWallet::IsWalletLocked() const
{
	return bLocked;
}

bool USolanaWallet::SetDerivationPath(const FDerivationPath& DerivationPath)
{
	if (IsWalletLocked()) { return false; }

	CurrentSaveData->SelectedDerivationPath = DerivationPath;
	return true;
}

TArray<FDerivationPath> USolanaWallet::GetDerivationPaths()
{
	static FDerivationPath FirstDerivationPath("m/44'/501'/0'", {44, 501, 0});
	static FDerivationPath SecondDerivationPath("m/44'/501'/0'/0'", {44, 501, 0, 0});
	static TArray<FDerivationPath> DerivationPaths = {
		FirstDerivationPath,
		SecondDerivationPath
	};
	return DerivationPaths;
}

bool USolanaWallet::GetAccountsFromPath(FDerivationPath Path, int32 NumAccounts, TArray<FAccount>& OutAccounts) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(USolanaWallet::GetAccountsFromPath)

	OutAccounts.Empty(NumAccounts);
	OutAccounts.AddDefaulted(NumAccounts);

	if (Mnemonic.Mnemonic.IsEmpty()) { return false; }

	ParallelFor(NumAccounts, [&](int32 Index)
	{
		FEd25519Bip39 Keypair(Mnemonic.DeriveSeed());
		OutAccounts[Index] = FAccount::FromSeed(Keypair.DeriveAccountPath(Path.GetDerivationPathSegments(Index)));
		OutAccounts[Index].GenIndex = Index;
	});

	return true;
}

UWalletAccount* USolanaWallet::GetAccountFromGenIndex(int32 GenIndex) const
{
	if (GenIndex < 0)
	{
		return nullptr;
	}
	for (auto& [PublicKey, Account] : Accounts)
	{
		if (Account->AccountData.GenIndex == GenIndex)
		{
			return Account;
		}
	}
	return nullptr;
}

UWalletAccount* USolanaWallet::GenerateAccountFromGenIndex(int32 GenIndex)
{
	UWalletAccount* Account = GetAccountFromGenIndex(GenIndex);
	if (Account)
	{
		return Account;
	}
	Account = NewObject<UWalletAccount>(this);
	FEd25519Bip39 keypair(Mnemonic.DeriveSeed());
	FAccount AccountData = FAccount::FromSeed(keypair.DeriveAccountPath(CurrentSaveData->SelectedDerivationPath.GetDerivationPathSegments(GenIndex)));
	AccountData.Name = FString::Printf(TEXT("Wallet %i"), Accounts.Num() + 1);
	AccountData.GenIndex = GenIndex;
	Account->AccountData = AccountData;
	Accounts.Add(AccountData.PublicKey, Account);
	PublicKeys.Add(Account->AccountData.PublicKey);
	return Account;
}

uint32 USolanaWallet::GetNextAccountIndexToGenerate() const
{
	if (Mnemonic.Mnemonic.IsEmpty())
	{
		return 0;
	}

	if (Accounts.Num() == 0)
	{
		return 0;
	}

	TArray<uint32> GeneratedIndices;
	for (auto& [PublicKey, Account] : Accounts)
	{
		GeneratedIndices.AddUnique(Account->AccountData.GenIndex);
	}
	GeneratedIndices.Sort();
	for (int32 i = 0; i < GeneratedIndices.Num() - 1; ++i)
	{
		if (GeneratedIndices[i] + 1 < GeneratedIndices[i + 1])
		{
			return GeneratedIndices[i] + 1;
		}
	}
	return GeneratedIndices[GeneratedIndices.Num() - 1] + 1;
}

UWalletAccount* USolanaWallet::GenerateNewAccount()
{
	if (IsWalletLocked()) { return nullptr; }
	return GenerateAccountFromGenIndex(GetNextAccountIndexToGenerate());
}

UWalletAccount* USolanaWallet::ImportAccountFromPrivateKey(FString PrivateKey)
{
	PrivateKey.RemoveSpacesInline();
	UWalletAccount* Account = NewObject<UWalletAccount>(this);

	TArray<uint8> byteKey = FAccount::FStringToByteKey(PrivateKey);
	if( byteKey.Num() == PrivateKeySize )
	{
		Account->AccountData = FAccount::FromPrivateKey(byteKey);
	}
	else
	{
		Account->AccountData = FAccount::FromPrivateKey(PrivateKey);
	}

	// A rejected key (wrong length, non-base58, seed/public mismatch) comes back as an empty
	// FAccount. Registering it anyway used to add a keyless account under an empty public key -
	// the import LOOKED like it did nothing while corrupting the wallet's account map (review
	// P2). Refuse instead; callers get null and the wallet state is untouched.
	if (Account->AccountData.PublicKey.IsEmpty())
	{
		return nullptr;
	}

	Accounts.Add(Account->AccountData.PublicKey, Account);
	PublicKeys.Add(Account->AccountData.PublicKey);
	return Account;
}

UWalletAccount* USolanaWallet::ImportAccountFromPublicKey(FString PublicKey)
{
	UWalletAccount* Account = NewObject<UWalletAccount>(this);
	Account->AccountData = FAccount::FromPublicKey(PublicKey);
	Accounts.Add(PublicKey, Account);
	PublicKeys.Add(PublicKey);
	return Account;
}

void USolanaWallet::RemoveAccount(UWalletAccount* Account)
{
	if (!ensureAlways(IsValid(Account)))
	{
		return;
	}
	
	Accounts.Remove(Account->AccountData.PublicKey);
	PublicKeys.Remove(Account->AccountData.PublicKey);
}

void USolanaWallet::RemoveAllAccounts()
{
	for (UWalletAccount* Account : GetAccounts())
	{
		RemoveAccount(Account);
	}
}

TArray<UWalletAccount*> USolanaWallet::GetAccounts() const
{
	TArray<UWalletAccount*> Output;
	Accounts.GenerateValueArray(Output);
	return Output;
}

int32 USolanaWallet::GetAccountsCount() const
{
	if (!IsWalletLocked())
	{
		return Accounts.Num();
	}
	else
	{
		return PublicKeys.Num();
	}
}

UWalletAccount* USolanaWallet::GetAccountFromPublicKey(FString PublicKey) const
{
	if (UWalletAccount* const* AccountPtr = Accounts.Find(PublicKey))
	{
		return *AccountPtr;
	}
	return nullptr;
}

void USolanaWallet::UpdateAccounts()
{
	if (IsWalletLocked())
    {
    	return;
    }

	FRequestData* Request = FRequestUtils::RequestMultipleAccounts(GetPublicKeys());
	TArray<UWalletAccount*> CurrentAccounts = GetAccounts();
	Request->Callback.BindLambda([this, CurrentAccounts](const FJsonObject& JsonResponse)
	{
		const TArray<FAccountInfoJson> Response = FRequestUtils::ParseMultipleAccountsResponse(JsonResponse);
		for (int32 Index = 0; Index < Response.Num(); ++Index)
		{
			const FAccountInfoJson& AccountInfoJson = Response[Index];
			CurrentAccounts[Index]->UpdateFromAccountInfoJson(AccountInfoJson);
		}
		OnAccountsUpdated.Broadcast();
	});
	FRequestManager::SendRequest(Request);
}

void USolanaWallet::UpdateTokenAccounts()
{
	if (IsWalletLocked())
	{
		return;
	}

	for (UWalletAccount* Account : GetAccounts())
	{
		Account->UpdateTokenAccounts();
	}
}

void USolanaWallet::ClipboardCopy(FString String)
{
#if PLATFORM_WINDOWS
	FPlatformApplicationMisc::ClipboardCopy(*String);
#endif
}

void USolanaWallet::InitMnemonic(const FMnemonic& InMnemonic)
{
	Mnemonic = InMnemonic;
	PublicKeys.Empty();
	Accounts.Empty();
	CurrentSaveData->Mnemonic = Mnemonic.Mnemonic;
	SetDerivationPath(GetDerivationPaths()[0]);
	OnMnemonicUpdated.Broadcast(Mnemonic.Mnemonic);
}
