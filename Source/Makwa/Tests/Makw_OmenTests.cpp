#include "Makw_OmenDirector.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMakw_OmenThresholdTest,
	"Makwa.Omen.GreedThreshold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMakw_OmenThresholdTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Generosity is quiet"), AMakw_OmenDirector::Makw_GetOmenTier(-1, 1, 3), 0);
	TestEqual(TEXT("Neutral is quiet"), AMakw_OmenDirector::Makw_GetOmenTier(0, 1, 3), 0);
	TestEqual(TEXT("Low greed enables subtle"), AMakw_OmenDirector::Makw_GetOmenTier(1, 1, 3), 1);
	TestEqual(TEXT("Greed two is still subtle"), AMakw_OmenDirector::Makw_GetOmenTier(2, 1, 3), 1);
	TestEqual(TEXT("Greed three enables severe"), AMakw_OmenDirector::Makw_GetOmenTier(3, 1, 3), 2);
	TestEqual(TEXT("Above severe threshold"), AMakw_OmenDirector::Makw_GetOmenTier(9, 1, 3), 2);
	TestEqual(TEXT("Custom subtle threshold"), AMakw_OmenDirector::Makw_GetOmenTier(1, 2, 5), 0);
	TestEqual(TEXT("Custom severe threshold"), AMakw_OmenDirector::Makw_GetOmenTier(4, 2, 5), 1);
	TestEqual(TEXT("Custom severe reached"), AMakw_OmenDirector::Makw_GetOmenTier(5, 2, 5), 2);
	TestEqual(TEXT("Invalid thresholds cannot enable neutral"), AMakw_OmenDirector::Makw_GetOmenTier(0, 0, 0), 0);
	TestEqual(TEXT("Inverted thresholds cannot enable severe early"), AMakw_OmenDirector::Makw_GetOmenTier(2, 3, 1), 0);
	return true;
}
#endif
