#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;
static constexpr float ratios[] = { 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f, 1.0e9f };
static constexpr float refDbfs = -18.0f;          // threshold "0 dB" = -18 dBFS
static constexpr double maxLookahead = 0.005;

AmbarProcessor::AmbarProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                                       .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undo, "STATE", layout())
{
    slots[0] = apvts.copyState();
    slots[1] = slots[0].createCopy();
    startTimer (100);
}

APVTS::ParameterLayout AmbarProcessor::layout()
{
    APVTS::ParameterLayout l;
    auto add = [&] (const juce::String& id, const juce::String& name, float lo, float hi, float def, float centre = 0, const char* unit = "")
    {
        juce::NormalisableRange<float> r (lo, hi);
        if (centre > 0) r.setSkewForCentre (centre);
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def,
               juce::AudioParameterFloatAttributes().withLabel (unit)
                   .withStringFromValueFunction ([] (float v, int) { return juce::String (v, std::abs (v) < 10 ? 2 : 1); })));
    };
    auto choice = [&] (const juce::String& id, const juce::String& name, juce::StringArray items, int def)
    { l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def)); };
    auto toggle = [&] (const juce::String& id, const juce::String& name, bool def)
    { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };

    add ("input", "Input", -24, 24, 0, 0, "dB");
    add ("output", "Output", -24, 24, 0, 0, "dB");
    for (juce::String n : { "1", "2" })
    {
        add ("hpf" + n, "High Pass " + n, 20, 500, 20, 100, "Hz");
        add ("schpf" + n, "SC HPF " + n, 20, 500, 60, 100, "Hz");
        add ("thresh" + n, "Threshold " + n, -20, 10, 0, 0, "dB");
        add ("attack" + n, "Attack " + n, 0.1f, 30, 10, 3, "ms");
        add ("release" + n, "Release " + n, 0.1f, 30, 0.3f, 1.5f, "s");
        choice ("ratio" + n, "Ratio " + n, { "1:1", "1.5:1", "2:1", "3:1", "4:1", "6:1", "10:1", "INF" }, 4);
        add ("mix" + n, "Mix " + n, 0, 100, 100, 0, "%");
    }
    toggle ("link", "Link Controls", true);
    choice ("stereo", "Stereo Mode", { "Stereo", "Dual Mono" }, 0);
    choice ("mode", "Character", { "Clean", "Classic", "Tube" }, 1);
    choice ("detector", "Detector", { "Auto", "Peak", "RMS" }, 0);
    add ("knee", "Knee", 0, 24, 6, 0, "dB");
    choice ("vucal", "VU Calibration", { "-18dB", "0dB", "+18dB" }, 0);
    choice ("os", "Oversampling", { "1x", "2x", "4x", "8x" }, 1);
    toggle ("scext", "External Sidechain", false);
    add ("lookahead", "Lookahead", 0, 5, 0, 0, "ms");
    add ("scfreq", "SC Filter", 20, 20000, 20, 1000, "Hz");
    toggle ("bypass", "Bypass", false);
    toggle ("power", "Power", true);
    return l;
}

bool AmbarProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto in = b.getMainInputChannelSet();
    if (in != b.getMainOutputChannelSet() || (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()))
        return false;
    const auto sc = b.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
}

void AmbarProcessor::Channel::reset()
{
    hp.reset(); scHp.reset(); scBell.reset(); env.reset();
    dcX = dcY = 0;
}

int AmbarProcessor::latencyFor (int i) const
{
    return (int) std::round (os[i]->getLatencyInSamples()) + (int) std::round (maxLookahead * sampleRate);
}

void AmbarProcessor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    maxBlock = juce::jmax (1, block);
    for (int i = 0; i < 4; ++i)
    {
        // 4 channels: audio L/R and sidechain L/R stay time aligned
        os[i] = std::make_unique<juce::dsp::Oversampling<float>> (4, (size_t) i,
                    juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        os[i]->initProcessing ((size_t) maxBlock);
    }
    work.setSize (4, maxBlock);
    for (auto& c : channel)
    {
        const int size = (int) std::round (maxLookahead * sr) * 8 + 8;
        c.audio.prepare (size);
        c.detector.prepare (size);
        c.bypass.prepare ((int) std::round (maxLookahead * sr) + 4096);
        c.reset();
        c.vuState = 0;
    }
    activeOs = -1;
    latency = latencyFor ((int) p ("os"));
    setLatencySamples (latency);
}

void AmbarProcessor::timerCallback()
{
    if (latency != getLatencySamples()) setLatencySamples (latency);
}

void AmbarProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto main = getBusBuffer (buffer, true, 0);
    juce::AudioBuffer<float> side;
    if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
        side = getBusBuffer (buffer, true, 1);

    for (int start = 0; start < buffer.getNumSamples(); start += maxBlock)
        processChunk (main, side, start, juce::jmin (maxBlock, buffer.getNumSamples() - start));
}

void AmbarProcessor::processChunk (juce::AudioBuffer<float>& main, juce::AudioBuffer<float>& side, int start, int n)
{
    const int chans = main.getNumChannels();
    if (chans == 0) return;

    const int osIndex = (int) p ("os");
    if (osIndex != activeOs)
    {
        activeOs = osIndex;
        os[osIndex]->reset();
        for (auto& c : channel) { c.reset(); c.audio.prepare ((int) c.audio.data.size() - 1); c.detector.prepare ((int) c.detector.data.size() - 1); }
        latency = latencyFor (osIndex);
    }

    const bool external = p ("scext") > 0.5f && side.getNumChannels() > 0;
    float peakIn = 0;
    for (int ch = 0; ch < 2; ++ch)
    {
        const int src = juce::jmin (ch, chans - 1);
        work.copyFrom (ch, 0, main, src, start, n);
        if (external) work.copyFrom (ch + 2, 0, side, juce::jmin (ch, side.getNumChannels() - 1), start, n);
        else          work.clear (ch + 2, 0, n);
        peakIn = juce::jmax (peakIn, main.getMagnitude (src, start, n));
    }

    juce::dsp::AudioBlock<float> base (work.getArrayOfWritePointers(), 4, (size_t) n);
    auto up = os[osIndex]->processSamplesUp (base);
    const double fs = sampleRate * (1 << osIndex);
    const auto mode = (mt::Mode) (int) p ("mode");
    const auto detChoice = (mt::Detector) (int) p ("detector");
    const bool rms = detChoice == mt::Detector::rms || (detChoice == mt::Detector::automatic && mode != mt::Mode::clean);
    const bool linked = p ("link") > 0.5f, stereo = p ("stereo") < 0.5f;
    const float knee = p ("knee") + (mode == mt::Mode::tube ? 6.0f : 0.0f);
    const float inTarget = juce::Decibels::decibelsToGain (p ("input"));
    const float outTarget = juce::Decibels::decibelsToGain (p ("output"));
    const float scFreq = p ("scfreq");
    const int maxLa = (int) std::round (maxLookahead * sampleRate) << osIndex;
    const int la = juce::jmin (maxLa, (int) std::round (p ("lookahead") * 0.001 * fs));
    auto coeff = [fs] (double seconds) { return (float) std::exp (-1.0 / (seconds * fs)); };
    const float smooth = coeff (0.01), rmsCoeff = coeff (0.01), dcR = coeff (1.0 / (juce::MathConstants<double>::twoPi * 5.0));

    struct Settings { float thresh, slope, att, rel, slowAtt, slowRel, mix, hp; } s[2];
    for (int ch = 0; ch < 2; ++ch)
    {
        const juce::String k (linked ? 1 : ch + 1);
        const float att = p ("attack" + k) * 0.001f, rel = p ("release" + k);
        s[ch] = { p ("thresh" + k) + refDbfs, 1.0f - 1.0f / ratios[(int) p ("ratio" + k)],
                  coeff (att), coeff (rel), coeff (juce::jmax (0.05f, att * 10)), coeff (rel * 4),
                  p ("mix" + k) * 0.01f, p ("hpf" + k) };
        channel[ch].hp.set (fs, s[ch].hp);
        channel[ch].scHp.set (fs, p ("schpf" + k));
        channel[ch].scBell.set (fs, scFreq, 0.8f);
    }

    float maxGr[2] {};
    for (int i = 0; i < (int) up.getNumSamples(); ++i)
    {
        float x[2], reduction[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& c = channel[ch];
            c.inGain = inTarget + smooth * (c.inGain - inTarget);
            c.threshold = s[ch].thresh + smooth * (c.threshold - s[ch].thresh);
            float in = up.getSample (ch, i) * c.inGain;
            const float filtered = c.hp.highpass (in);
            if (s[ch].hp > 20.5f) in = filtered;

            float det = external ? up.getSample (ch + 2, i) : in;
            det = c.scHp.highpass (det);
            const float bell = c.scBell.bell (det, 2.0f);          // +6 dB emphasis
            if (scFreq > 20.5f) det = bell;

            const float db = juce::Decibels::gainToDecibels (c.env.level (det, rms, rmsCoeff), -120.0f);
            reduction[ch] = c.env.follow (mt::gainReduction (db, c.threshold, s[ch].slope, knee),
                                          s[ch].att, s[ch].rel, s[ch].slowAtt, s[ch].slowRel, mode != mt::Mode::clean);
            x[ch] = in;
        }
        if (stereo) reduction[0] = reduction[1] = juce::jmax (reduction[0], reduction[1]);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto& c = channel[ch];
            // Fixed audio delay = constant latency; lookahead advances the gain signal against it.
            const float dry = c.audio.process (x[ch], maxLa);
            const float g = c.detector.process (juce::Decibels::decibelsToGain (-reduction[ch]), maxLa - la);
            float wet = mt::colour (dry * g, mode);
            const float blocked = wet - c.dcX + dcR * c.dcY;       // removes DC from the tube bias
            c.dcX = wet; c.dcY = blocked;
            if (mode == mt::Mode::tube) wet = blocked;

            c.mix = s[ch].mix + smooth * (c.mix - s[ch].mix);
            c.outGain = outTarget + smooth * (c.outGain - outTarget);
            up.setSample (ch, i, (dry + c.mix * (wet - dry)) * c.outGain);
            maxGr[ch] = juce::jmax (maxGr[ch], reduction[ch]);
        }
    }
    os[osIndex]->processSamplesDown (base);

    // latency-matched bypass with 10 ms crossfade, plus metering
    const float target = (p ("bypass") > 0.5f || p ("power") < 0.5f) ? 1.0f : 0.0f;
    const float step = 1.0f / (float) (0.01 * sampleRate);
    const int delay = latencyFor (osIndex);
    const float vuCoeff = (float) std::exp (-1.0 / (0.065 * sampleRate));
    float peakOut = 0, fade = bypassFade;
    for (int ch = 0; ch < chans && ch < 2; ++ch)
    {
        auto& c = channel[ch];
        auto* io = main.getWritePointer (ch, start);
        const auto* wet = work.getReadPointer (ch);
        fade = bypassFade;
        for (int i = 0; i < n; ++i)
        {
            fade = target > fade ? juce::jmin (target, fade + step) : juce::jmax (target, fade - step);
            const float dry = c.bypass.process (io[i], delay);
            io[i] = wet[i] + fade * (dry - wet[i]);
            peakOut = juce::jmax (peakOut, std::abs (io[i]));
            c.vuState = std::abs (io[i]) + vuCoeff * (c.vuState - std::abs (io[i]));
        }
        vu[ch] = c.vuState;
        gr[ch] = target > 0 ? 0.0f : maxGr[ch];
    }
    bypassFade = fade;
    if (chans == 1) { vu[1] = vu[0].load(); gr[1] = gr[0].load(); }
    inPeak = juce::jmax (peakIn, inPeak.load() * 0.9f);
    outPeak = juce::jmax (peakOut, outPeak.load() * 0.9f);
    if (peakOut >= 1.0f) clipped = true;
}

// ---- state, presets, A/B --------------------------------------------------
void AmbarProcessor::applyState (const juce::ValueTree& state)
{
    // parameter by parameter, so the host is notified and undo works
    undo.beginNewTransaction();
    for (auto* base : getParameters())
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (base))
        {
            const auto child = state.getChildWithProperty ("id", param->paramID);
            const float v = child.isValid() ? param->convertTo0to1 ((float) child["value"]) : param->getDefaultValue();
            if (param->paramID != "bypass" && param->paramID != "power") param->setValueNotifyingHost (v);
        }
}

juce::File AmbarProcessor::presetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("ModeTack/VU Ambar/Presets");
}

struct Factory { const char* name; int ratio, mode; float thresh, attack, release, mix, schpf; };
static const Factory factory[] = {
    { "Default Preset",   4, 1,   0, 10.0f, 0.30f, 100,  60 },
    { "Vocal Smooth",     3, 2,  -6,  8.0f, 0.40f, 100, 100 },
    { "Drum Bus Glue",    2, 1,  -4, 30.0f, 0.10f, 100, 120 },
    { "Parallel Crush",   6, 2, -15,  0.3f, 0.10f,  40,  80 },
    { "Master Gentle",    1, 0,  -2, 30.0f, 0.60f, 100,  90 } };

juce::StringArray AmbarProcessor::presetNames() const
{
    juce::StringArray names;
    for (auto& f : factory) names.add (f.name);
    auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.xml");
    files.sort();
    for (auto& f : files) names.add (f.getFileNameWithoutExtension());
    return names;
}

void AmbarProcessor::loadPreset (int index)
{
    const auto names = presetNames();
    index = (index % names.size() + names.size()) % names.size();
    if (index < (int) std::size (factory))
    {
        const auto& f = factory[index];
        juce::ValueTree t ("STATE");
        auto set = [&] (const juce::String& id, float v) { t.appendChild ({ "PARAM", { { "id", id }, { "value", v } } }, nullptr); };
        set ("ratio1", (float) f.ratio); set ("ratio2", (float) f.ratio); set ("mode", (float) f.mode);
        for (juce::String n : { "1", "2" })
        {
            set ("thresh" + n, f.thresh); set ("attack" + n, f.attack); set ("release" + n, f.release);
            set ("mix" + n, f.mix); set ("schpf" + n, f.schpf);
        }
        applyState (t);
    }
    else if (auto xml = juce::parseXML (presetFolder().getChildFile (names[index] + ".xml")))
        applyState (juce::ValueTree::fromXml (*xml));
    else return;
    presetIndex = index;
    presetName = names[index];
}

void AmbarProcessor::savePreset (const juce::String& name)
{
    const auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty() || ! presetFolder().createDirectory()) return;
    if (auto xml = apvts.copyState().createXml())
        if (xml->writeTo (presetFolder().getChildFile (safe + ".xml")))
        {
            presetName = safe;
            presetIndex = juce::jmax (0, presetNames().indexOf (safe));
        }
}

void AmbarProcessor::selectSlot (int next)
{
    if (next == slot) return;
    slots[slot] = apvts.copyState();
    slot = next;
    applyState (slots[slot].createCopy());
}

void AmbarProcessor::copyAtoB()
{
    if (slot == 0) slots[1] = apvts.copyState();
    else           applyState (slots[0].createCopy());
}

void AmbarProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    slots[slot] = apvts.copyState();
    juce::ValueTree root ("AMBAR");
    root.setProperty ("slot", slot, nullptr);
    root.setProperty ("scale", uiScale, nullptr);
    root.setProperty ("preset", presetName, nullptr);
    for (auto& s : slots) root.appendChild (s.createCopy(), nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
}

void AmbarProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    const auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("AMBAR") || root.getNumChildren() < 2) return;
    slot = juce::jlimit (0, 1, (int) root["slot"]);
    uiScale = juce::jlimit (50, 150, (int) root.getProperty ("scale", 100));
    presetName = root["preset"].toString();
    for (int i = 0; i < 2; ++i) slots[i] = root.getChild (i).createCopy();
    apvts.replaceState (slots[slot].createCopy());
    undo.clearUndoHistory();
}

juce::AudioProcessorEditor* AmbarProcessor::createEditor() { return new AmbarEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AmbarProcessor(); }
