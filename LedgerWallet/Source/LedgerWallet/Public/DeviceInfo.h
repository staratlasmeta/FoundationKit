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

struct LEDGERWALLET_API FDeviceInfo
{
	FString Path;
	
	/** Device Vendor ID */
	unsigned short VendorID = 0;
	
	/** Device Product ID */
	unsigned short ProductID = 0;
	
	/** Serial Number */
	FString SerialNumber = "";
	
	/** Manufacturer String */
	FString ManufacturerName = "";
	
	/** Product string */
	FString ProductName = "";

	FDeviceInfo() {}

	FDeviceInfo(struct hid_device_info* DeviceInfo);

	bool IsValid() const { return !Path.IsEmpty() && VendorID != 0 && ProductID != 0; }
	
	bool operator==(const FDeviceInfo& Other) const
	{
		return Path == Other.Path;
	}
	bool operator!=(const FDeviceInfo& Other) const
	{
		return !(*this == Other);
	}

	friend uint32 GetTypeHash(const FDeviceInfo& Other)
	{
		return GetTypeHash(Other.SerialNumber);
	}

	FString GetFullDeviceName() const { return ManufacturerName + " " + ProductName; }
};
