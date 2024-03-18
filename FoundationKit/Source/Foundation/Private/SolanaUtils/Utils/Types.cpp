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
#include "SolanaUtils/Utils/Types.h"

FString FInstructionLog::GetLevelFirstLog() const
{
	TArray<uint32> Indexes;
	Logs.GenerateKeyArray(Indexes);

	const uint32* MinIndex = Algo::MinElement(Indexes);
	if (!MinIndex || !Logs.Contains(*MinIndex)) return TEXT("");

	FStringArray StringArray = Logs.FindChecked(*MinIndex);

	if (StringArray.IsEmpty()) return TEXT("");
	return StringArray[0];
}

void FInstructionLog::GetLevelLogs(TArray<FString>& LevelLogs) const
{
	TArray<FStringArray> StringArrays;
	Logs.GenerateValueArray(StringArrays);
	for (const auto& StringArray : StringArrays)
	{
		for (const FString& Log : StringArray)
		{
			LevelLogs.Add(Log);
		}	
	}
}

FString FLogsNotificationData::GetFirstInstructionProgramId() const
{
	if (ParsedLog.IsEmpty()) return TEXT("");
	const TSharedPtr<FInstructionLog> InstructionLog = ParsedLog[0];
	if (!ensureAlways(InstructionLog.IsValid())) return TEXT("");
		
	return InstructionLog->ProgramId;
}

TSet<FString> FLogsNotificationData::GetAllInstructionsProgramId() const
{
	TSet<FString> InstructionsProgramID;
	
	if (ParsedLog.IsEmpty()) return InstructionsProgramID;
	for (const TSharedPtr<FInstructionLog> InstructionLog : ParsedLog)
	{
		if (!ensureAlways(InstructionLog.IsValid())) continue;
		InstructionsProgramID.Add(InstructionLog->ProgramId);
	}
		
	return InstructionsProgramID;
}

FString FLogsNotificationData::GetFirstInstructionLog() const
{
	if (ParsedLog.IsEmpty()) return TEXT("");
	const TSharedPtr<FInstructionLog> InstructionLog = ParsedLog[0];
	if (!ensureAlways(InstructionLog.IsValid())) return TEXT("");
		
	return InstructionLog->GetLevelFirstLog();
}
