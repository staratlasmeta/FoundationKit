#pragma once

#include "Modules/ModuleManager.h"

class FLedgerWalletModule : public IModuleInterface
{
public:

	FLedgerWalletModule() : hidapiHandle(nullptr) {}

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	/** Handle to the test dll we will load */
	void* hidapiHandle;
};
