#include "PluginEditor.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace
{
using juce::Colour;
using G = juce::Graphics;
constexpr int faceWidth = 1200, faceHeight = 680, barHeight = 56;
const Colour ivory {0xffe6dcc0}, ebony {0xff1c1b1a}, brown {0xff7a3524}, panelDark {0xff222120},
             lettering {0xffb9b6b0}, lamp {0xffff4028};

juce::Font font(float height, bool bold = false)
{
    return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
}

void ink(G& g, const juce::String& s, juce::Rectangle<int> r, float height, Colour c = lettering, bool bold = false)
{
    g.setColour(c);
    g.setFont(font(height, bold));
    g.drawFittedText(s, r, juce::Justification::centred, 3, 0.8f);
}

// Procedural wood: a warm gradient with irregular grain lines.
void wood(G& g, juce::Rectangle<float> r, float corner)
{
    juce::Path shape;
    shape.addRoundedRectangle(r, corner);
    juce::Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(shape);
    g.setGradientFill({Colour(0xff9a5a34), r.getX(), r.getY(), Colour(0xff643620), r.getX(), r.getBottom(), false});
    g.fillRect(r);
    juce::Random random(1935);
    for (int i = 0; i < (int) (r.getHeight() / 2.2f); ++i)
    {
        const float y = r.getY() + random.nextFloat() * r.getHeight();
        juce::Path grain;
        grain.startNewSubPath(r.getX(), y);
        for (float x = r.getX(); x < r.getRight(); x += 90.0f)
            grain.quadraticTo(x + 45.0f, y + (random.nextFloat() - 0.5f) * 7.0f, x + 90.0f, y + (random.nextFloat() - 0.5f) * 3.0f);
        g.setColour(Colour(random.nextBool() ? 0xff3d1d0d : 0xffc4814f).withAlpha(0.10f + random.nextFloat() * 0.16f));
        g.strokePath(grain, juce::PathStrokeType(0.6f + random.nextFloat() * 1.6f));
    }
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.strokePath(shape, juce::PathStrokeType(3.0f));
}

void screw(G& g, float x, float y)
{
    g.setColour(Colour(0xff8a8884));
    g.fillEllipse(x - 6, y - 6, 12, 12);
    g.setColour(Colour(0xff2a2927));
    g.drawLine(x - 4, y - 4, x + 4, y + 4, 2.0f);
}

struct Look : juce::LookAndFeel_V4
{
    Look()
    {
        setColour(juce::PopupMenu::backgroundColourId, panelDark);
        setColour(juce::PopupMenu::textColourId, ivory);
        setColour(juce::ComboBox::backgroundColourId, ebony);
        setColour(juce::ComboBox::textColourId, ivory);
        setColour(juce::ComboBox::outlineColourId, Colour(0xff6a6864));
    }
    void drawRotarySlider(G& g, int x, int y, int w, int h, float position, float start, float end, juce::Slider&) override
    {
        const auto area = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(3.0f);
        const float radius = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f - 4.0f;
        const auto centre = area.getCentre();
        g.setColour(Colour(0xff6e6c68));
        for (int i = 0; i <= 8; ++i)
        {
            const float a = start + (end - start) * (float) i / 8.0f;
            g.drawLine({centre.getPointOnCircumference(radius + 1.0f, a), centre.getPointOnCircumference(radius + 5.0f, a)}, 1.2f);
        }
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillEllipse(centre.x - radius + 2, centre.y - radius + 4, radius * 2, radius * 2);
        g.setGradientFill({Colour(0xff3a3937), centre.x, centre.y - radius, Colour(0xff0d0d0c), centre.x, centre.y + radius, false});
        g.fillEllipse(centre.x - radius, centre.y - radius, radius * 2, radius * 2);
        const float a = start + (end - start) * position;
        g.setColour(juce::Colours::white);
        g.drawLine({centre.getPointOnCircumference(radius * 0.45f, a), centre.getPointOnCircumference(radius * 0.92f, a)},
                   juce::jmax(2.0f, radius * 0.1f));
    }
};

struct Knob : juce::Component
{
    Knob(B3Processor& p, const juce::String& id, const juce::String& caption) : name(caption)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        addAndMakeVisible(slider);
        attachment = std::make_unique<juce::SliderParameterAttachment>(*p.state.getParameter(id), slider);
        slider.setDoubleClickReturnValue(true, slider.proportionOfLengthToValue(p.state.getParameter(id)->getDefaultValue()));
    }
    void paint(G& g) override { ink(g, name, getLocalBounds().removeFromBottom(18), 13.0f); }
    void resized() override { slider.setBounds(getLocalBounds().withTrimmedBottom(18)); }
    juce::String name;
    juce::Slider slider;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

// A drawbar is pulled towards the player: 0 pushed in, 8 fully out.
struct Drawbar : juce::Component
{
    Drawbar(juce::RangedAudioParameter& p, Colour cap, const juce::String& foot)
        : colour(cap), label(foot), attachment(p, [this](float v) { value = juce::roundToInt(v); repaint(); })
    {
        attachment.sendInitialUpdate();
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    }
    static constexpr float step = 17.0f, capHeight = 56.0f;
    void paint(G& g) override
    {
        const float w = (float) getWidth(), top = (float) value * step;
        const auto stem = juce::Rectangle<float>(w * 0.2f, 0, w * 0.6f, top + 2);
        g.setColour(Colour(0xffd9d6cf));
        g.fillRect(stem);
        g.setColour(ebony);
        g.fillRect(stem.reduced(4.0f, 0));
        for (int i = 1; i <= value; ++i)    // the scale slides out with the bar
            ink(g, juce::String(i), {0, (int) (top - (float) i * step), getWidth(), (int) step}, 13.0f, juce::Colours::white, true);
        const auto cap = juce::Rectangle<float>(2, top, w - 4, capHeight);
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillRoundedRectangle(cap.translated(0, 4), 4);
        g.setGradientFill({colour.brighter(0.15f), 0, cap.getY(), colour.darker(0.35f), 0, cap.getBottom(), false});
        g.fillRoundedRectangle(cap, 4);
        g.setColour(juce::Colours::white.withAlpha(0.16f));
        g.fillRoundedRectangle(cap.withTrimmedTop(capHeight * 0.62f).reduced(3, 3), 3);
        ink(g, label, getLocalBounds().removeFromBottom(18), 13.0f);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        grab = e.position.y - (float) value * step;
        if (grab < 0 || grab > capHeight) grab = capHeight * 0.5f;   // click on the scale: jump there
        attachment.beginGesture();
        mouseDrag(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        attachment.setValueAsPartOfGesture((float) juce::jlimit(0, 8, juce::roundToInt((e.position.y - grab) / step)));
    }
    void mouseUp(const juce::MouseEvent&) override { attachment.endGesture(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs(wheel.deltaY) > 0.0f)
            attachment.setValueAsCompleteGesture((float) juce::jlimit(0, 8, value + (wheel.deltaY < 0 ? 1 : -1)));
    }
    Colour colour;
    juce::String label;
    int value = 0;
    float grab = 0;
    juce::ParameterAttachment attachment;
};

// Ivory rocker tab with an upper and a lower position.
struct Tab : juce::Component
{
    Tab(juce::RangedAudioParameter& p, juce::String upperText, juce::String middleText, juce::String lowerText,
        std::function<bool(float)> isUpperValue, std::function<float(bool)> valueFor)
        : upper(upperText), middle(middleText), lower(lowerText), isUpper(isUpperValue), target(valueFor),
          attachment(p, [this](float v) { on = isUpper(v); repaint(); if (changed) changed(v); })
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paint(G& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(r, 4);
        r = r.reduced(3).withTrimmedTop(on ? 0.0f : 5.0f).withTrimmedBottom(on ? 5.0f : 0.0f);
        g.setGradientFill({on ? ivory : ivory.darker(0.12f), 0, r.getY(), on ? ivory.darker(0.12f) : ivory, 0, r.getBottom(), false});
        g.fillRoundedRectangle(r, 3);
        auto t = r.toNearestInt();
        const int third = t.getHeight() / 4;
        ink(g, upper, t.removeFromTop(third), 11.0f, on ? ebony : ebony.withAlpha(0.4f), true);
        ink(g, lower, t.removeFromBottom(third), 11.0f, on ? ebony.withAlpha(0.4f) : ebony, true);
        ink(g, middle, t, 10.0f, ebony);
    }
    void mouseDown(const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture(target(! on)); }
    juce::String upper, middle, lower;
    std::function<bool(float)> isUpper;
    std::function<float(bool)> target;
    std::function<void(float)> changed;
    bool on = false;
    juce::ParameterAttachment attachment;
};

// Half-moon lever: off (brake), slow, fast.
struct Lever : juce::Component
{
    explicit Lever(juce::RangedAudioParameter& p) : attachment(p, [this](float v) { value = juce::roundToInt(v); repaint(); })
    {
        attachment.sendInitialUpdate();
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paint(G& g) override
    {
        const float w = (float) getWidth();
        const juce::Point<float> pivot {w * 0.16f, 34.0f};
        const juce::Point<float> end {w * (0.48f + 0.17f * (float) value), 34.0f + (value == 1 ? 0.0f : 6.0f)};
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.drawLine(juce::Line<float>(pivot, end).toFloat(), 9.0f);
        g.setColour(Colour(0xffa9a6a0));
        g.drawLine(juce::Line<float>(pivot.translated(0, -4), end.translated(0, -4)), 6.0f);
        g.setGradientFill({Colour(0xffe8e6e0), end.x - 8, end.y - 18, Colour(0xff4a4946), end.x + 10, end.y + 6, false});
        g.fillEllipse(end.x - 14, end.y - 18, 28, 28);
        const char* names[3] {"OFF", "SLOW", "FAST"};
        for (int i = 0; i < 3; ++i)
            ink(g, names[i], {i * getWidth() / 3, getHeight() - 22, getWidth() / 3, 20}, 14.0f,
                 i == value ? juce::Colours::white : lettering.withAlpha(0.55f), i == value);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        attachment.setValueAsCompleteGesture((float) juce::jlimit(0, 2, e.x * 3 / juce::jmax(1, getWidth())));
    }
    void mouseDrag(const juce::MouseEvent& e) override { mouseDown(e); }
    int value = 1;
    juce::ParameterAttachment attachment;
};

// Seven-position vibrato / chorus selector.
struct Scanner : juce::Component
{
    explicit Scanner(juce::RangedAudioParameter& p) : attachment(p, [this](float v) { value = juce::roundToInt(v); repaint(); })
    {
        attachment.sendInitialUpdate();
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    static float angle(int i) { return juce::MathConstants<float>::pi * (-0.75f + 0.25f * (float) i); }
    juce::Point<float> centre() const { return {(float) getWidth() * 0.5f, 58.0f}; }
    void paint(G& g) override
    {
        const char* names[7] {"OFF", "V-1", "V-2", "V-3", "C-1", "C-2", "C-3"};
        const auto c = centre();
        for (int i = 0; i < 7; ++i)
        {
            const auto at = c.getPointOnCircumference(43.0f, angle(i));
            ink(g, names[i], {(int) at.x - 17, (int) at.y - 8, 34, 16}, 12.0f,
                 i == value ? juce::Colours::white : lettering.withAlpha(0.6f), i == value);
        }
        g.setColour(Colour(0xff0d0d0c));
        g.fillEllipse(c.x - 27, c.y - 27, 54, 54);
        g.setColour(Colour(0xffd9d6cf));
        g.drawLine({c, c.getPointOnCircumference(25.0f, angle(value))}, 7.0f);
        ink(g, "VIBRATO / CHORUS", getLocalBounds().removeFromBottom(18), 13.0f);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto a = centre().getAngleToPoint(e.position);
        if (e.position.getDistanceFrom(centre()) < 24.0f)
            attachment.setValueAsCompleteGesture((float) ((value + (e.mods.isPopupMenu() ? 6 : 1)) % 7));
        else
            attachment.setValueAsCompleteGesture((float) juce::jlimit(0, 6, juce::roundToInt(a / (juce::MathConstants<float>::pi * 0.25f)) + 3));
    }
    int value = 0;
    juce::ParameterAttachment attachment;
};

struct Lamp : juce::Component
{
    explicit Lamp(juce::RangedAudioParameter& p) : attachment(p, [this](float v) { on = v > 0.5f; repaint(); })
    {
        attachment.sendInitialUpdate();
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paint(G& g) override
    {
        const auto c = juce::Point<float>((float) getWidth() * 0.5f, 24.0f);
        if (on)
        {
            g.setGradientFill({lamp.withAlpha(0.6f), c.x, c.y, lamp.withAlpha(0.0f), c.x + 24, c.y, true});
            g.fillEllipse(c.x - 24, c.y - 24, 48, 48);
        }
        g.setColour(on ? lamp : Colour(0xff4a1a14));
        g.fillEllipse(c.x - 9, c.y - 9, 18, 18);
        ink(g, "POWER", getLocalBounds().removeFromBottom(18), 14.0f);
    }
    void mouseDown(const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture(on ? 0.0f : 1.0f); }
    bool on = true;
    juce::ParameterAttachment attachment;
};

// The rotary cabinet with its microphones, drawn from scratch.
void cabinet(G& g, juce::Rectangle<float> area)
{
    const float cx = area.getCentreX(), top = area.getY() + 50, bottom = area.getBottom() - 40;
    juce::Path lid;
    lid.addQuadrilateral(cx - 120, top, cx + 20, top - 22, cx + 130, top - 4, cx - 5, top + 20);
    wood(g, {cx - 120, top + 8, 120, bottom - top - 8}, 2);
    wood(g, {cx, top + 8, 120, bottom - top - 8}, 2);
    g.setColour(juce::Colours::black.withAlpha(0.28f));
    g.fillRect(cx, top + 8, 120.0f, bottom - top - 8);
    g.setColour(Colour(0xffa4623a));
    g.fillPath(lid);
    g.setColour(Colour(0xff1a0f09));
    for (float y : {top + 36, bottom - 110})
        for (int row = 0; row < (y < area.getCentreY() ? 3 : 5); ++row)
            for (float x : {cx - 104, cx + 16})
                g.fillRoundedRectangle(x, y + (float) row * 18, 88, 8, 4);
    const auto mic = [&g](float x, float y, float angle)
    {
        juce::Graphics::ScopedSaveState save(g);
        g.addTransform(juce::AffineTransform::rotation(angle, x, y));
        g.setGradientFill({Colour(0xffd6d5d1), x, y - 14, Colour(0xff55544f), x, y + 14, false});
        g.fillRoundedRectangle(x - 48, y - 13, 96, 26, 10);
        g.setColour(Colour(0xff6b6a66));
        for (int i = 0; i < 7; ++i) g.drawLine(x + 18 + (float) i * 4, y - 12, x + 18 + (float) i * 4, y + 12, 1.0f);
    };
    mic(cx - 160, top + 62, 0.10f);
    mic(cx + 160, top + 62, juce::MathConstants<float>::pi - 0.10f);
    mic(cx - 145, bottom - 40, -0.65f);
    mic(cx + 145, bottom - 40, juce::MathConstants<float>::pi + 0.65f);
}

struct BarButton : juce::Button
{
    explicit BarButton(const juce::String& name) : Button(name) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paintButton(G& g, bool over, bool) override
    {
        ink(g, getButtonText(), getLocalBounds(), 17.0f, over ? juce::Colours::white : lettering);
    }
};

struct RotaryPage : juce::Component
{
    explicit RotaryPage(B3Processor& p)
        : power(*p.state.getParameter("rotaryPower")),
          drive(p, "drive", "DRIVE"), drumGain(p, "drumGain", "DRUM GAIN"), reflections(p, "reflections", "REFLECTIONS"),
          horn(p, "hornSpeed", "HORN SPEED"), drum(p, "drumSpeed", "DRUM SPEED"), accel(p, "acceleration", "ACCEL. SPEED"),
          distance(p, "distance", "DISTANCE"), lever(*p.state.getParameter("leslie"))
    {
        mics.addItemList({"Par aberto", "Par XY", "Mono"}, 1);
        micAttachment = std::make_unique<juce::ComboBoxParameterAttachment>(*p.state.getParameter("mics"), mics);
        for (auto* c : std::initializer_list<juce::Component*> {&power, &mics, &drive, &drumGain, &reflections,
                                                              &horn, &drum, &accel, &distance, &lever})
            addAndMakeVisible(c);
    }
    void paint(G& g) override
    {
        g.fillAll(Colour(0xff191817));
        cabinet(g, {20, 20, 480, 584});
        g.setColour(panelDark);
        g.fillRoundedRectangle(520, 20, 660, 584, 6);
        for (float x : {546.0f, 1154.0f})
            for (float y : {46.0f, 578.0f}) screw(g, x, y);
        ink(g, "MIC SETUP", {580, 276, 190, 20}, 14.0f);
    }
    void resized() override
    {
        power.setBounds(620, 80, 110, 80);
        mics.setBounds(595, 240, 160, 30);
        distance.setBounds(610, 360, 130, 130);
        drive.setBounds(810, 60, 130, 130);
        drumGain.setBounds(810, 220, 130, 130);
        reflections.setBounds(810, 380, 130, 130);
        horn.setBounds(990, 60, 130, 130);
        drum.setBounds(990, 220, 130, 130);
        accel.setBounds(990, 380, 130, 130);
        lever.setBounds(570, 505, 210, 74);
    }
    Lamp power;
    juce::ComboBox mics;
    std::unique_ptr<juce::ComboBoxParameterAttachment> micAttachment;
    Knob drive, drumGain, reflections, horn, drum, accel, distance;
    Lever lever;
};

struct Console : juce::Component
{
    explicit Console(B3Processor& p)
        : lever(*p.state.getParameter("leslie")), scanner(*p.state.getParameter("vibrato")),
          volume(p, "volume", "VOLUME"), leak(p, "leakage", "LEAK"), reverb(p, "reverb", "REVERB"),
          click(p, "click", "CLICK"), drive(p, "drive", "DRIVE"),
          percOn(*p.state.getParameter("perc"), "ON", "PERC", "OFF",
                 [](float v) { return v > 0.5f; }, [this](bool up) { return up ? (float) harmonic : 0.0f; }),
          percSoft(*p.state.getParameter("percSoft"), "SOFT", "PERC\nVOL", "NORM",
                   [](float v) { return v > 0.5f; }, [](bool up) { return up ? 1.0f : 0.0f; }),
          percSlow(*p.state.getParameter("percSlow"), "SLOW", "PERC\nDECAY", "FAST",
                   [](float v) { return v > 0.5f; }, [](bool up) { return up ? 1.0f : 0.0f; }),
          percThird(*p.state.getParameter("perc"), "THIRD", "HARM\nSEL", "SECOND",
                    [this](float v) { return v > 1.5f || (v < 0.5f && harmonic == 2); },
                    [this](bool up) { harmonic = up ? 2 : 1; return (float) harmonic; }),
          upperManual(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard),
          lowerManual(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        percOn.changed = [this](float v)
        {
            if (v > 0.5f) harmonic = juce::roundToInt(v);
            percThird.on = harmonic == 2;
            percThird.repaint();
        };
        percOn.attachment.sendInitialUpdate();
        percThird.attachment.sendInitialUpdate();
        percSoft.attachment.sendInitialUpdate();
        percSlow.attachment.sendInitialUpdate();

        const char* feet[9] {"16", "5 1/3", "8", "4", "2 2/3", "2", "1 3/5", "1 1/3", "1"};
        const Colour caps[9] {brown, brown, ivory, ivory, ebony.brighter(0.08f), ivory, ebony.brighter(0.08f), ebony.brighter(0.08f), ivory};
        for (int i = 0; i < 9; ++i)
        {
            auto* bar = drawbars.add(new Drawbar(*p.state.getParameter("bar" + juce::String(i)), caps[i], feet[i]));
            addAndMakeVisible(bar);
        }
        for (auto* k : {&upperManual, &lowerManual})
        {
            k->setAvailableRange(36, 96);   // 61 keys, as the instrument it recalls
            k->setScrollButtonsVisible(false);
            k->setColour(juce::MidiKeyboardComponent::whiteNoteColourId, Colour(0xffded7c3));
            k->setColour(juce::MidiKeyboardComponent::blackNoteColourId, Colour(0xff151413));
            k->setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, Colour(0xffd99a4e));
            k->setColour(juce::MidiKeyboardComponent::textLabelColourId, juce::Colours::transparentBlack);
            addAndMakeVisible(*k);
        }
        for (auto* c : std::initializer_list<juce::Component*> {&lever, &scanner, &volume, &leak, &reverb, &click, &drive,
                                                              &percOn, &percSoft, &percSlow, &percThird})
            addAndMakeVisible(c);
    }
    void paint(G& g) override
    {
        g.fillAll(Colour(0xff0e0c0b));
        wood(g, {18, 8, 1164, 608}, 14);
        g.setColour(panelDark);
        g.fillRoundedRectangle(42, 34, 1116, 276, 8);
        g.setColour(ebony.darker(0.4f));
        g.fillRoundedRectangle(52, 318, 1096, 276, 6);
        ink(g, "ROTARY", {60, 48, 200, 18}, 13.0f);
        g.setColour(ivory);
        g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(), 34.0f, juce::Font::bold)));
        g.drawText("Classic B3", 58, 262, 210, 40, juce::Justification::centred);
        ink(g, "PERCUSSION", {750, 48, 224, 18}, 13.0f);
        for (float x : {30.0f, 1170.0f}) screw(g, x, 322);
    }
    void resized() override
    {
        lever.setBounds(62, 66, 200, 72);
        scanner.setBounds(86, 146, 154, 120);
        for (int i = 0; i < 9; ++i) drawbars[i]->setBounds(284 + i * 50, 38, 44, 266);
        percOn.setBounds(752, 70, 52, 116);
        percSoft.setBounds(809, 70, 52, 116);
        percSlow.setBounds(866, 70, 52, 116);
        percThird.setBounds(923, 70, 52, 116);
        leak.setBounds(750, 208, 56, 80);
        reverb.setBounds(808, 208, 56, 80);
        click.setBounds(866, 208, 56, 80);
        drive.setBounds(924, 208, 56, 80);
        volume.setBounds(1004, 70, 136, 160);
        upperManual.setBounds(60, 326, 1080, 122);
        lowerManual.setBounds(60, 464, 1080, 122);
        for (auto* k : {&upperManual, &lowerManual}) k->setKeyWidth(1080.0f / 36.0f);
    }
    int harmonic = 1;
    Lever lever;
    Scanner scanner;
    Knob volume, leak, reverb, click, drive;
    Tab percOn, percSoft, percSlow, percThird;
    juce::OwnedArray<Drawbar> drawbars;
    juce::MidiKeyboardComponent upperManual, lowerManual;
};
}

struct B3Editor::Face : juce::Component
{
    Face(B3Processor& p) : organ(p), console(p), rotary(p)
    {
        addAndMakeVisible(console);
        addChildComponent(rotary);
        for (auto* b : {&rotaryButton, &browseButton, &settingsButton, &aboutButton})
            addAndMakeVisible(b);
        rotaryButton.onClick = [this] { showRotary(! rotary.isVisible()); };
        browseButton.onClick = [this]
        {
            juce::PopupMenu menu;
            for (int i = 0; i < organ.getNumPrograms(); ++i)
                menu.addItem(i + 1, organ.getProgramName(i), true, i == organ.getCurrentProgram());
            const juce::Component::SafePointer<Face> safe(this);   // MSVC rejects this as an init-capture
            menu.showMenuAsync(options(browseButton), [safe](int r)
            {
                if (safe != nullptr && r > 0) safe->organ.setCurrentProgram(r - 1);
            });
        };
        settingsButton.onClick = [this] { settingsMenu(); };
        aboutButton.onClick = [this]
        {
            juce::PopupMenu menu;
            menu.addSectionHeader("Classic B3 " JucePlugin_VersionString);
            for (auto* line : {"Órgão tonewheel por modelagem, sem samples",
                               "CC1: Leslie lento / rápido    CC12-20: drawbars",
                               "CC7: volume    CC11: expressão    CC64: sustain"})
                menu.addItem(juce::String::fromUTF8(line), false, false, nullptr);
            menu.showMenuAsync(options(aboutButton));
        };
        rotaryButton.setButtonText("ROTARY");
        browseButton.setButtonText("BROWSE");
        settingsButton.setButtonText("SETTINGS");
        aboutButton.setButtonText("ABOUT");
        showRotary(false);
    }
    juce::PopupMenu::Options options(juce::Component& target)
    {
        return juce::PopupMenu::Options().withTargetComponent(target).withParentComponent(getParentComponent());
    }
    void settingsMenu()
    {
        juce::PopupMenu menu;
        const juce::Component::SafePointer<Face> safe(this);
       #if JucePlugin_Build_Standalone
        if (organ.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        {
            menu.addItem(juce::String::fromUTF8("Dispositivos de áudio e MIDI..."), []
            {
                if (auto* holder = juce::StandalonePluginHolder::getInstance())
                    holder->showAudioSettingsDialog();
            });
            menu.addSeparator();
        }
       #endif
        menu.addItem("MIDI Learn", true, organ.isLearning(), [safe]
        {
            if (safe == nullptr) return;
            safe->organ.setLearning(! safe->organ.isLearning());
            safe->repaint();
        });
        menu.addItem(juce::String::fromUTF8("Restaurar mapa MIDI padrão"), [safe]
        {
            if (safe != nullptr) safe->organ.forgetMappings();
        });
        menu.showMenuAsync(options(settingsButton));
    }
    void showRotary(bool show)
    {
        rotary.setVisible(show);
        console.setVisible(! show);
        rotaryButton.setButtonText(show ? "FECHAR" : "ROTARY");
    }
    void paint(G& g) override
    {
        g.fillAll(Colour(0xff1d1c1b));
        g.setColour(Colour(0xff3a3937));
        g.fillRect(0, barHeight - 1, faceWidth, 1);
        ink(g, "CLASSIC KEYS", {1000, 0, 180, barHeight}, 19.0f, ivory, true);
        if (organ.isLearning())
            ink(g, juce::String::fromUTF8("MIDI LEARN: mexa num controle na tela e depois no controlador"),
                 {560, 0, 420, barHeight}, 14.0f, lamp);
    }
    void resized() override
    {
        rotaryButton.setBounds(20, 0, 120, barHeight);
        browseButton.setBounds(150, 0, 120, barHeight);
        settingsButton.setBounds(280, 0, 130, barHeight);
        aboutButton.setBounds(420, 0, 110, barHeight);
        console.setBounds(0, barHeight, faceWidth, faceHeight - barHeight);
        rotary.setBounds(console.getBounds());
    }
    B3Processor& organ;
    BarButton rotaryButton {"rotary"}, browseButton {"browse"}, settingsButton {"settings"}, aboutButton {"about"};
    Console console;
    RotaryPage rotary;
};

B3Editor::B3Editor(B3Processor& p)
    : AudioProcessorEditor(p), organ(p), look(std::make_unique<Look>())
{
    setLookAndFeel(look.get());
    face = std::make_unique<Face>(p);
    addAndMakeVisible(*face);
    face->setBounds(0, 0, faceWidth, faceHeight);

    // The faceplate is drawn at one size and scaled with the window.
    setResizable(true, true);
    setResizeLimits(faceWidth / 2, faceHeight / 2, faceWidth * 2, faceHeight * 2);
    getConstrainer()->setFixedAspectRatio((double) faceWidth / faceHeight);
    double scale = 1.0;
    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        scale = juce::jlimit(0.6, 1.0, juce::jmin((display->userBounds.getWidth() - 40) / (double) faceWidth,
                                                 (display->userBounds.getHeight() - 90) / (double) faceHeight));
    setSize(juce::roundToInt(faceWidth * scale), juce::roundToInt(faceHeight * scale));

   #if JucePlugin_Build_Standalone
    if (organ.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        timerCallback();
        startTimer(1500);
    }
   #endif
}

B3Editor::~B3Editor()
{
    face.reset();
    setLookAndFeel(nullptr);
}

void B3Editor::showRotary(bool show) { face->showRotary(show); }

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

void B3Editor::paint(G& g) { g.fillAll(juce::Colours::black); }

void B3Editor::resized()
{
    if (face != nullptr)
        face->setTransform(juce::AffineTransform::scale((float) getWidth() / faceWidth));
}
