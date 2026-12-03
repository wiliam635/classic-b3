#include "PluginEditor.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

B3Editor::B3Editor(B3Processor& p)
    : AudioProcessorEditor(p), organ(p), controls(p),
      keyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    for (int i = 0; i < p.getNumPrograms(); ++i) presets.addItem(p.getProgramName(i), i + 1);
    presets.setTextWhenNothingSelected("Presets");
    presets.setSelectedId(0, juce::dontSendNotification);
    presets.onChange = [this] { organ.setCurrentProgram(presets.getSelectedId() - 1); };
    learnButton.setClickingTogglesState(true);
    learnButton.setToggleState(p.isLearning(), juce::dontSendNotification);
    learnButton.onClick = [this] { organ.setLearning(learnButton.getToggleState()); };
    for (auto* c : std::initializer_list<juce::Component*> {&presets, &learnButton, &controls, &keyboard})
        addAndMakeVisible(c);
    keyboard.setLowestVisibleKey(36);

   #if JucePlugin_Build_Standalone
    if (organ.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        addAndMakeVisible(audioButton);
        audioButton.onClick = []
        {
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                holder->showAudioSettingsDialog();
        };
        timerCallback();
        startTimer(1500);
    }
   #endif
    setSize(720, 640);
}

// Standalone: every MIDI keyboard is switched on when it first appears.
void B3Editor::timerCallback()
{
   #if JucePlugin_Build_Standalone
    auto* holder = juce::StandalonePluginHolder::getInstance();
    if (holder == nullptr) return;
    juce::StringArray present;
    for (const auto& device : juce::MidiInput::getAvailableDevices())
    {
        present.add(device.identifier);
        if (! seenInputs.contains(device.identifier))
            holder->deviceManager.setMidiInputDeviceEnabled(device.identifier, true);
    }
    seenInputs = present;
   #endif
}

void B3Editor::paint(juce::Graphics& g)
{
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
}

void B3Editor::resized()
{
    auto area = getLocalBounds().reduced(8);
    auto top = area.removeFromTop(30);
    presets.setBounds(top.removeFromLeft(220));
    learnButton.setBounds(top.removeFromRight(110));
    top.removeFromRight(8);
    audioButton.setBounds(top.removeFromRight(110));
    keyboard.setBounds(area.removeFromBottom(90));
    controls.setBounds(area.reduced(0, 8));
}
