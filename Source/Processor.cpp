#include "Processor.h"
using namespace abissal;

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list = {
        { "Cripta 1990",    { {"pedal",1},{"drive",.25f},{"tight",.35f},{"channel",1},{"gain",.6f},{"bass",2},{"mid",0},{"treble",1},{"presence",2},{"depth",3},{"master",.45f},{"gate",-52},{"mic",.45f},{"doubler",1},{"reverb",.08f} } },
        { "Motosserra",     { {"pedal",2},{"drive",.9f},{"tight",.1f},{"channel",0},{"gain",.35f},{"bass",3},{"mid",2},{"treble",0},{"presence",1},{"depth",3},{"master",.35f},{"gate",-48},{"mic",.5f},{"doubler",1},{"reverb",.06f} } },
        { "Lamina Moderna", { {"pedal",1},{"drive",.15f},{"tight",.7f},{"channel",2},{"gain",.5f},{"bass",1},{"mid",-1},{"treble",2},{"presence",3},{"depth",2},{"master",.3f},{"gate",-46},{"mic",.65f},{"doubler",0},{"reverb",0} } },
        { "Vazio Cosmico",  { {"pedal",1},{"drive",.4f},{"tight",.3f},{"channel",1},{"gain",.55f},{"bass",2},{"mid",1},{"treble",0},{"presence",1},{"depth",4},{"master",.5f},{"gate",-58},{"mic",.3f},{"doubler",1},{"delaymix",.28f},{"delayms",480},{"feedback",.45f},{"reverb",.4f} } },
    };
    return list;
}

juce::AudioProcessorValueTreeState::ParameterLayout AbissalProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&l] (const char* id, const char* name, float lo, float hi, float def, const char* unit = "")
    {
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
               juce::NormalisableRange<float> (lo, hi, (hi - lo) > 20 ? 0.1f : 0.01f), def,
               juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto c = [&l] (const char* id, const char* name, juce::StringArray items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };
    f ("input", "Entrada", -18, 24, 0, "dB");      f ("gate", "Gate", -80, -20, -52, "dB");
    c ("pedal", "Pedal", { "Desligado", "Boost", "Serra" }, 1);
    f ("drive", "Drive", 0, 1, .25f);              f ("tight", "Tight", 0, 1, .35f);
    c ("channel", "Canal", { "Crunch", "Morte", "Abismo" }, 1);
    f ("gain", "Ganho", 0, 1, .6f);                f ("bass", "Graves", -12, 12, 2, "dB");
    f ("mid", "Medios", -12, 12, 0, "dB");         f ("treble", "Agudos", -12, 12, 1, "dB");
    f ("presence", "Presenca", -12, 12, 2, "dB");  f ("depth", "Depth", -12, 12, 3, "dB");
    f ("master", "Master", 0, 1, .45f);            f ("mic", "Microfone", 0, 1, .45f);
    f ("eqlow", "EQ 100 Hz", -12, 12, 0, "dB");    f ("eqmid", "EQ 750 Hz", -12, 12, 0, "dB");
    f ("eqhigh", "EQ 5 kHz", -12, 12, 0, "dB");    c ("doubler", "Dobra estereo", { "Nao", "Sim" }, 1);
    f ("delaymix", "Delay", 0, 1, 0);              f ("delayms", "Tempo", 40, 1000, 380, "ms");
    f ("feedback", "Repeticoes", 0, .9f, .3f);     f ("reverb", "Reverb", 0, 1, .08f);
    f ("output", "Saida", -36, 12, 0, "dB");
    return l;
}

AbissalProcessor::AbissalProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::mono(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ABISSAL", layout()) {}

bool AbissalProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    const auto mono_ = juce::AudioChannelSet::mono(), st = juce::AudioChannelSet::stereo();
    return (in == mono_ || in == st) && (out == mono_ || out == st);
}

void AbissalProcessor::prepareToPlay (double s, int block)
{
    sr = s; maxBlock = juce::jmax (1, block);
    mono.setSize (1, maxBlock); key.setSize (1, maxBlock);
    os.initProcessing ((size_t) maxBlock); os.reset();
    setLatencySamples (juce::roundToInt (os.getLatencyInSamples()));
    gate.prepare (sr); amp.prepare (sr * 8); cab.prepare (sr);
    for (auto* b : { &low, &midEq, &high }) b->reset();
    conv.prepare ({ sr, (juce::uint32) maxBlock, 1 });
    const juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 1 };
    const int maxDelay = (int) (sr * 1.05);
    for (auto* d : { &delayL, &delayR }) { d->setMaximumDelayInSamples (maxDelay); d->prepare (spec); d->reset(); }
    doubler.prepare (spec); doubler.reset();
    reverb.setSampleRate (sr); reverb.reset();
    inGain.reset (sr, .02); outGain.reset (sr, .02); delayTime.reset (sr, .2);
    inGain.setCurrentAndTargetValue (db (p ("input")));
    outGain.setCurrentAndTargetValue (db (p ("output")));
    delayTime.setCurrentAndTargetValue (p ("delayms") * 0.001f * (float) sr);
    fbL = fbR = 0;
}

void AbissalProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();

    Amp::Params ap { (int) p ("pedal"), p ("drive"), p ("tight"), p ("gain"), p ("bass"), p ("mid"),
                     p ("treble"), p ("presence"), p ("depth"), p ("master"), (int) p ("channel") };
    amp.update (ap);
    cab.update (p ("mic"));
    low.set   (AC::makeLowShelf   (sr, 100.0f, 0.7f, db (p ("eqlow"))));
    midEq.set (AC::makePeakFilter (sr, 750.0f, 0.9f, db (p ("eqmid"))));
    high.set  (AC::makeHighShelf  (sr, 5000.0f, 0.7f, db (p ("eqhigh"))));
    inGain.setTargetValue (db (p ("input")));
    outGain.setTargetValue (db (p ("output")));
    delayTime.setTargetValue (p ("delayms") * 0.001f * (float) sr);

    juce::Reverb::Parameters rv;
    const float wet = p ("reverb");
    rv.roomSize = 0.82f; rv.damping = 0.55f; rv.width = 1.0f;
    rv.wetLevel = wet * 0.25f; rv.dryLevel = 0.5f;           // dry 0.5 = ganho unitario no juce::Reverb
    reverb.setParameters (rv);

    const bool stereoOut = getTotalNumOutputChannels() > 1;
    const bool dbl = p ("doubler") > 0.5f;
    const float mix = p ("delaymix"), fb = p ("feedback");

    // hosts podem mandar blocos maiores que o anunciado: processa em fatias
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - start);
        auto* m = mono.getWritePointer (0);
        auto* k = key.getWritePointer (0);
        const float* in = buffer.getReadPointer (0) + start;   // guitarra no canal 1
        for (int i = 0; i < n; ++i) k[i] = m[i] = in[i] * inGain.getNextValue();

        juce::dsp::AudioBlock<float> block (mono.getArrayOfWritePointers(), 1, (size_t) n);
        auto up = os.processSamplesUp (block);
        auto* u = up.getChannelPointer (0);
        for (size_t i = 0; i < up.getNumSamples(); ++i) u[i] = amp.process (u[i], ap);
        os.processSamplesDown (block);

        const float th = p ("gate");
        for (int i = 0; i < n; ++i) m[i] *= gate.process (k[i], th);

        if (irActive.load() && conv.getCurrentIRSize() > 1)
        {
            juce::dsp::ProcessContextReplacing<float> ctx (block);
            conv.process (ctx);
        }
        else
            for (int i = 0; i < n; ++i) m[i] = cab.process (m[i]) * 0.8f;

        auto* L = buffer.getWritePointer (0) + start;
        auto* R = stereoOut ? buffer.getWritePointer (1) + start : nullptr;
        for (int i = 0; i < n; ++i)
        {
            const float x = high (midEq (low (m[i])));
            doubler.pushSample (0, x);
            const float late = doubler.popSample (0, (float) (0.014 * sr));
            float l = x, r = (dbl && stereoOut) ? late : x;

            const float t = delayTime.getNextValue();
            const float dl = delayL.popSample (0, t), dr = delayR.popSample (0, t);
            fbL += 0.35f * (dl - fbL); fbR += 0.35f * (dr - fbR);     // repeticoes escuras
            delayL.pushSample (0, l + fbL * fb);
            delayR.pushSample (0, r + fbR * fb);
            L[i] = l + dl * mix;
            if (R != nullptr) R[i] = r + dr * mix;
        }

        if (R != nullptr) reverb.processStereo (L, R, n); else reverb.processMono (L, n);

        for (int i = 0; i < n; ++i)
        {
            const float g = outGain.getNextValue() * 0.5f;
            L[i] = juce::jlimit (-1.0f, 1.0f, L[i] * g);
            if (R != nullptr) R[i] = juce::jlimit (-1.0f, 1.0f, R[i] * g);
        }
    }
}

void AbissalProcessor::setCurrentProgram (int i)
{
    if (i < 0 || i >= getNumPrograms()) return;
    program = i;
    auto set = [this] (const char* id, float v)
    {
        if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v));
    };
    for (auto* id : { "eqlow", "eqmid", "eqhigh", "delaymix" }) set (id, 0);
    set ("delayms", 380); set ("feedback", .3f);
    for (auto& [id, v] : factoryPresets()[(size_t) i].values) set (id, v);
}

bool AbissalProcessor::loadIR (const juce::File& file)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 2) return false;
    conv.loadImpulseResponse (file, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::yes,
                              (size_t) (reader->sampleRate * 0.5), juce::dsp::Convolution::Normalise::yes);
    apvts.state.setProperty ("ir", file.getFullPathName(), nullptr);
    irActive = true;
    return true;
}

void AbissalProcessor::clearIR() { irActive = false; apvts.state.removeProperty ("ir", nullptr); }

juce::String AbissalProcessor::irName() const
{
    const auto path = apvts.state.getProperty ("ir").toString();
    return path.isEmpty() ? juce::String ("Caixa 4x12 interna") : juce::File (path).getFileNameWithoutExtension();
}

void AbissalProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", program, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void AbissalProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    program = juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("program", 0));
    const juce::File ir (apvts.state.getProperty ("ir").toString());
    irActive = false;
    if (apvts.state.hasProperty ("ir") && ir.existsAsFile()) loadIR (ir);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AbissalProcessor(); }
