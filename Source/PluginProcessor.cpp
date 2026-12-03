#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const int initial[9] {8, 8, 8, 0, 0, 0, 0, 0, 0};
    const char* names[9] {"16'", "5 1/3'", "8'", "4'", "2 2/3'", "2'", "1 3/5'", "1 1/3'", "1'"};
    const auto id = [](const char* s) { return ParameterID {s, 1}; };
    for (int i = 0; i < 9; ++i)
        l.add(std::make_unique<AudioParameterInt>(ParameterID {"bar" + String(i), 1},
                                                  "Drawbar " + String(names[i]), 0, 8, initial[i]));
    l.add(std::make_unique<AudioParameterChoice>(id("perc"), "Percussion", StringArray {"Off", "2nd", "3rd"}, 0));
    l.add(std::make_unique<AudioParameterBool>(id("percSoft"), "Percussion Soft", false));
    l.add(std::make_unique<AudioParameterBool>(id("percSlow"), "Percussion Slow", false));
    l.add(std::make_unique<AudioParameterChoice>(id("vibrato"), "Vibrato / Chorus",
                                                 StringArray {"Off", "V1", "V2", "V3", "C1", "C2", "C3"}, 0));
    l.add(std::make_unique<AudioParameterChoice>(id("leslie"), "Leslie", StringArray {"Stop", "Slow", "Fast"}, 1));
    const auto knob = [&](const char* pid, const char* name, float def)
    { l.add(std::make_unique<AudioParameterFloat>(id(pid), name, NormalisableRange<float>(0.0f, 1.0f), def)); };
    knob("drive", "Drive", 0.10f);
    knob("click", "Key Click", 0.25f);
    knob("leakage", "Leakage", 0.15f);
    knob("reverb", "Reverb", 0.12f);
    knob("volume", "Volume", 0.75f);
    l.add(std::make_unique<AudioParameterBool>(id("rotaryPower"), "Rotary Power", true));
    l.add(std::make_unique<AudioParameterChoice>(id("mics"), "Mic Setup", StringArray {"Wide", "XY", "Mono"}, 0));
    knob("hornSpeed", "Horn Speed", 0.5f);
    knob("drumSpeed", "Drum Speed", 0.5f);
    knob("drumGain", "Drum Gain", 0.5f);
    knob("distance", "Mic Distance", 0.3f);
    knob("reflections", "Reflections", 0.0f);
    knob("acceleration", "Acceleration", 0.5f);
    return l;
}
}

juce::StringArray B3Processor::parameterIds()
{
    return {"bar0", "bar1", "bar2", "bar3", "bar4", "bar5", "bar6", "bar7", "bar8",
            "perc", "percSoft", "percSlow", "vibrato", "leslie", "drive", "click",
            "leakage", "reverb", "volume",
            "rotaryPower", "mics", "hornSpeed", "drumSpeed", "drumGain", "distance", "reflections", "acceleration"};
}

B3Processor::B3Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "ClassicB3", layout())
{
    const auto ids = parameterIds();
    for (int i = 0; i < ids.size(); ++i)
        values[(size_t) i] = state.getRawParameterValue(ids[i]);
    touch.owner = this;
    for (const auto& pid : ids) state.addParameterListener(pid, &touch);
    for (auto& p : pending) p.store(-1);
    forgetMappings();
}

void B3Processor::forgetMappings()
{
    for (auto& c : ccMap) c.store(-1);
    // Defaults: CC 12..20 = drawbars, CC 1 (mod wheel) = Leslie slow / fast.
    for (int i = 0; i < 9; ++i) ccMap[(size_t) (12 + i)].store(i);
    ccMap[1].store(13);
}

void B3Processor::setLearning(bool shouldLearn)
{
    learnTarget.store(-1);
    learning.store(shouldLearn);
}

void B3Processor::Touch::parameterChanged(const juce::String& id, float)
{
    if (owner->learning.load() && juce::MessageManager::existsAndIsCurrentThread())
        owner->learnTarget.store(B3Processor::parameterIds().indexOf(id));
}

OrganEngine::Params B3Processor::readParams() const
{
    OrganEngine::Params p;
    const auto v = [this](int i) { return values[(size_t) i]->load(); };
    for (int i = 0; i < 9; ++i) p.bars[(size_t) i] = juce::roundToInt(v(i));
    p.percussion = juce::roundToInt(v(9));
    p.percSoft = v(10) > 0.5f;
    p.percSlow = v(11) > 0.5f;
    p.vibrato = juce::roundToInt(v(12));
    p.leslie = juce::roundToInt(v(13));
    p.drive = v(14);
    p.click = v(15);
    p.leakage = v(16);
    p.reverb = v(17);
    p.volume = v(18);
    p.rotaryPower = v(19) > 0.5f;
    p.mics = juce::roundToInt(v(20));
    p.hornSpeed = v(21);
    p.drumSpeed = v(22);
    p.drumGain = v(23);
    p.distance = v(24);
    p.reflections = v(25);
    p.acceleration = v(26);
    return p;
}

void B3Processor::prepareToPlay(double sampleRate, int maxBlock)
{
    engine.prepare(sampleRate, maxBlock);
    keyboardState.reset();
}

bool B3Processor::isBusesLayoutSupported(const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void B3Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    keyboardState.processNextMidiBuffer(midi, 0, buffer.getNumSamples(), true);
    bool changed = false;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isController()) continue;
        const int cc = m.getControllerNumber();
        if (cc >= 120 || cc == 64) continue;
        if (learning.load() && learnTarget.load() >= 0)
        {
            const int target = learnTarget.exchange(-1);
            for (auto& c : ccMap) if (c.load() == target) c.store(-1);
            ccMap[(size_t) cc].store(target);
        }
        if (ccMap[(size_t) cc].load() >= 0)
        {
            pending[(size_t) cc].store(m.getControllerValue());
            changed = true;
        }
    }
    if (changed) triggerAsyncUpdate();
    engine.process(buffer, midi, readParams());
    midi.clear();
}

// Mapped controllers move the on-screen controls (and the host automation) from the message thread.
void B3Processor::handleAsyncUpdate()
{
    const auto ids = parameterIds();
    const bool wasLearning = learning.exchange(false);   // our own changes must not re-arm the target
    for (int cc = 0; cc < 128; ++cc)
    {
        const int value = pending[(size_t) cc].exchange(-1);
        const int target = ccMap[(size_t) cc].load();
        if (value < 0 || target < 0) continue;
        auto* param = state.getParameter(ids[target]);
        float normalised = (float) value / 127.0f;
        if (target == 13) normalised = value >= 64 ? 1.0f : 0.5f;   // Leslie: slow / fast
        param->setValueNotifyingHost(normalised);
    }
    learning.store(wasLearning);
}

int B3Processor::getNumPrograms() { return (int) OrganEngine::presets().size(); }

const juce::String B3Processor::getProgramName(int i)
{
    return juce::isPositiveAndBelow(i, getNumPrograms()) ? OrganEngine::presets()[(size_t) i].name : "";
}

void B3Processor::setCurrentProgram(int i)
{
    if (! juce::isPositiveAndBelow(i, getNumPrograms())) return;
    program = i;
    const auto& p = OrganEngine::presets()[(size_t) i].params;
    const auto set = [this](const juce::String& id, float value)
    {
        auto* param = state.getParameter(id);
        param->setValueNotifyingHost(param->convertTo0to1(value));
    };
    const bool wasLearning = learning.exchange(false);
    for (int b = 0; b < 9; ++b) set("bar" + juce::String(b), (float) p.bars[(size_t) b]);
    set("perc", (float) p.percussion);
    set("percSoft", 0);
    set("percSlow", 0);
    set("vibrato", (float) p.vibrato);
    set("leslie", (float) p.leslie);
    set("drive", p.drive);
    set("click", p.click);
    set("reverb", p.reverb);
    learning.store(wasLearning);
}

void B3Processor::getStateInformation(juce::MemoryBlock& data)
{
    auto tree = state.copyState();
    tree.setProperty("program", program, nullptr);
    juce::String map;
    for (const auto& c : ccMap) map << c.load() << ' ';
    tree.setProperty("ccMap", map, nullptr);
    if (auto xml = tree.createXml()) copyXmlToBinary(*xml, data);
}

void B3Processor::setStateInformation(const void* data, int size)
{
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || ! xml->hasTagName(state.state.getType())) return;
    auto tree = juce::ValueTree::fromXml(*xml);
    program = juce::jlimit(0, getNumPrograms() - 1, (int) tree.getProperty("program", 0));
    const auto map = juce::StringArray::fromTokens(tree.getProperty("ccMap").toString(), " ", "");
    for (int cc = 0; cc < juce::jmin(128, map.size()); ++cc)
        if (map[cc].isNotEmpty())
            ccMap[(size_t) cc].store(juce::jlimit(-1, parameterIds().size() - 1, map[cc].getIntValue()));
    const bool wasLearning = learning.exchange(false);
    state.replaceState(tree);
    learning.store(wasLearning);
}

juce::AudioProcessorEditor* B3Processor::createEditor() { return new B3Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new B3Processor(); }
