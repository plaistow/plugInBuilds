#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;
using Range = juce::NormalisableRange<float>;

APVTS::ParameterLayout VocoderAudioProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using Attr = juce::AudioParameterFloatAttributes;
    auto id = [] (const char* s) { return juce::ParameterID { s, 1 }; };
    auto skewed = [] (float lo, float hi, float centre, float interval) { Range r (lo, hi, interval); r.setSkewForCentre (centre); return r; };

    APVTS::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterInt> (id ("bands"), "Bands", 4, 16, 16));
    l.add (std::make_unique<P> (id ("lowfreq"),  "Low Freq",  skewed (60.0f, 400.0f, 140.0f, 1.0f), 100.0f, Attr().withLabel ("Hz")));
    l.add (std::make_unique<P> (id ("highfreq"), "High Freq", skewed (3000.0f, 12000.0f, 6500.0f, 10.0f), 8000.0f, Attr().withLabel ("Hz")));
    l.add (std::make_unique<P> (id ("sharp"),    "Sharpness", Range (0.4f, 3.0f, 0.01f), 1.0f));
    l.add (std::make_unique<P> (id ("attack"),   "Attack",    skewed (0.5f, 50.0f, 5.0f, 0.1f), 3.0f, Attr().withLabel ("ms")));
    l.add (std::make_unique<P> (id ("release"),  "Release",   skewed (5.0f, 500.0f, 60.0f, 1.0f), 60.0f, Attr().withLabel ("ms")));
    l.add (std::make_unique<P> (id ("formant"),  "Formant",   skewed (0.5f, 2.0f, 1.0f, 0.01f), 1.0f));
    l.add (std::make_unique<P> (id ("sibilance"), "Sibilance", Range (0.0f, 1.0f, 0.001f), 0.5f));
    l.add (std::make_unique<P> (id ("sclevel"),  "Sidechain Carrier", Range (0.0f, 2.0f, 0.001f), 1.0f));
    l.add (std::make_unique<P> (id ("synth"),    "Synth Carrier", Range (0.0f, 1.0f, 0.001f), 0.7f));
    l.add (std::make_unique<P> (id ("noise"),    "Noise Carrier", Range (0.0f, 1.0f, 0.001f), 0.0f));
    l.add (std::make_unique<P> (id ("pitch"),    "Synth Pitch (note)", Range (24.0f, 84.0f, 1.0f), 48.0f));
    l.add (std::make_unique<P> (id ("detune"),   "Synth Detune", Range (0.0f, 50.0f, 0.1f), 12.0f, Attr().withLabel ("cents")));
    l.add (std::make_unique<P> (id ("width"),    "Width",     Range (0.0f, 1.0f, 0.001f), 0.7f));
    l.add (std::make_unique<P> (id ("dry"),      "Dry Voice", Range (0.0f, 1.0f, 0.001f), 0.0f));
    l.add (std::make_unique<P> (id ("gain"),     "Output Gain", Range (-24.0f, 24.0f, 0.1f), 0.0f, Attr().withLabel ("dB")));
    return l;
}

VocoderAudioProcessor::VocoderAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (int i = 0; i < kNumStepped; ++i)
    {
        raw[i] = apvts.getRawParameterValue (kSteppedIDs[i]);
        playStep[i].store (-1);
        engaged[i].store (false);
        touched[i].store (false);
        if (auto* prm = apvts.getParameter (kSteppedIDs[i]))
        {
            paramIndex[i] = prm->getParameterIndex();
            prm->addListener (this);
        }
    }
}

VocoderAudioProcessor::~VocoderAudioProcessor()
{
    for (int i = 0; i < kNumStepped; ++i)
        if (auto* prm = apvts.getParameter (kSteppedIDs[i]))
            prm->removeListener (this);
}

void VocoderAudioProcessor::parameterGestureChanged (int parameterIndex, bool gestureIsStarting)
{
    for (int i = 0; i < kNumStepped; ++i)
        if (paramIndex[i] == parameterIndex)
        {
            engaged[i].store (gestureIsStarting);
            touched[i].store (true);     // covers instant gestures (click, double-click, typed value)
        }
}

bool VocoderAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto in = layouts.getMainInputChannelSet();
    if (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono())
        return false;

    const auto sc = layouts.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::stereo() || sc == juce::AudioChannelSet::mono();
}

void VocoderAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const size_t n = (size_t) std::max (samplesPerBlock, 1);
    modBuf.assign (n, 0.0f); scBuf.assign (n, 0.0f); outL.assign (n, 0.0f); outR.assign (n, 0.0f);
    sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    this->sampleRate = sampleRate;
    smoothInit = false;
    for (auto& r : resolver) r.reset();
    for (auto& f : follower) f.reset();
    vocoder.prepare (sampleRate);
}

void VocoderAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if ((size_t) n > modBuf.size())
    {
        modBuf.resize ((size_t) n); scBuf.resize ((size_t) n);
        outL.resize ((size_t) n);   outR.resize ((size_t) n);
    }

    // Copy inputs first: the output channels overlay the input channels in `buffer`.
    auto mainIn = getBusBuffer (buffer, true, 0);
    const int mch = mainIn.getNumChannels();
    for (int i = 0; i < n; ++i)
    {
        float s = 0.0f;
        for (int c = 0; c < mch; ++c) s += mainIn.getReadPointer (c)[i];
        modBuf[(size_t) i] = mch > 0 ? s / (float) mch : 0.0f;
    }

    bool haveSc = false;
    if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        const int sch = sc.getNumChannels();
        if (sch > 0)
        {
            haveSc = true;
            for (int i = 0; i < n; ++i)
            {
                float s = 0.0f;
                for (int c = 0; c < sch; ++c) s += sc.getReadPointer (c)[i];
                scBuf[(size_t) i] = s / (float) sch;
            }
        }
    }

#if JucePlugin_WantsMidiInput
    vocoder.setDrone (false);
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())            vocoder.noteOn (m.getNoteNumber());
        else if (m.isNoteOff())      vocoder.noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) vocoder.allNotesOff();
    }
#else
    juce::ignoreUnused (midi);
    vocoder.setDrone (true);
#endif

    // ---- host transport (for the step grids) ----
    bool playing = false;
    double ppq0 = 0.0, bpm = 120.0;
    int tsNum = 4, tsDen = 4;                 // meter: assume 4/4 if the host does not say
    double hostBarStart = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto q = pos->getPpqPosition()) { ppq0 = *q; playing = pos->getIsPlaying(); }
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto ts = pos->getTimeSignature()) { tsNum = ts->numerator; tsDen = ts->denominator; }
            if (auto bs = pos->getPpqPositionOfLastBarStart()) hostBarStart = *bs;
        }
    if (!(bpm > 1.0) || !std::isfinite (bpm)) bpm = 120.0;
    if (tsNum < 1 || tsDen < 1) { tsNum = 4; tsDen = 4; }

    // The project's meter sets how many squares a grid has by default (4/4: 16, 3/4: 12,
    // 6/8: 12 ...; never more than 16). A grid whose count was still following the old meter
    // follows the new one; a count the user set to something else is left alone.
    const int meterCount = steps::meterSixteenths (tsNum, tsDen);
    if (meterCount != lastMeter)
    {
        for (auto& sq : seq)
            if (sq.getCount() == lastMeter) sq.setCount (meterCount);
        lastMeter = meterCount;
    }
    // squares beyond the bar do not exist: a count can never be longer than the meter allows
    for (auto& sq : seq)
        if (sq.getCount() > meterCount) sq.setCount (meterCount);
    meterShown.store (meterCount);
    const double barLenQ = 4.0 * (double) tsNum / (double) tsDen;   // bar length in quarter notes
    const double ppqPerSample = bpm / 60.0 / sampleRate;
    // one-pole glide: settles (~95%) in kGlideMs, i.e. a time constant of a third of that
    const float glide = 1.0f - std::exp (-(float) kChunk / ((kGlideMs / 3000.0f) * (float) sampleRate));

    for (int start = 0; start < n; start += kChunk)
    {
        const int len = std::min (kChunk, n - start);
        const double ppq = ppq0 + (double) start * ppqPerSample;

        const long long absIdx = steps::absSixteenth (ppq);
        const long long inBar = steps::sixteenthInBar (ppq, steps::barStartFor (ppq, hostBarStart, barLenQ));

        float target[kNumStepped];
        for (int i = 0; i < kNumStepped; ++i)
        {
            const bool eng = engaged[i].load();
            const bool tch = touched[i].exchange (false);
            if (!seq[i].gridOn.load())          // grid not activated: the knob alone decides
            {
                resolver[i].reset(); follower[i].reset();
                target[i] = raw[i]->load();
                playStep[i].store (-1);
                continue;
            }
            const int cnt = seq[i].getCount();
            const int sq = follower[i].update (playing, seq[i].freeRun.load(), cnt, absIdx,
                                               steps::lockedStep (absIdx, inBar, cnt, meterCount));
            target[i] = resolver[i].update (seq[i], playing, absIdx, sq < 0 ? 0 : sq, raw[i]->load(), eng, tch);
            playStep[i].store (sq);
        }

        for (int i = 0; i < kNumStepped; ++i)
        {
            if (!smoothInit) smooth[i] = target[i];
            else smooth[i] += (target[i] - smooth[i]) * glide;
        }
        smoothInit = true;

        voc::Params p;
        p.bands       = (int) std::lround (target[0]);   // whole number: switches instantly
        p.lowHz       = smooth[1];
        p.highHz      = smooth[2];
        p.sharp       = smooth[3];
        p.attackMs    = smooth[4];
        p.releaseMs   = smooth[5];
        p.scLevel     = smooth[6];
        p.synthLevel  = smooth[7];
        p.noiseLevel  = smooth[8];
        p.pitchNote   = smooth[9];
        p.detuneCents = smooth[10];
        p.formant     = smooth[11];
        p.sibilance   = smooth[12];
        p.width       = smooth[13];
        p.dry         = smooth[14];
        p.gainDb      = smooth[15];
        vocoder.setParams (p);

        vocoder.process (modBuf.data() + start, haveSc ? scBuf.data() + start : nullptr,
                         outL.data() + start, outR.data() + start, len);
    }

    auto out = getBusBuffer (buffer, false, 0);
    if (out.getNumChannels() >= 1) out.copyFrom (0, 0, outL.data(), n);
    if (out.getNumChannels() >= 2) out.copyFrom (1, 0, outR.data(), n);
}

juce::AudioProcessorEditor* VocoderAudioProcessor::createEditor()
{
    return new VocoderEditor (*this);
}

void VocoderAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    if (auto old = state.getChildWithName ("STEPS"); old.isValid())
        state.removeChild (old, nullptr);

    juce::ValueTree stepsTree ("STEPS");
    for (int i = 0; i < kNumStepped; ++i)
    {
        juce::ValueTree c ("SEQ");
        c.setProperty ("id", kSteppedIDs[i], nullptr);
        c.setProperty ("data", juce::String (seq[i].serialize()), nullptr);
        c.setProperty ("free", seq[i].freeRun.load(), nullptr);
        c.setProperty ("on", seq[i].gridOn.load(), nullptr);
        stepsTree.appendChild (c, nullptr);
    }
    stepsTree.setProperty ("meter", lastMeter, nullptr);
    state.appendChild (stepsTree, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VocoderAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            loadStepsFromState();
        }
}

void VocoderAudioProcessor::loadStepsFromState()
{
    auto stepsTree = apvts.state.getChildWithName ("STEPS");
    if (!stepsTree.isValid()) return;

    for (auto& sq : seq) { sq.freeRun.store (false); sq.gridOn.store (false); }
    lastMeter = juce::jlimit (1, steps::kMaxSteps, (int) stepsTree.getProperty ("meter", 16));

    for (int c = 0; c < stepsTree.getNumChildren(); ++c)
    {
        auto child = stepsTree.getChild (c);
        const auto id = child["id"].toString();
        for (int i = 0; i < kNumStepped; ++i)
            if (id == kSteppedIDs[i])
            {
                seq[i].deserialize (child["data"].toString().toStdString());
                seq[i].freeRun.store ((bool) child.getProperty ("free", false));
                // older sessions have no "on" flag: a grid that already holds work counts as on
                seq[i].gridOn.store (child.hasProperty ("on")
                                         ? (bool) child.getProperty ("on")
                                         : (seq[i].hasAny() || seq[i].getCount() != 16 || seq[i].freeRun.load()));
            }
    }
    apvts.state.removeChild (stepsTree, nullptr);   // seq[] is the source of truth
    smoothInit = false;
    for (auto& r : resolver) r.reset();
    for (auto& f : follower) f.reset();
}

void VocoderAudioProcessor::stepsEdited()
{
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocoderAudioProcessor();
}
