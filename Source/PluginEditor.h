// Classic B3 faceplate: wooden console, drawbars, tabs, two manuals and the rotary cabinet page.
// All artwork is drawn here in code.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include <memory>

class B3Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit B3Editor(B3Processor&);
    ~B3Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void showRotary(bool);

private:
    struct Face;
    void timerCallback() override;
    B3Processor& organ;
    std::unique_ptr<juce::LookAndFeel_V4> look;
    std::unique_ptr<Face> face;
    juce::StringArray seenInputs;
};
