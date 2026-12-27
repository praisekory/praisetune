// Offline test of the pitch-correction engine (no JUCE needed).
//   g++ -O2 -std=c++17 -I../Source test_dsp.cpp -o test_dsp && ./test_dsp
#include "PitchCorrector.h"
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <random>

using namespace praisetune;

static void writeWav (const char* path, const std::vector<float>& x, int sr)
{
    std::ofstream f (path, std::ios::binary);
    auto w32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); };
    auto w16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    const uint32_t dataBytes = (uint32_t) x.size() * 2;
    f.write ("RIFF", 4); w32 (36 + dataBytes); f.write ("WAVEfmt ", 8);
    w32 (16); w16 (1); w16 (1); w32 ((uint32_t) sr); w32 ((uint32_t) sr * 2); w16 (2); w16 (16);
    f.write ("data", 4); w32 (dataBytes);
    for (float s : x) { int v = (int) std::lround (std::clamp (s, -1.0f, 1.0f) * 32767.0f); w16 ((uint16_t) (int16_t) v); }
}

// Voice-like test signal: harmonic stack with formant-ish rolloff, pitch follows f(t)
template <typename F>
static std::vector<float> makeVoice (int sr, double seconds, F pitchAt)
{
    std::vector<float> out ((size_t) (sr * seconds));
    double phase = 0.0;
    std::mt19937 rng (1);
    std::normal_distribution<float> noise (0.0f, 0.003f);
    for (size_t i = 0; i < out.size(); ++i)
    {
        const double t = (double) i / sr;
        const double f0 = pitchAt (t);
        phase += f0 / sr;
        double s = 0.0;
        for (int h = 1; h <= 20 && h * f0 < sr * 0.45; ++h)
        {
            const double formant = std::exp (-std::pow ((h * f0 - 700.0) / 600.0, 2.0)) + 0.4 / h;
            s += formant * std::sin (2.0 * M_PI * h * phase);
        }
        const double env = std::min (1.0, t * 20.0) * std::min (1.0, (seconds - t) * 20.0);
        out[i] = (float) (0.25 * s * env) + noise (rng);
    }
    return out;
}

// Measure pitch over the whole signal with YIN, report median cents error vs nearest target
static void measure (const char* label, const std::vector<float>& x, int sr,
                     double tStart, double tEnd, double expectHz)
{
    YinDetector yin;
    yin.prepare (sr, 70.0f, 1000.0f);
    const int len = yin.requiredLength();
    std::vector<double> cents;
    for (int pos = (int) (tStart * sr); pos + len < (int) (tEnd * sr); pos += sr / 100)
    {
        float hz = yin.detect (x.data() + pos);
        if (hz > 0) cents.push_back (1200.0 * std::log2 (hz / expectHz));
    }
    std::sort (cents.begin(), cents.end());
    if (cents.empty()) { std::printf ("%-34s no pitch detected!\n", label); return; }
    const double med = cents[cents.size() / 2];
    const double p10 = cents[cents.size() / 10], p90 = cents[cents.size() * 9 / 10];
    std::printf ("%-34s median %+7.1f cents  (p10 %+7.1f, p90 %+7.1f) vs %.1f Hz\n",
                 label, med, p10, p90, expectHz);
}

int main()
{
    for (int sr : { 44100, 48000, 96000 })
    {
        std::printf ("\n=== sample rate %d ===\n", sr);

        // 1) steady but out of tune: 452 Hz (A4 + 47 cents) -> should land on 440
        {
            auto in = makeVoice (sr, 2.0, [] (double) { return 452.0; });
            auto out = in;
            PitchCorrector pc; pc.prepare (sr);
            PitchCorrector::Params p; p.retuneMs = 0; p.scale = Scale::Chromatic; pc.setParams (p);
            for (size_t i = 0; i < out.size(); i += 512) pc.process (out.data() + i, (int) std::min<size_t> (512, out.size() - i));
            measure ("input 452 Hz", in, sr, 0.3, 1.8, 440.0);
            measure ("output (chromatic, hard)", out, sr, 0.3, 1.8, 440.0);
            if (sr == 44100) { writeWav ("demo_steady_before.wav", in, sr); writeWav ("demo_steady_after.wav", out, sr); }
        }

        // 2) low male-ish voice, flat: 105 Hz (G#2 = 103.83) -> C major should pick G2 (98) or A2 (110)
        {
            auto in = makeVoice (sr, 2.0, [] (double) { return 106.0; });
            auto out = in;
            PitchCorrector pc; pc.prepare (sr);
            PitchCorrector::Params p; p.retuneMs = 0; p.scale = Scale::Major; p.key = 0; pc.setParams (p);
            for (size_t i = 0; i < out.size(); i += 256) pc.process (out.data() + i, (int) std::min<size_t> (256, out.size() - i));
            measure ("input 106 Hz", in, sr, 0.3, 1.8, 110.0);
            measure ("output (C major -> A2 110 Hz)", out, sr, 0.3, 1.8, 110.0);
        }

        // 3) sloppy glide + vibrato, C major, medium retune
        {
            auto pitch = [] (double t) { return 300.0 * std::pow (2.0, (t * 0.4) / 12.0) * (1.0 + 0.004 * std::sin (2 * M_PI * 5.5 * t)); };
            auto in = makeVoice (sr, 3.0, pitch);
            auto out = in;
            PitchCorrector pc; pc.prepare (sr);
            PitchCorrector::Params p; p.retuneMs = 0; p.scale = Scale::Major; pc.setParams (p);
            for (size_t i = 0; i < out.size(); i += 480) pc.process (out.data() + i, (int) std::min<size_t> (480, out.size() - i));
            // 300 Hz -> ~D4 (293.66); glide is +1.2 st over 3 s, D4 stays nearest until ~E4 boundary
            measure ("glide input", in, sr, 0.3, 1.2, 293.66);
            measure ("glide output (C major, hard)", out, sr, 0.3, 1.2, 293.66);
            if (sr == 44100) { writeWav ("demo_glide_before.wav", in, sr); writeWav ("demo_glide_after.wav", out, sr); }
        }

        // 4) transpose +12 sanity
        {
            auto in = makeVoice (sr, 2.0, [] (double) { return 220.0; });
            auto out = in;
            PitchCorrector pc; pc.prepare (sr);
            PitchCorrector::Params p; p.retuneMs = 50; p.transpose = 12.0f; pc.setParams (p);
            for (size_t i = 0; i < out.size(); i += 512) pc.process (out.data() + i, (int) std::min<size_t> (512, out.size() - i));
            measure ("transpose +12 output", out, sr, 0.4, 1.8, 440.0);
        }

        PitchCorrector pc; pc.prepare (sr);
        std::printf ("reported latency: %d samples (%.1f ms)\n", pc.getLatencySamples(), 1000.0 * pc.getLatencySamples() / sr);
    }
    return 0;
}
