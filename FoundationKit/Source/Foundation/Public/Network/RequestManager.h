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

#include "CoreMinimal.h"

struct FRequestData;

class FOUNDATION_API FRequestManager
{
public:

	static void SendRequest(TSharedPtr<FRequestData> RequestData);
	static void CancelRequest(TSharedPtr<FRequestData> RequestData);

private:
	static TArray<TSharedPtr<FRequestData>> PendingRequests;

	static void OnRequestCompleted(TSharedRef<FRequestData> RequestData, bool bSuccess, const FText& ResultText);
};
