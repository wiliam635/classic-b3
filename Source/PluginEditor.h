// Provisional interface: the final faceplate waits for the user's reference image.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class B3Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit B3Editor(B3Processor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    B3Processor& organ;
    juce::ComboBox presets;
    juce::TextButton audioButton { juce::String::fromUTF8("\xc3\x81udio / MIDI") };
    juce::TextButton learnButton { "MIDI Learn" };
    juce::GenericAudioProcessorEditor controls;
    juce::MidiKeyboardComponent keyboard;
    juce::StringArray seenInputs;
};
