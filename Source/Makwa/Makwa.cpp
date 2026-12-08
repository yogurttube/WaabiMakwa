// Copyright Epic Games, Inc. All Rights Reserved.

#include "Makwa.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "Scalability.h"

namespace
{
	void ApplyLaptopPreset()
	{
		Scalability::FQualityLevels Quality = Scalability::GetQualityLevels();
		Quality.ResolutionQuality = Quality.ResolutionQuality > 0.0f
			? FMath::Min(Quality.ResolutionQuality, 83.333f) : 83.333f;
		Quality.ShadowQuality = FMath::Min(Quality.ShadowQuality, 1);
		Quality.PostProcessQuality = FMath::Min(Quality.PostProcessQuality, 1);
		Quality.EffectsQuality = FMath::Min(Quality.EffectsQuality, 1);
		Scalability::SetQualityLevels(Quality);

		if (IConsoleVariable* MaxFPS = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
		{
			const float CurrentLimit = MaxFPS->GetFloat();
			MaxFPS->Set(CurrentLimit > 0.0f ? FMath::Min(CurrentLimit, 30.0f) : 30.0f, ECVF_SetByCommandline);
		}
		UE_LOG(LogMakwa, Display, TEXT("Laptop preset applied for this session."));
	}
}

class FMakwaGameModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		if (!GIsEditor && !IsRunningCommandlet() && !IsRunningDedicatedServer() &&
			FParse::Param(FCommandLine::Get(), TEXT("MakwLaptop")))
		{
			PresetHandle = FCoreDelegates::OnFEngineLoopInitComplete.AddStatic(&ApplyLaptopPreset);
		}
	}

	virtual void ShutdownModule() override
	{
		FCoreDelegates::OnFEngineLoopInitComplete.Remove(PresetHandle);
	}

private:
	FDelegateHandle PresetHandle;
};

IMPLEMENT_PRIMARY_GAME_MODULE(FMakwaGameModule, Makwa, "Makwa");

DEFINE_LOG_CATEGORY(LogMakwa)
