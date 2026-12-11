#pragma once

#include "Net/VoiceConfig.h"
#include "HouseTypes.h"
#include "HouseTalker.generated.h"

class USoundEffectSourcePresetChain;

UCLASS()
class UHouseTalker : public UVOIPTalker
{
    GENERATED_BODY()

public:
    void Configure(USceneComponent* Origin, EHouseVoice Space);
    virtual void OnTalkingBegin(UAudioComponent* AudioComponent) override;
    virtual void OnTalkingEnd() override;

private:
    void ApplySpace(UAudioComponent* Audio);

    UPROPERTY(Transient)
    TObjectPtr<USoundEffectSourcePresetChain> EchoChain;

    TWeakObjectPtr<UAudioComponent> ActiveAudio;
    EHouseVoice VoiceSpace = EHouseVoice::Open;
};
