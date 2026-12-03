#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "OrganEngine.h"
#include <array>
#include <atomic>

class B3Processor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    B3Processor();
    ~B3Processor() override { cancelPendingUpdate(); }

    static juce::StringArray parameterIds();
    juce::AudioProcessorValueTreeState state;

    // MIDI learn: arm, then touch a control on screen, then move a controller.
    void setLearning(bool shouldLearn);
    bool isLearning() const { return learning.load(); }
    void forgetMappings();

    void prepareToPlay(double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Classic B3"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::MidiKeyboardState keyboardState;

private:
    OrganEngine::Params readParams() const;
    void handleAsyncUpdate() override;

    OrganEngine engine;
    std::array<std::atomic<float>*, 19> values {};
    std::array<std::atomic<int>, 128> ccMap;      // controller -> parameter index, -1 free
    std::array<std::atomic<int>, 128> pending;    // controller value waiting for the message thread
    std::atomic<bool> learning { false };
    std::atomic<int> learnTarget { -1 };
    int program = 0;

    struct Touch : juce::AudioProcessorValueTreeState::Listener
    {
        B3Processor* owner = nullptr;
        void parameterChanged(const juce::String& id, float) override;
    } touch;
};
