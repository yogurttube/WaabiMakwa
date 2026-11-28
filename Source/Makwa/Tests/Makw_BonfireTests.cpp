#include "Makw_BonfireComponent.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMakw_BonfireInteractionTest,
	"Makwa.Bonfire.InteractionSequence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMakw_BonfireInteractionTest::RunTest(const FString& Parameters)
{
	UMakw_BonfireComponent* Bonfire = NewObject<UMakw_BonfireComponent>();
	UMakw_BonfireComponent* Other = NewObject<UMakw_BonfireComponent>();

	TestTrue(TEXT("First interaction saves"), Bonfire->Makw_ResolveBonfireInteraction(false) == EMakw_BonfireAction::Save);
	TestTrue(TEXT("Second interaction sits"), Bonfire->Makw_ResolveBonfireInteraction(false) == EMakw_BonfireAction::Sit);
	TestTrue(TEXT("Resting interaction stands"), Bonfire->Makw_ResolveBonfireInteraction(true) == EMakw_BonfireAction::Stand);
	TestTrue(TEXT("Repeated stand request never saves"), Bonfire->Makw_ResolveBonfireInteraction(true) == EMakw_BonfireAction::Stand);
	TestTrue(TEXT("After standing, save again"), Bonfire->Makw_ResolveBonfireInteraction(false) == EMakw_BonfireAction::Save);
	Bonfire->Makw_ResetBonfireInteraction();
	TestTrue(TEXT("Leaving resets next interaction"), Bonfire->Makw_ResolveBonfireInteraction(false) == EMakw_BonfireAction::Save);
	TestTrue(TEXT("Other bonfire independent"), Other->Makw_ResolveBonfireInteraction(false) == EMakw_BonfireAction::Save);
	Bonfire->Makw_ResetBonfireInteraction();
	TestTrue(TEXT("Reset does not affect other bonfire"), Other->Makw_ResolveBonfireInteraction(false) == EMakw_BonfireAction::Sit);
	TestTrue(TEXT("Resting takes priority over reset"), Bonfire->Makw_ResolveBonfireInteraction(true) == EMakw_BonfireAction::Stand);
	return true;
}
#endif
