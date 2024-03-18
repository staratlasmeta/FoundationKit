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
#include "..\Public\FoundationSettings.h"

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarSolanaNetworkOverride(
	TEXT("Solana.NetworkOverride"),
	0,
	TEXT("NetworkOverride:\n")
	TEXT("<=0: off (use the one selected in project settings)\n")
	TEXT("  1: MainNetBeta\n")
	TEXT("  2: DevNet"),
	ECVF_Cheat);
#endif

ESolanaNetwork UFoundationSettings::GetNetwork() const
{
#if !UE_BUILD_SHIPPING
	const ESolanaNetwork Override = static_cast<ESolanaNetwork>(CVarSolanaNetworkOverride.GetValueOnAnyThread());
	if (Override != ESolanaNetwork::None)
	{
		return Override;
	}
#else
	return ESolanaNetwork::MainNetBeta;
#endif
	
	return Network;
}

FString UFoundationSettings::GetNetworkURL() const
{
	return NetworkURLs.FindChecked(GetNetwork());
}

FString UFoundationSettings::GetWebSocketURL() const
{
	return WebSocketURLs.FindChecked(GetNetwork());
}
