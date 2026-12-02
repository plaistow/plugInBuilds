#pragma once
#include "KnobUI.h"
#include "PluginProcessor.h"

class VocoderEditor : public ui::KnobEditorBase
{
public:
    explicit VocoderEditor (VocoderAudioProcessor& p);

private:
    VocoderAudioProcessor& proc;
};
