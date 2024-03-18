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

#include "CoreMinimal.h"
#include "FoundationSettings.generated.h"

UENUM()
enum class ESolanaNetwork : uint8
{
	None,
	MainNetBeta,
	DevNet,
	CustomNet,
	// add above
	Count UMETA(Hidden)
};

struct FDerivationSegments
{
	TArray<uint32> Segments;

	FDerivationSegments(const TArray<uint32>& Segments) : Segments(Segments) {}
	uint32 GetSegmentCount() const { return Segments.Num(); }
};

UCLASS(Config = Solana, DefaultConfig, BlueprintType, meta = (DisplayName = "Foundation Settings"))
class FOUNDATION_API UFoundationSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Gets the settings container name for the settings, either Project or Editor */
	virtual FName GetContainerName() const override { return TEXT("Project"); }
	/** Gets the category for the settings, some high level grouping like, Editor, Engine, Game...etc. */
	virtual FName GetCategoryName() const override { return TEXT("Solana"); }

	UFUNCTION(BlueprintPure)
	ESolanaNetwork GetNetwork() const;

	UFUNCTION(BlueprintCallable)
	void SetNetwork(ESolanaNetwork SolanaNetwork) { Network = SolanaNetwork; }

	UFUNCTION(BlueprintPure)
	FString GetNetworkURL() const;
	
	FString GetWebSocketURL() const;

	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Config)
	TMap<FString, FString> WalletDefaultDerivationPathString = {
		{ TEXT("Sollet"), TEXT("m/44'/501'/0'/0'") },
		{ TEXT("Phantom"), TEXT("m/44'/501'/0'/0'") },
		{ TEXT("Solflare"), TEXT("m/44'/501'/0'") },
		{ TEXT(""), TEXT("m/44'/501'") }
	};
	
	TMap<FString, FDerivationSegments> WalletDefaultDerivationPathSegments = {
		{ TEXT("m/44'/501'"), FDerivationSegments({44, 501})},
		{ TEXT("m/44'/501'/0'"), FDerivationSegments({44, 501, 0})},
		{ TEXT("m/44'/501'/0'/0'"), FDerivationSegments({44, 501, 0, 0})},
	};

	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Config)
	float HeartbeatRate = 20.0f;
	
protected:

	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Config)
	TMap<ESolanaNetwork, FString> NetworkURLs;

	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Config)
	TMap<ESolanaNetwork, FString> WebSocketURLs;
	
	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Config)
	ESolanaNetwork Network = ESolanaNetwork::DevNet;
};