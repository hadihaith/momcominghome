#include "HouseFixture.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "HouseHider.h"
#include "HouseSeeker.h"
#include "HouseWorldRegistry.h"

bool AHouseFixture::IsInReach(const AHouseCharacter& Body, const float Slack, double& OutDistanceSq) const
{
    using namespace HouseFixtureTuning;
    const FVector Point = GetInteractPoint(), Middle = Body.GetActorLocation();
    OutDistanceSq = FVector::DistSquared2D(Middle, Point);
    const double Up = Point.Z - Middle.Z;
    if (OutDistanceSq > FMath::Square((Body.IsA<AHouseSeeker>() ? MomRange : Range) + Slack) || FMath::Abs(Up) > Height)
    {
        return false;
    }
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseFixtureReach), false, &Body);
    Query.AddIgnoredActor(this);
    const FVector Hand = Middle + FVector(0, 0, FMath::Clamp(Up, 0.0, static_cast<double>(Tiptoe)));
    return !GetWorld()->LineTraceTestByChannel(Hand, Point, ECC_Visibility, Query);
}

double AHouseFixture::GetAim(const AHouseCharacter& Body, const FVector& Point)
{
    FVector Eye;
    FRotator Look;
    if (const AController* Player = Body.GetController()) { Player->GetPlayerViewPoint(Eye, Look); }
    else { Body.GetActorEyesViewPoint(Eye, Look); }
    return FVector::DotProduct((Point - Eye).GetSafeNormal(), Look.Vector());
}

AHouseFixture* AHouseFixture::FindLookedAt(const AHouseCharacter& Body, double& OutAim)
{
    AHouseFixture* Best = nullptr;
    OutAim = HouseFixtureTuning::Looking;
    const AHouseHider* Kid = Cast<AHouseHider>(&Body);
    const AHouseSeeker* Mom = Cast<AHouseSeeker>(&Body);
    for (AHouseEventPickup* Pickup : UHouseWorldRegistry::Get<AHouseEventPickup>(Body.GetWorld()))
    {
        AHouseFixture* Fixture = Cast<AHouseFixture>(Pickup);
        double Distance = 0.0;
        if (!Fixture || !Fixture->IsInReach(Body, 0.f, Distance) || !(Kid ? Fixture->IsUsableBy(*Kid) : Mom && Fixture->GetMomPrompt(*Mom)))
        {
            continue;
        }
        if (const double Aim = GetAim(Body, Fixture->GetInteractPoint()); Aim > OutAim)
        {
            Best = Fixture;
            OutAim = Aim;
        }
    }
    return Best;
}
