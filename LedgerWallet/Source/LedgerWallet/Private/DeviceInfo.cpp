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
#include "DeviceInfo.h"

#include "ThirdParty/hidapi/hidapi.h"

FDeviceInfo::FDeviceInfo(hid_device_info* DeviceInfo)
{
	if (!ensureAlways(!!DeviceInfo)) { return; }
	
	Path = FString(DeviceInfo->path);
	VendorID = DeviceInfo->vendor_id;
	ProductID = DeviceInfo->product_id;
	SerialNumber = WCHAR_TO_TCHAR(DeviceInfo->serial_number);
	ManufacturerName = WCHAR_TO_TCHAR(DeviceInfo->manufacturer_string);
	ProductName = WCHAR_TO_TCHAR(DeviceInfo->product_string);	
}