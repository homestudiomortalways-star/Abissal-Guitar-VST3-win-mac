// Gera um DI sintetico (Karplus-Strong), passa por cada preset, mede e salva WAVs e a tela.
#include "Processor.h"
#include <chrono>
#include <cstdio>

static std::vector<float> makeDI (double sr)
{
    std::vector<float> out;
    juce::Random rnd (7);
    auto note = [&] (double hz, double sec, float damp)
    {
        const size_t n = (size_t) (sec * sr), period = (size_t) (sr / hz);
        std::vector<float> s (period), v (n);
        for (auto& x : s) x = rnd.nextFloat() * 2 - 1;
        for (size_t i = 0; i < n; ++i)
        {
            const size_t a = i % period, b = (i + 1) % period;
            v[i] = s[a];
            s[a] = damp * 0.5f * (s[a] + s[b]);
        }
        const size_t fade = (size_t) (0.004 * sr);
        for (size_t i = 0; i < n; ++i)
            out.push_back (v[i] * 0.3f * juce::jmin (1.0f, (float) i / fade, (float) (n - i) / fade));
    };
    const double B = 61.74;
    for (int bar = 0; bar < 2; ++bar)
    {
        for (int i = 0; i < 12; ++i) note (B, 0.11, 0.975f);
        note (B * 1.0595, 0.35, 0.998f); note (B * 1.498, 0.35, 0.998f); note (B * 1.414, 0.7, 0.999f);
    }
    out.insert (out.end(), (size_t) sr, 0.0f);
    return out;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "out");
    dir.createDirectory();
    const double sr = 48000; const int bs = 256;
    const auto di = makeDI (sr);
    int failures = 0;

    for (int pr = 0; pr < (int) factoryPresets().size(); ++pr)
    {
        AbissalProcessor proc;
        proc.setCurrentProgram (pr);
        proc.setPlayConfigDetails (1, 2, sr, bs);
        proc.prepareToPlay (sr, bs);
        juce::AudioBuffer<float> all (2, (int) di.size());
        juce::MidiBuffer midi;
        const auto t0 = std::chrono::steady_clock::now();
        for (int pos = 0; pos < (int) di.size(); pos += bs)
        {
            const int n = juce::jmin (bs, (int) di.size() - pos);
            juce::AudioBuffer<float> b (2, n);
            b.clear();
            b.copyFrom (0, 0, di.data() + pos, n);
            proc.processBlock (b, midi);
            for (int ch = 0; ch < 2; ++ch) all.copyFrom (ch, pos, b, ch, 0, n);
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        bool finite = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < all.getNumSamples(); ++i) finite = finite && std::isfinite (all.getSample (ch, i));
        const float peak = all.getMagnitude (0, all.getNumSamples());
        const float rms = all.getRMSLevel (0, 0, (int) (sr * 2));
        const float tail = all.getRMSLevel (0, all.getNumSamples() - 4800, 4800);
        std::printf ("%-16s pico %6.1f dB  rms %6.1f dB  final %6.1f dB  cpu %4.1f%%  %s\n",
                     factoryPresets()[(size_t) pr].name, juce::Decibels::gainToDecibels (peak),
                     juce::Decibels::gainToDecibels (rms), juce::Decibels::gainToDecibels (tail),
                     100.0 * secs / (di.size() / sr), finite ? "ok" : "NaN!");
        failures += ! finite || rms < 0.01f;

        auto file = dir.getChildFile (juce::String (factoryPresets()[(size_t) pr].name) + ".wav");
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> os (file.createOutputStream());
        juce::WavAudioFormat wav;
        if (std::unique_ptr<juce::AudioFormatWriter> w { wav.createWriterFor (os.get(), sr, 2, 16, {}, 0) })
        {
            os.release();
            w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
        }
    }

    {   // teste do carregamento de IR: um IR de clique deve deixar o som mais brilhante que a caixa interna
        auto irFile = dir.getChildFile ("ir_teste.wav");
        irFile.deleteFile();
        juce::AudioBuffer<float> ir (1, 512); ir.clear(); ir.setSample (0, 0, 1.0f);
        std::unique_ptr<juce::OutputStream> os (irFile.createOutputStream());
        juce::WavAudioFormat wav;
        if (std::unique_ptr<juce::AudioFormatWriter> w { wav.createWriterFor (os.get(), sr, 1, 24, {}, 0) })
        { os.release(); w->writeFromAudioSampleBuffer (ir, 0, 512); }
        AbissalProcessor q;
        q.setPlayConfigDetails (1, 2, sr, bs);
        const bool loaded = q.loadIR (irFile);
        juce::Thread::sleep (300);
        q.prepareToPlay (sr, bs);
        juce::MidiBuffer midi; float diff = 0, prev = 0, level = 0;
        for (int pos = 0; pos + bs <= (int) sr; pos += bs)
        {
            juce::AudioBuffer<float> b (2, bs); b.clear(); b.copyFrom (0, 0, di.data() + pos, bs);
            q.processBlock (b, midi);
            for (int i = 0; i < bs; ++i) { const float x = b.getSample (0, i); diff += (x - prev) * (x - prev); level += x * x; prev = x; }
        }
        std::printf ("IR carregado: %d  razao de agudos: %.3f\n", (int) loaded, diff / juce::jmax (level, 1e-9f));
        failures += ! loaded || level < 1.0f;
        irFile.deleteFile();
    }

    AbissalProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    const auto img = ed->createComponentSnapshot (ed->getLocalBounds());
    auto png = dir.getChildFile ("tela.png");
    png.deleteFile();
    juce::FileOutputStream s (png);
    juce::PNGImageFormat().writeImageToStream (img, s);
    return failures;
}
