#pragma once

#include "CoreMinimal.h"

/**
 * What a guest's machine makes of the server's clock. Each question to the server and its answer pin the clock down to half
 * the round trip, and the quickest of the recent ones pins it best. An answer that cannot fit the others means that one of
 * the clocks has jumped, after a stall or a change of speed, and starts over.
 */
class FHouseServerClock
{
public:
    /** Sent and Received are this machine's real time, LocalTime its world time on receipt, ServerTime the server's when it answered. */
    void AddAnswer(double Sent, double Received, double LocalTime, double ServerTime);
    /** One of the clocks has changed speed: the old answers are worth nothing, but the time they gave stands until the next. */
    void Restart() { Answers.Reset(); }

    bool IsSet() const { return bSet; }
    int32 Num() const { return Answers.Num(); }
    /** Add this to this machine's world time. */
    double GetOffset() const { return Offset; }
    /** Seconds there and back, on the best answer. */
    double GetRoundTrip() const { return RoundTrip; }

private:
    struct FAnswer
    {
        double Received = 0.0;
        double RoundTrip = 0.0;
        double Offset = 0.0;
    };
    TArray<FAnswer> Answers;
    bool bSet = false;
    double Offset = 0.0;
    double RoundTrip = 0.0;
};
