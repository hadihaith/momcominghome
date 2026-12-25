#include "HouseServerClock.h"
#include "Algo/MinElement.h"

namespace
{
    constexpr int32 MaxAnswers = 16;
    constexpr double AnswerLifetime = 12.0;
    /** Both ends look at their clocks once a frame. */
    constexpr double FrameSlack = 0.025;
}

void FHouseServerClock::AddAnswer(const double Sent, const double Received, const double LocalTime, const double ServerTime)
{
    FAnswer Answer;
    Answer.Received = Received;
    Answer.RoundTrip = FMath::Max(0.0, Received - Sent);
    Answer.Offset = ServerTime + Answer.RoundTrip * 0.5 - LocalTime;
    if (!Answers.IsEmpty() && FMath::Abs(Answer.Offset - Offset) > (Answer.RoundTrip + RoundTrip) * 0.5 + FrameSlack)
    {
        Answers.Reset();
    }
    Answers.RemoveAll([Received](const FAnswer& Old) { return Received - Old.Received > AnswerLifetime; });
    if (Answers.Num() >= MaxAnswers)
    {
        Answers.RemoveAt(0, 1, EAllowShrinking::No);
    }
    Answers.Add(Answer);
    const FAnswer* Best = Algo::MinElementBy(Answers, &FAnswer::RoundTrip);
    bSet = true;
    Offset = Best->Offset;
    RoundTrip = Best->RoundTrip;
}
