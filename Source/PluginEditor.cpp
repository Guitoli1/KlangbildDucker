#include "PluginEditor.h"

using namespace vintage;

namespace
{
juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
const juce::Colour amber { 0xffe7b45a }, sky { 0xff8cc4ec }, screenBg { 0xff101418 }, redish { 0xffe88a8a };
juce::String dbText (float v) { return (v > 0.05f ? "+" : (v < -0.05f ? u8 ("\xe2\x88\x92") : juce::String())) + juce::String (std::abs (v), 1).replaceCharacter ('.', ',') + " dB"; }
}

DuckerAudioProcessorEditor::DuckerAudioProcessorEditor (DuckerAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    addKnob ("keyfilt", "FILTER", u8 ("VOLL|KICK|STIMME"));
    addKnob ("thr", "SCHWELLE (DB)", u8 ("\xe2\x88\x92" "60|\xe2\x88\x92" "45|\xe2\x88\x92" "30|\xe2\x88\x92" "15|0"));
    addKnob ("attack", "ATTACK", "0,5|||200 MS");
    addKnob ("hold", "HALTEN", "0|||1 S");
    addKnob ("release", "RELEASE", "20 MS|||2 S");
    addKnob ("depth", "TIEFE (DB)", u8 ("0|10|20|30|40"));
    addKnob ("band", "ABSENKEN", u8 ("GANZ|TIEFEN|MITTEN"));
    addKnob ("out", "AUSGANG (DB)", u8 ("\xe2\x88\x92" "12|\xe2\x88\x92" "6|0|+6|+12"));
    for (int i : { 0, 6 }) knobs[(size_t) i]->slider.setMouseDragSensitivity (120);

    setupSwitch (scSwitch, "sc", "SIDECHAIN", "EIGENES", lampAmber);
    addAndMakeVisible (view);
    addAndMakeVisible (fader);
    view.setInterceptsMouseClicks (false, false);
    fader.setInterceptsMouseClicks (false, false);

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    rack::styleToggle (scSwitch);
    setSize (rackW, rackH);
    startTimerHz (30);
}

DuckerAudioProcessorEditor::~DuckerAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

DuckerAudioProcessorEditor::Knob& DuckerAudioProcessorEditor::addKnob (const juce::String& paramID, const juce::String& name, const juce::String& steps)
{
    auto k = std::make_unique<Knob>();
    k->name = name;
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k->slider.setMouseDragSensitivity (220);
    if (steps.isNotEmpty())
        k->slider.getProperties().set ("stepLabels", steps);
    addAndMakeVisible (k->slider);
    k->attachment = std::make_unique<SliderAttachment> (proc.apvts, paramID, k->slider);
    if (auto* rp = proc.apvts.getParameter (paramID))
    {
        k->slider.setDoubleClickReturnValue (true, rp->convertFrom0to1 (rp->getDefaultValue()));
        k->slider.setTooltip (rp->getName (64));
    }
    knobs.push_back (std::move (k));
    return *knobs.back();
}

void DuckerAudioProcessorEditor::setupSwitch (juce::ToggleButton& b, const juce::String& paramID,
                                              const juce::String& onText, const juce::String& offText, juce::Colour lamp)
{
    b.setButtonText ("x");
    b.getProperties().set ("onText", onText);
    b.getProperties().set ("offText", offText);
    b.getProperties().set ("lamp", (int) lamp.getARGB());
    addAndMakeVisible (b);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.apvts, paramID, b));
}

void DuckerAudioProcessorEditor::timerCallback()
{
    fader.gainDb = proc.grNow.load();
    fader.depth = proc.apvts.getRawParameterValue ("depth")->load();
    fader.paused = proc.apvts.getRawParameterValue ("sc")->load() > 0.5f && proc.keySilent.load();
    fader.repaint();
    view.repaint();
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

//==============================================================================
void DuckerAudioProcessorEditor::RideView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (screenBg);
    g.fillRoundedRectangle (b, 4.0f);
    const auto inner = b.reduced (10.0f, 8.0f).withTrimmedLeft (30.0f).withTrimmedTop (14.0f);
    const auto top = inner.withHeight (inner.getHeight() * 0.58f);
    const auto bot = inner.withTrimmedTop (inner.getHeight() * 0.66f);
    const float thr = proc.apvts.getRawParameterValue ("thr")->load();
    const float depth = juce::jmax (6.0f, proc.apvts.getRawParameterValue ("depth")->load());
    auto yLvl = [top] (float d) { return top.getBottom() - (juce::jlimit (-66.0f, 0.0f, d) + 66.0f) / 66.0f * top.getHeight(); };
    auto yGr = [bot, depth] (float d) { return bot.getY() + juce::jlimit (0.0f, 1.0f, -d / depth) * bot.getHeight(); };

    g.setFont (juce::FontOptions (10.0f));
    for (int d = 0; d >= -60; d -= 20)
    {
        const float y = yLvl ((float) d);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawHorizontalLine ((int) y, top.getX(), top.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText (juce::String (d), juce::Rectangle<float> (b.getX() + 4.0f, y - 6.0f, 32.0f, 12.0f), juce::Justification::centredLeft);
    }
    for (float f : { 0.0f, 0.5f, 1.0f })
    {
        const float d = -f * depth, y = yGr (d);
        g.setColour (juce::Colours::white.withAlpha (f == 0.0f ? 0.25f : 0.08f));
        g.drawHorizontalLine ((int) y, bot.getX(), bot.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText (juce::String (juce::roundToInt (d)), juce::Rectangle<float> (b.getX() + 4.0f, y - 6.0f, 32.0f, 12.0f), juce::Justification::centredLeft);
    }

    const int p = proc.history.pos.load (std::memory_order_acquire);
    constexpr int H = decltype (proc.history)::size;
    auto xOf = [&inner] (int i) { return inner.getX() + (float) i / (float) (H - 1) * inner.getWidth(); };
    juce::Path key, gr;
    key.startNewSubPath (inner.getX(), yLvl (-66.0f));
    gr.startNewSubPath (inner.getX(), bot.getY());
    for (int i = 0; i < H; ++i)
    {
        key.lineTo (xOf (i), yLvl (proc.history.get (0, i, p)));
        gr.lineTo (xOf (i), yGr (proc.history.get (1, i, p)));
    }
    key.lineTo (inner.getRight(), yLvl (-66.0f)); key.closeSubPath();
    gr.lineTo (inner.getRight(), bot.getY()); gr.closeSubPath();
    g.setColour (amber.withAlpha (0.35f));
    g.fillPath (key);
    g.setColour (sky.withAlpha (0.35f));
    g.fillPath (gr);
    g.setColour (sky);
    g.strokePath (gr, juce::PathStrokeType (1.2f));

    // Schwelle
    juce::Path th; th.startNewSubPath (top.getX(), yLvl (thr)); th.lineTo (top.getRight(), yLvl (thr));
    juce::Path dashed; const float dash[] = { 6.0f, 4.0f };
    juce::PathStrokeType (1.4f).createDashedStroke (dashed, th, dash, 2);
    g.setColour (rack::silk);
    g.fillPath (dashed);

    g.setFont (juce::FontOptions (11.0f).withStyle ("Bold"));
    const auto leg = b.reduced (10.0f, 6.0f).withTrimmedLeft (30.0f).withHeight (14.0f);
    g.setColour (amber);      g.drawText (u8 ("AUSL\xc3\x96SER"), leg, juce::Justification::topLeft);
    g.setColour (rack::silk); g.drawText ("SCHWELLE", leg.withTrimmedLeft (90.0f), juce::Justification::topLeft);
    g.setColour (sky);        g.drawText ("ABSENKUNG", bot.withHeight (14.0f).translated (0.0f, -16.0f), juce::Justification::topLeft);
}

void DuckerAudioProcessorEditor::FaderView::paint (juce::Graphics& g)
{
    shown += (gainDb - shown) * 0.6f;
    const auto b = getLocalBounds().toFloat();
    g.setColour (screenBg);
    g.fillRoundedRectangle (b, 4.0f);
    const auto bar = b.reduced (0.0f, 34.0f).withTrimmedBottom (6.0f).withSizeKeepingCentre (34.0f, b.getHeight() - 74.0f).translated (12.0f, 0.0f);
    const float range = juce::jmax (6.0f, depth);
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (bar, 3.0f);
    const float h = juce::jlimit (0.0f, 1.0f, -shown / range) * bar.getHeight();
    g.setGradientFill (juce::ColourGradient (sky, 0, bar.getY(), redish, 0, bar.getBottom(), false));
    g.fillRoundedRectangle (bar.withHeight (h), 3.0f);
    g.setFont (juce::FontOptions (10.0f));
    for (float f : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
    {
        const float y = bar.getY() + f * bar.getHeight();
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawHorizontalLine ((int) y, bar.getX() - 10.0f, bar.getX() - 3.0f);
        g.drawText (juce::String (juce::roundToInt (-f * range)), juce::Rectangle<float> (b.getX() + 2.0f, y - 6.0f, bar.getX() - b.getX() - 14.0f, 12.0f), juce::Justification::centredRight);
    }
    g.setColour (sky);
    g.setFont (juce::FontOptions (13.0f).withStyle ("Bold"));
    g.drawText (dbText (shown), b.withHeight (22.0f).translated (0.0f, 4.0f), juce::Justification::centred);
    if (paused)
    {
        g.setColour (amber);
        g.setFont (juce::FontOptions (9.5f).withStyle ("Bold"));
        g.drawFittedText (u8 ("KEIN SIDECHAIN-SIGNAL"), b.withTrimmedTop (b.getHeight() - 30.0f).toNearestInt().reduced (2, 0), juce::Justification::centred, 2);
    }
}

//==============================================================================
void DuckerAudioProcessorEditor::renderPanel()
{
    panelImage = rack::renderPanel (rackW, rackH, 43);
    juce::Graphics g (panelImage);
    const char* titles[] = { "VERLAUF \xc2\xb7 6 SEKUNDEN", "ABSENKUNG", "AUSL\xc3\x96SER", "ZEITEN", "ABSENKEN" };
    for (size_t i = 0; i < sections.size(); ++i)
        rack::drawSection (g, sections[i], u8 (titles[i]), lnf);
    rack::drawBezel (g, viewBezel, 8.0f);
    rack::drawBezel (g, faderBezel, 8.0f);
    for (auto& k : knobs)
        rack::drawKnobLabel (g, k->slider, k->name, lnf, 11.0f);
    rack::drawLabel (g, "QUELLE", switchLabels[0].toFloat(), lnf, 11.0f, juce::Justification::centredLeft);
    rack::drawNameplate (g, nameplate, "DUCKER", rack::u8 ("SIDECHAIN-ABSENKER"), lnf);
    rack::drawLabel (g, "PROGRAMM", presetBox.getBounds().toFloat().withY ((float) presetBox.getY() - 16.0f).withHeight (14.0f), lnf, 11.0f, juce::Justification::centredLeft);
    rack::drawTypeTag (g, rack::u8 ("TYP KB-92  \xc2\xb7  NR. 1312"), tagArea, lnf);
}

void DuckerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (panelImage, 0, 0);
}

void DuckerAudioProcessorEditor::resized()
{
    const int top = 30, bottom = rackH - 34;
    const int topH = 300;
    sections[0] = { 72, top, 910, topH };
    sections[1] = { 994, top, 156, topH };
    const int ry = top + topH + 18, rh = bottom - ry;
    sections[2] = { 72, ry, 410, rh };
    sections[3] = { 494, ry, 366, rh };
    sections[4] = { 872, ry, 278, rh };

    viewBezel = sections[0].reduced (14).withTrimmedTop (20);
    view.setBounds (viewBezel.reduced (8));
    faderBezel = sections[1].reduced (14).withTrimmedTop (20);
    fader.setBounds (faderBezel.reduced (8));

    const int ky = ry + 30 + 64;
    auto place = [&] (int k, int cx) { knobs[(size_t) k]->slider.setBounds (juce::Rectangle<int> (104, 104).withCentre ({ cx, ky })); };
    switchLabels[0] = { sections[2].getX() + 18, ry + 50, 150, 14 };
    scSwitch.setBounds (sections[2].getX() + 18, ry + 68, 150, 40);
    place (0, sections[2].getX() + 230);
    place (1, sections[2].getX() + 344);
    for (int k = 0; k < 3; ++k) place (2 + k, sections[3].getX() + 66 + k * 118);
    place (5, sections[4].getX() + 74);
    place (6, sections[4].getX() + 202);

    const int colX = 1166, colW = rackW - 56 - 16 - colX;
    nameplate = { colX, top - 8, colW, 88 };
    presetBox.setBounds (colX, top + 112, colW, 28);
    knobs[7]->slider.setBounds (juce::Rectangle<int> (110, 110).withCentre ({ colX + colW / 2, top + 250 }));
    tagArea = { colX - 60, rackH - 28, colW + 60, 16 };
    renderPanel();
}
