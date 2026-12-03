// Offline sound checks: finite output, headroom, level, pitch, percussion, release and Leslie stereo.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <functional>

namespace
{
int failures = 0;
void check(bool ok, const juce::String& what)
{
    if (! ok) { ++failures; std::printf("FALHOU: %s\n", what.toRawUTF8()); }
}

struct Render
{
    std::vector<float> l, r;
    double rate = 48000;
    bool finite = true;
    float peak(size_t from = 0, size_t to = SIZE_MAX) const
    {
        float v = 0;
        for (size_t i = from; i < std::min(to, l.size()); ++i) v = std::max({v, std::abs(l[i]), std::abs(r[i])});
        return v;
    }
    double rmsDb(double from, double to) const
    {
        double sum = 0; size_t n = 0;
        for (auto i = (size_t) (from * rate); i < std::min((size_t) (to * rate), l.size()); ++i, ++n)
            sum += 0.5 * (l[i] * l[i] + r[i] * r[i]);
        return 10.0 * std::log10(sum / (double) std::max<size_t>(1, n) + 1.0e-20);
    }
    double tone(double hz, double from, double to) const   // amplitude of one frequency (left channel)
    {
        double re = 0, im = 0; size_t n = 0;
        for (auto i = (size_t) (from * rate); i < std::min((size_t) (to * rate), l.size()); ++i, ++n)
        {
            const double w = 0.5 - 0.5 * std::cos(2 * juce::MathConstants<double>::pi * (double) n / ((to - from) * rate));
            re += w * l[i] * std::cos(2 * juce::MathConstants<double>::pi * hz * (double) i / rate);
            im += w * l[i] * std::sin(2 * juce::MathConstants<double>::pi * hz * (double) i / rate);
        }
        return 4.0 * std::sqrt(re * re + im * im) / (double) std::max<size_t>(1, n);
    }
};

Render render(const OrganEngine::Params& p, const std::vector<int>& notes, double seconds = 2.0,
              double release = 99.0, double rate = 48000, int block = 256)
{
    OrganEngine engine;
    engine.prepare(rate, block);
    Render out;
    out.rate = rate;
    const int total = (int) (seconds * rate), off = (int) (release * rate < 1.0e9 ? release * rate : 1.0e9);
    juce::AudioBuffer<float> audio(2, block);
    for (int done = 0; done < total; done += block)
    {
        juce::MidiBuffer midi;
        if (done == 0) for (int n : notes) midi.addEvent(juce::MidiMessage::noteOn(1, n, 1.0f), 0);
        if (off >= done && off < done + block) for (int n : notes) midi.addEvent(juce::MidiMessage::noteOff(1, n), off - done);
        engine.process(audio, midi, p);
        for (int i = 0; i < block; ++i)
        {
            const float l = audio.getSample(0, i), r = audio.getSample(1, i);
            out.finite = out.finite && std::isfinite(l) && std::isfinite(r);
            out.l.push_back(l);
            out.r.push_back(r);
        }
    }
    return out;
}

void sanity(const juce::String& name, const OrganEngine::Params& p, const std::vector<int>& notes,
            double rate = 48000, int block = 256)
{
    const auto r = render(p, notes, 1.5, 99.0, rate, block);
    const double db = r.rmsDb(0.3, 1.5);
    check(r.finite, name + ": NaN/inf");
    check(r.peak() <= 0.995f, name + ": estouro " + juce::String(r.peak()));
    check(db > -45.0 && db < -3.0, name + ": nivel fora " + juce::String(db));
    std::printf("%-28s pico %5.1f dB  rms %6.1f dB\n", name.toRawUTF8(), 20 * std::log10(r.peak() + 1e-9), db);
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const std::vector<int> chord {48, 55, 60, 64};
    OrganEngine::Params base;

    {
        B3Processor processor;
        for (int i = 0; i < processor.getNumPrograms(); ++i)
        {
            processor.setCurrentProgram(i);
            OrganEngine::Params p;
            const auto v = [&](const char* id) { return processor.state.getRawParameterValue(id)->load(); };
            for (int b = 0; b < 9; ++b) p.bars[(size_t) b] = (int) v(("bar" + std::to_string(b)).c_str());
            p.percussion = (int) v("perc"); p.vibrato = (int) v("vibrato"); p.leslie = (int) v("leslie");
            p.drive = v("drive"); p.click = v("click"); p.reverb = v("reverb");
            sanity(processor.getProgramName(i), p, chord);
        }

        // Plug-in path: MIDI in, audio out, state round trip, MIDI learn.
        processor.setCurrentProgram(0);
        processor.prepareToPlay(48000, 512);
        juce::AudioBuffer<float> audio(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        float peak = 0;
        for (int i = 0; i < 40; ++i) { processor.processBlock(audio, midi); peak = std::max(peak, audio.getMagnitude(0, 512)); }
        check(peak > 0.01f && peak <= 1.0f, "processador sem som");
        auto* drive = processor.state.getParameter("drive");
        drive->setValueNotifyingHost(0.77f);
        juce::MemoryBlock saved;
        processor.getStateInformation(saved);
        B3Processor other;
        other.setStateInformation(saved.getData(), (int) saved.getSize());
        check(std::abs(other.state.getParameter("drive")->getValue() - 0.77f) < 0.01f, "estado nao restaurado");
    }

    for (int b = 0; b < 9; ++b)
    {
        auto p = base; p.bars = {}; p.bars[(size_t) b] = 8; p.leslie = 0;
        sanity("so drawbar " + juce::String(b + 1), p, {60});
    }
    for (float x : {0.0f, 0.5f, 1.0f})
    {
        auto p = base; p.drive = x; sanity("drive " + juce::String(x), p, chord);
        p = base; p.click = x; sanity("click " + juce::String(x), p, chord);
        p = base; p.leakage = x; sanity("leakage " + juce::String(x), p, chord);
        p = base; p.reverb = x; sanity("reverb " + juce::String(x), p, chord);
    }
    for (int v = 0; v <= 6; ++v) { auto p = base; p.vibrato = v; sanity("vibrato " + juce::String(v), p, chord); }
    for (int v = 0; v <= 2; ++v) { auto p = base; p.leslie = v; sanity("leslie " + juce::String(v), p, chord); }
    for (double rate : {44100.0, 88200.0, 96000.0, 192000.0}) sanity("taxa " + juce::String(rate), base, chord, rate);
    for (int block : {1, 17, 64, 2048}) sanity("bloco " + juce::String(block), base, chord, 48000, block);
    {
        auto p = base; p.bars = {8,8,8,8,8,8,8,8,8}; p.drive = 1; p.volume = 1; p.leslie = 2; p.leakage = 1; p.click = 1;
        std::vector<int> all;
        for (int n = 24; n < 100; ++n) all.push_back(n);
        sanity("tudo no maximo", p, all);
        sanity("extremos do teclado", p, {0, 1, 126, 127});
    }

    {   // Pitch: 8' alone on A4 is 440 Hz; 16' is the octave below.
        auto p = base; p.bars = {0,0,8,0,0,0,0,0,0}; p.leslie = 0; p.drive = 0; p.reverb = 0; p.leakage = 0;
        const auto a = render(p, {69});
        check(a.tone(440, 0.5, 1.5) > 20 * a.tone(220, 0.5, 1.5), "afinacao 8'");
        p.bars = {8,0,0,0,0,0,0,0,0};
        const auto b = render(p, {69});
        check(b.tone(220, 0.5, 1.5) > 20 * b.tone(440, 0.5, 1.5), "afinacao 16'");

        // Percussion: 2nd harmonic (880 Hz) decays; soft is quieter.
        p.bars = {0,0,8,0,0,0,0,0,0}; p.percussion = 1;
        const auto perc = render(p, {69});
        const double early = perc.tone(880, 0.02, 0.12), late = perc.tone(880, 0.8, 1.2);
        check(early > 10 * late + 1.0e-4, "percussao nao decai");
        p.percSoft = true;
        check(render(p, {69}).tone(880, 0.02, 0.12) < 0.75 * early, "percussao soft");

        // Release: silence after note off, no hanging note.
        p = base; p.reverb = 0;
        const auto rel = render(p, chord, 2.0, 1.0);
        check(rel.rmsDb(1.2, 2.0) < -70, "nota presa " + juce::String(rel.rmsDb(1.2, 2.0)));
        check(render(p, {}, 0.5).peak() < 1.0e-6f, "ruido sem notas");
        p.volume = 0;
        check(render(p, chord, 0.5).peak() < 1.0e-6f, "volume zero");
    }

    {   // Vibrato, key click, leakage and sustain pedal really do something.
        auto p = base; p.bars = {0,0,8,0,0,0,0,0,0}; p.leslie = 0; p.drive = 0; p.reverb = 0; p.leakage = 0; p.click = 0;
        const auto clean = render(p, {69});
        auto v = p; v.vibrato = 3;
        check(render(v, {69}).tone(440, 0.5, 1.5) < 0.9 * clean.tone(440, 0.5, 1.5), "vibrato sem efeito");
        auto k = p; k.click = 1;
        const auto click = render(k, {69});
        double a = 0, b = 0;   // second difference over the first 10 ms: high-frequency energy
        for (size_t i = 2; i < 480; ++i)
        {
            a += std::pow(clean.l[i] - 2 * clean.l[i - 1] + clean.l[i - 2], 2.0);
            b += std::pow(click.l[i] - 2 * click.l[i - 1] + click.l[i - 2], 2.0);
        }
        check(b > 5 * a, "key click sem efeito");
        auto lk = p; lk.leakage = 1;
        const double semitoneUp = 440.0 * std::exp2(1.0 / 12.0);
        check(render(lk, {69}).tone(semitoneUp, 0.5, 1.5) > 5 * clean.tone(semitoneUp, 0.5, 1.5), "leakage sem efeito");

        OrganEngine engine;
        engine.prepare(48000, 480);
        juce::AudioBuffer<float> audio(2, 480);
        const auto run = [&](std::vector<juce::MidiMessage> events)
        {
            juce::MidiBuffer midi;
            for (const auto& e : events) midi.addEvent(e, 0);
            float peak = 0;
            for (int i = 0; i < 50; ++i) { engine.process(audio, midi, p); midi.clear(); }
            peak = audio.getMagnitude(0, 480);
            return peak;
        };
        using M = juce::MidiMessage;
        check(run({M::controllerEvent(1, 64, 127), M::noteOn(1, 60, 1.0f), M::noteOff(1, 60)}) > 0.01f, "pedal nao sustenta");
        check(run({M::controllerEvent(1, 64, 0)}) < 1.0e-4f, "pedal nao solta");
        check(run({M::noteOn(1, 60, 1.0f), M::controllerEvent(1, 11, 0)}) < 1.0e-4f, "expressao zero");
        check(run({M::controllerEvent(1, 11, 127), M::allNotesOff(1)}) < 1.0e-4f, "all notes off");
    }

    {   // Engine state round trip and clamping, as a host would use it.
        auto p = base; p.bars = {1,2,3,4,5,6,7,8,0}; p.percussion = 2; p.vibrato = 5; p.leslie = 2; p.drive = 0.4f;
        const auto xml = OrganEngine::toValueTree(p).toXmlString();
        const auto q = OrganEngine::fromValueTree(juce::ValueTree::fromXml(xml));
        check(q.bars == p.bars && q.percussion == 2 && q.vibrato == 5 && q.leslie == 2 && std::abs(q.drive - 0.4f) < 1.0e-4f,
              "estado do motor");
        p.bars[0] = 99; p.drive = NAN; p.leslie = -3;
        const auto v = OrganEngine::validated(p);
        check(v.bars[0] == 8 && std::isfinite(v.drive) && v.leslie == 0, "validacao");
    }

    {   // Rotary cabinet controls.
        auto p = base; p.reverb = 0; p.leslie = 2;
        const auto reference = render(p, chord, 3.0);
        const auto differs = [&](const OrganEngine::Params& q, const char* name)
        {
            const auto r = render(q, chord, 3.0);
            double d = 0;
            for (size_t i = 0; i < r.l.size(); ++i) d += std::abs(r.l[i] - reference.l[i]) + std::abs(r.r[i] - reference.r[i]);
            check(d / (double) r.l.size() > 1.0e-3, juce::String("controle sem efeito: ") + name);
            check(r.finite && r.peak() <= 0.995f, juce::String("rotary estoura: ") + name);
        };
        auto q = p; q.hornSpeed = 1; differs(q, "horn");
        q = p; q.drumSpeed = 0; differs(q, "drum speed");
        q = p; q.drumGain = 1; differs(q, "drum gain");
        q = p; q.distance = 1; differs(q, "distance");
        q = p; q.reflections = 1; differs(q, "reflections");
        q = p; q.acceleration = 1; differs(q, "acceleration");
        q = p; q.mics = 1; differs(q, "XY");
        for (bool power : {false, true})
        {
            q = p; q.rotaryPower = power; q.mics = power ? 2 : 0;   // bypass and mono mics: identical channels
            const auto r = render(q, chord, 2.0);
            double d = 0;
            for (size_t i = 0; i < r.l.size(); ++i) d = std::max(d, (double) std::abs(r.l[i] - r.r[i]));
            check(d < 1.0e-6, power ? "mics mono" : "rotary desligado");
        }
    }

    {   // Interface snapshots (set B3_SCREENSHOTS to a folder).
        const auto folder = juce::SystemStats::getEnvironmentVariable("B3_SCREENSHOTS", {});
        B3Processor processor;
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
        check(editor != nullptr && editor->getWidth() > 0, "editor");
        if (folder.isNotEmpty())
        {
            auto* b3 = dynamic_cast<B3Editor*>(editor.get());
            for (bool rotary : {false, true})
            {
                b3->showRotary(rotary);
                juce::File file = juce::File(folder).getChildFile(rotary ? "rotary.png" : "principal.png");
                file.deleteFile();
                juce::FileOutputStream stream(file);
                juce::PNGImageFormat().writeImageToStream(b3->createComponentSnapshot(b3->getLocalBounds()), stream);
            }
        }
    }

    {   // Leslie: moving stereo image; fast modulates faster than slow; balance stays centred on average.
        const auto motion = [&](int leslie)
        {
            auto p = base; p.leslie = leslie; p.reverb = 0;
            const auto r = render(p, chord, 8.0);
            const size_t window = 2400;   // 50 ms
            std::vector<double> pan;
            for (size_t at = 3 * 48000; at + window <= r.l.size(); at += window)
            {
                double el = 0, er = 0;
                for (size_t i = at; i < at + window; ++i) { el += r.l[i] * r.l[i]; er += r.r[i] * r.r[i]; }
                pan.push_back((er - el) / (er + el + 1e-20));
            }
            double mean = 0, swing = 0, travel = 0;
            for (double v : pan) mean += v / (double) pan.size();
            for (size_t i = 0; i < pan.size(); ++i)
            {
                swing = std::max(swing, std::abs(pan[i] - mean));
                if (i > 0) travel += std::abs(pan[i] - pan[i - 1]);
            }
            std::printf("leslie %d: pan medio %+.2f  variacao %.2f  percurso %.1f\n", leslie, mean, swing, travel);
            check(std::abs(mean) < 0.3, "leslie desbalanceado");
            return std::make_pair(swing, travel);
        };
        const auto stop = motion(0), slow = motion(1), fast = motion(2);
        check(slow.first > 0.08 && fast.first > 0.08, "leslie sem movimento estereo");
        check(fast.second > 2 * slow.second, "rapido nao e mais rapido que lento");
        check(slow.second > 3 * stop.second, "parado ainda se move");
    }

    std::printf("\n%d falha(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
