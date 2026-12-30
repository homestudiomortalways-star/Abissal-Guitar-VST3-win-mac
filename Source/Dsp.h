#pragma once
#include <juce_dsp/juce_dsp.h>

namespace abissal
{
using Filter = juce::dsp::IIR::Filter<float>;
using AC = juce::dsp::IIR::ArrayCoefficients<float>;

inline float db (float d) { return juce::Decibels::decibelsToGain (d); }

struct Biquad
{
    Filter f;
    Biquad() { *f.coefficients = std::array<float, 6> { 1, 0, 0, 1, 0, 0 }; }
    void set (const std::array<float, 6>& c) { *f.coefficients = c; }
    void set (const std::array<float, 4>& c) { *f.coefficients = c; }
    float operator() (float x) { return f.processSample (x); }
    void reset() { f.reset(); }
};

/** Noise gate com histerese. A deteccao usa o sinal limpo; o ganho e aplicado depois da distorcao. */
struct Gate
{
    double sr = 48000;
    float env = 0, gain = 0;
    int hold = 0;
    bool open = false;

    void prepare (double s) { sr = s; env = gain = 0; hold = 0; open = false; }

    float process (float key, float thresholdDb)
    {
        const float a = std::abs (key);
        const float rel = std::exp (-1.0f / (float) (0.010 * sr));
        env = a > env ? a : rel * env + (1.0f - rel) * a;

        const float th = db (thresholdDb);
        if (env > th)                    { open = true; hold = (int) (0.020 * sr); }
        else if (env < th * 0.5f)        { if (hold > 0) --hold; else open = false; }

        const float t = open ? 0.0008f : 0.035f;
        const float c = std::exp (-1.0f / (float) (t * sr));
        gain = c * gain + (1.0f - c) * (open ? 1.0f : 0.0f);
        return gain;
    }
};

/** Pedal + preamp + power amp. Roda em taxa sobreamostrada (8x). */
struct Amp
{
    struct Params { int pedal; float drive, tight, gain, bass, mid, treble, presence, depth, master; int channel; };

    double sr = 384000;
    Biquad pHp, pPeak, pLp, sLow, sMid, sHigh;             // pedais
    Biquad inHp, c1, hp2, lp2, hp3, lp3, hp4, lp4;          // preamp
    Biquad bass, mid, treble, presence, depth, outHp;       // tone stack e power

    void prepare (double s) { sr = s; reset(); }
    void reset()
    {
        for (auto* b : { &pHp, &pPeak, &pLp, &sLow, &sMid, &sHigh, &inHp, &c1, &hp2, &lp2, &hp3, &lp3,
                         &hp4, &lp4, &bass, &mid, &treble, &presence, &depth, &outHp })
            b->reset();
    }

    void update (const Params& p)
    {
        pHp.set (AC::makeFirstOrderHighPass (sr, 250.0f + 550.0f * p.tight));
        pPeak.set (AC::makePeakFilter (sr, 800.0f, 0.7f, db (6.0f)));
        pLp.set (AC::makeLowPass (sr, 5200.0f, 0.7f));

        // "Serra": mids graves e agudos empurrados, no espirito do timbre sueco
        sLow.set  (AC::makePeakFilter (sr, 110.0f, 1.0f, db (9.0f)));
        sMid.set  (AC::makePeakFilter (sr, 950.0f, 1.1f, db (15.0f)));
        sHigh.set (AC::makePeakFilter (sr, 1500.0f, 1.4f, db (10.0f)));

        inHp.set (AC::makeFirstOrderHighPass (sr, 40.0f + 180.0f * p.tight));
        c1.set  (AC::makeHighShelf (sr, 900.0f, 0.6f, db (p.channel == 0 ? 3.0f : 7.0f)));
        hp2.set (AC::makeFirstOrderHighPass (sr, p.channel == 2 ? 180.0f : 110.0f));
        lp2.set (AC::makeFirstOrderLowPass (sr, 9000.0f));
        hp3.set (AC::makeFirstOrderHighPass (sr, 90.0f));
        lp3.set (AC::makeFirstOrderLowPass (sr, 7500.0f));
        hp4.set (AC::makeFirstOrderHighPass (sr, 60.0f));
        lp4.set (AC::makeFirstOrderLowPass (sr, 11000.0f));

        bass.set     (AC::makeLowShelf  (sr, 130.0f, 0.7f, db (p.bass)));
        mid.set      (AC::makePeakFilter (sr, 650.0f, 0.8f, db (p.mid - 3.0f)));
        treble.set   (AC::makeHighShelf (sr, 2200.0f, 0.7f, db (p.treble)));
        presence.set (AC::makePeakFilter (sr, 3800.0f, 0.7f, db (p.presence)));
        depth.set    (AC::makePeakFilter (sr, 95.0f, 1.0f, db (p.depth)));
        outHp.set    (AC::makeFirstOrderHighPass (sr, 25.0f));
    }

    // valvula assimetrica: desloca o ponto de operacao e remove o offset em repouso
    static float tube (float x, float bias) { return std::tanh (x + bias) - std::tanh (bias); }

    float process (float x, const Params& p)
    {
        if (p.pedal == 1)       // boost "tight"
        {
            const float h = pHp (x);
            const float clip = std::tanh (h * db (6.0f + 30.0f * p.drive));
            x = pLp (pPeak (h * 2.0f + clip * 0.35f));
        }
        else if (p.pedal == 2)  // serra eletrica
        {
            float y = std::tanh (pHp (x) * 0.4f * db (20.0f + 30.0f * p.drive) + 0.15f);
            y = juce::jlimit (-0.6f, 0.6f, y * 1.4f);
            x = pLp (sHigh (sMid (sLow (y)))) * 0.12f;
        }

        const float g = p.gain;
        const float base = p.channel == 0 ? 6.0f : p.channel == 1 ? 14.0f : 18.0f;

        x = inHp (x);
        x = tube (c1 (x) * db (base + 18.0f * g), 0.25f);
        x = lp2 (hp2 (x));
        x = tube (x * db (6.0f + 16.0f * g), -0.35f);
        x = lp3 (hp3 (x));
        if (p.channel > 0) x = tube (x * db (4.0f + 14.0f * g), 0.2f);
        if (p.channel > 1) x = tube (lp4 (hp4 (x)) * db (8.0f), -0.15f);

        x = treble (mid (bass (x))) * 0.5f;
        x = std::tanh (x * db (p.master * 18.0f)) / (1.0f + 0.5f * p.master);   // power amp
        return outHp (depth (presence (x)));
    }
};

/** Caixa 4x12 modelada por filtros (usada quando nao ha IR carregado). */
struct Cab
{
    double sr = 48000;
    Biquad hp1, hp2, thump, box, honk, bite, edge, lp1, lp2, lp3;

    void prepare (double s) { sr = s; reset(); }
    void reset() { for (auto* b : { &hp1, &hp2, &thump, &box, &honk, &bite, &edge, &lp1, &lp2, &lp3 }) b->reset(); }

    /** mic: 0 = borda do cone (escuro), 1 = centro (brilhante) */
    void update (float mic)
    {
        auto f = [this] (float hz) { return juce::jmin (hz, (float) sr * 0.45f); };
        hp1.set (AC::makeHighPass (sr, 70.0f, 0.8f));
        hp2.set (AC::makeFirstOrderHighPass (sr, 60.0f));
        thump.set (AC::makePeakFilter (sr, 115.0f, 1.4f, db (5.0f - 2.0f * mic)));
        box.set  (AC::makePeakFilter (sr, 420.0f, 1.0f, db (-5.0f)));
        honk.set (AC::makePeakFilter (sr, 1300.0f, 1.2f, db (1.5f)));
        bite.set (AC::makePeakFilter (sr, f (2400.0f), 1.5f, db (2.0f + 4.0f * mic)));
        edge.set (AC::makePeakFilter (sr, f (3900.0f), 2.5f, db (-1.0f + 5.0f * mic)));
        const float cut = 4200.0f + 1800.0f * mic;
        lp1.set (AC::makeLowPass (sr, f (cut), 0.6f));
        lp2.set (AC::makeLowPass (sr, f (cut * 1.15f), 1.2f));
        lp3.set (AC::makeFirstOrderLowPass (sr, f (7000.0f)));
    }

    float process (float x) { return lp3 (lp2 (lp1 (edge (bite (honk (box (thump (hp2 (hp1 (x)))))))))); }
};
}
