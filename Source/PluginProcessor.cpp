#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ScaledEditor.h"

namespace
{
using APF = juce::AudioParameterFloat;
juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
juce::AudioParameterFloatAttributes fmt (std::function<juce::String (float)> f)
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([f] (float v, int) { return f (v); })
                                                .withValueFromStringFunction ([] (const juce::String& s) { return s.replaceCharacter (',', '.').getFloatValue(); });
}
juce::AudioParameterFloatAttributes db() { return fmt ([] (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1).replaceCharacter ('.', ',') + " dB"; }); }
juce::AudioParameterFloatAttributes ms() { return fmt ([] (float v) { return v < 10 ? juce::String (v, 1).replaceCharacter ('.', ',') + " ms" : juce::String (juce::roundToInt (v)) + " ms"; }); }
juce::NormalisableRange<float> msRange (float a, float b, float centre) { juce::NormalisableRange<float> r (a, b, 0.1f); r.setSkewForCentre (centre); return r; }
}

juce::AudioProcessorValueTreeState::ParameterLayout DuckerAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "sc", 1 }, u8 ("Ausl\xc3\xb6" "ser Sidechain"), true));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "keyfilt", 1 }, u8 ("Ausl\xc3\xb6" "ser-Filter"),
                                                         juce::StringArray { "Voll", "Tiefen (Kick)", "Stimme" }, 0));
    l.add (std::make_unique<APF> (juce::ParameterID { "thr", 1 }, "Schwelle", juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -30.0f, db()));
    l.add (std::make_unique<APF> (juce::ParameterID { "depth", 1 }, "Tiefe", juce::NormalisableRange<float> (0.0f, 40.0f, 0.1f), 9.0f,
                                  fmt ([] (float v) { return (v > 0.05f ? u8 ("\xe2\x88\x92") : juce::String()) + juce::String (v, 1).replaceCharacter ('.', ',') + " dB"; })));
    l.add (std::make_unique<APF> (juce::ParameterID { "attack", 1 }, "Attack", msRange (0.5f, 200.0f, 15.0f), 10.0f, ms()));
    l.add (std::make_unique<APF> (juce::ParameterID { "hold", 1 }, "Halten", msRange (0.0f, 1000.0f, 120.0f), 60.0f, ms()));
    l.add (std::make_unique<APF> (juce::ParameterID { "release", 1 }, "Release", msRange (20.0f, 2000.0f, 300.0f), 250.0f, ms()));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "band", 1 }, "Absenken",
                                                         juce::StringArray { "Ganz", "Nur Tiefen", "Nur Mitten" }, 0));
    l.add (std::make_unique<APF> (juce::ParameterID { "out", 1 }, "Ausgang", juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, db()));
    return l;
}

const std::vector<DuckerAudioProcessor::Preset>& DuckerAudioProcessor::presets()
{
    auto P = [] (const char* n, bool sc, int kf, float thr, float depth, float atk, float hold, float rel, int band)
    {
        return Preset { n, { { "sc", sc ? 1.0f : 0.0f }, { "keyfilt", (float) kf }, { "thr", thr }, { "depth", depth }, { "attack", atk },
                             { "hold", hold }, { "release", rel }, { "band", (float) band }, { "out", 0.0f } } };
    };
    //                                                                  sc   filt  thr  tiefe atk  hold  rel  band
    static const std::vector<Preset> p = {
        P ("Standard",                                                  true, 0, -30,  9,   10,  60,  250, 0),
        P ("Musik unter die Stimme (Podcast, Moderation)",              true, 2, -36,  12,  25,  300, 600, 0),
        P ("Bass unter die Kick",                                       true, 1, -24,  6,   2,   20,  90,  1),
        P ("Gitarre macht Platz f\xc3\xbcr Gesang (Mitten)",            true, 2, -36,  5,   15,  80,  300, 2),
        P ("Hall und Echo weichen dem Gesang",                          true, 2, -36,  8,   10,  100, 450, 0),
        P ("Pumpen \xe2\x80\x93 Disco & Dance",                         true, 1, -24,  14,  1,   10,  180, 0),
        P ("Sanft \xe2\x80\x93 kaum h\xc3\xb6rbar",                     true, 0, -32,  4,   30,  150, 800, 0),
        P ("Stimme \xc3\xbc" "ber Bandprobe (eigenes Signal)",           false, 2, -30, 6,   10,  60,  250, 0),
    };
    return p;
}

void DuckerAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size()))
        return;
    currentProgram = index;
    for (auto& [id, v] : presets()[(size_t) index].values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
}

const juce::String DuckerAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) presets().size()) ? u8 (presets()[(size_t) index].name) : juce::String();
}

DuckerAudioProcessor::DuckerAudioProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                                       .withInput  (u8 ("Ausl\xc3\xb6" "ser (Sidechain)"), juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KlangbildDucker", createLayout())
{
}

bool DuckerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (in != out && ! (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo()))
        return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void DuckerAudioProcessor::updateFilters (int keyFilter, int band)
{
    if (keyFilter != lastKey)
    {
        lastKey = keyFilter;
        if (keyFilter == 1)      { keyA.set (sr, 150.0, 0.707, mixdsp::Biquad::lowPass);  keyB.set (sr, 30.0, 0.707, mixdsp::Biquad::highPass); }
        else if (keyFilter == 2) { keyA.set (sr, 250.0, 0.707, mixdsp::Biquad::highPass); keyB.set (sr, 4000.0, 0.707, mixdsp::Biquad::lowPass); }
        else                     { keyA.set (sr, 30.0, 0.707, mixdsp::Biquad::highPass);  keyB.set (sr, 18000.0, 0.707, mixdsp::Biquad::lowPass); }
    }
    if (band != lastBand)
    {
        lastBand = band;
        eqSetDb = 1000.0f;   // Koeffizienten neu setzen
    }
}

void DuckerAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    lastKey = lastBand = -1;
    keyA.reset(); keyB.reset();
    for (auto& e : bandEq) e.reset();
    eqSetDb = 1000.0f; eqCount = 0;
    env = 0; grDb = 0; holdLeft = 0; silentFor = 0;
    keyEnvAtk = mixdsp::coefFor (0.0005, sr);
    keyEnvRel = mixdsp::coefFor (0.03, sr);
    histPos = 0;
    histEvery = juce::jmax (1, (int) (sr * 0.012));
    smOut.reset (sr, 0.03);
    smOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("out")->load()));
}

void DuckerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto main = getBusBuffer (buffer, false, 0);
    const int n = buffer.getNumSamples();
    const int inCh = getMainBusNumInputChannels(), outCh = juce::jmin (2, main.getNumChannels());
    if (n == 0 || outCh == 0) return;
    if (inCh == 1 && outCh == 2) main.copyFrom (1, 0, main, 0, 0, n);

    auto pv = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const bool useSc = pv ("sc") > 0.5f;
    const float* kL = nullptr; const float* kR = nullptr;
    if (useSc)
    {
        if (getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled())
        {
            auto sc = getBusBuffer (buffer, true, 1);
            if (sc.getNumChannels() > 0) { kL = sc.getReadPointer (0); kR = sc.getNumChannels() > 1 ? sc.getReadPointer (1) : kL; }
        }
    }
    else
    {
        kL = main.getReadPointer (0); kR = outCh > 1 ? main.getReadPointer (1) : kL;
    }
    const int band = juce::jlimit (0, 2, (int) pv ("band"));
    updateFilters (juce::jlimit (0, 2, (int) pv ("keyfilt")), band);
    const float thr = pv ("thr"), depth = pv ("depth");
    const float atk = mixdsp::coefFor (pv ("attack") * 0.001, sr), rel = mixdsp::coefFor (pv ("release") * 0.001, sr);
    const float holdSamples = pv ("hold") * 0.001f * (float) sr;
    smOut.setTargetValue (juce::Decibels::decibelsToGain (pv ("out")));

    float* ch[2] = { main.getWritePointer (0), outCh > 1 ? main.getWritePointer (1) : nullptr };
    float keyDb = -100.0f;
    for (int i = 0; i < n; ++i)
    {
        // Auslöser: gefiltert, Spitzenwert-Hüllkurve
        float k = 0.0f;
        if (kL != nullptr) k = keyB.process (keyA.process (0.5f * (kL[i] + kR[i])));
        const float a = std::abs (k);
        env += (a - env) * (a > env ? keyEnvAtk : keyEnvRel);
        keyDb = juce::Decibels::gainToDecibels (env * 1.414f, -100.0f);
        // weiche Kennlinie: über 6 dB oberhalb der Schwelle wird die volle Tiefe erreicht
        const float amount = juce::jlimit (0.0f, 1.0f, (keyDb - thr + 3.0f) / 6.0f);
        const float want = -depth * amount;
        if (want < grDb - 0.01f)        { grDb += (want - grDb) * atk; holdLeft = holdSamples; }
        else if (holdLeft > 0)          { holdLeft -= 1.0f; }
        else                            { grDb += (want - grDb) * rel; }
        silentFor = keyDb < -80.0f ? silentFor + 1.0f : 0.0f;

        const float g = juce::Decibels::decibelsToGain (grDb), og = smOut.getNextValue();
        if (band != 0 && (++eqCount >= 16 || eqSetDb > 999.0f))
        {
            eqCount = 0;
            if (std::abs (grDb - eqSetDb) > 0.02f)
            {
                eqSetDb = grDb;
                for (auto& e : bandEq)
                    if (band == 1) e.setLowShelf (sr, 220.0, grDb);
                    else           e.setPeak (sr, 1800.0, 0.8, grDb);
            }
        }
        for (int c = 0; c < outCh; ++c)
        {
            float* p = ch[c];
            if (p == nullptr) continue;
            const float x = p[i];
            const float y = band == 0 ? x * g : bandEq[(size_t) c].process (x);
            p[i] = y * og;
        }
        if (++histPos >= histEvery)
        {
            histPos = 0;
            history.push ({ keyDb, grDb });
        }
    }
    grNow.store (grDb);
    keyNow.store (keyDb);
    keySilent.store (silentFor > 4.0f * (float) sr);
}

void DuckerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void DuckerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    auto tree = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    apvts.replaceState (tree);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->convertTo0to1 (rp->convertFrom0to1 (rp->getValue())));
}

juce::AudioProcessorEditor* DuckerAudioProcessor::createEditor()
{
#ifdef KB_EMBEDDED
    return new DuckerAudioProcessorEditor (*this);
#else
    return new kb::ScaledEditor (*this, new DuckerAudioProcessorEditor (*this));
#endif
}

#ifndef KB_EMBEDDED
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DuckerAudioProcessor(); }
#endif
