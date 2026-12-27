// PitchCorrector.h
// Framework-independent real-time pitch correction engine.
//   * Pitch detection: YIN (de Cheveigne & Kawahara, 2002)
//   * Pitch shifting:  two-grain delay-line shifter whose grains are re-aligned
//                      to the detected pitch period (PSOLA-style), which avoids
//                      the phasing/comb artifacts of a plain granular shifter.
//   * Correction:      snap detected note to a key/scale, smoothed by "retune speed".
//
// No allocations happen inside process(); call prepare() from a non-audio thread.

#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace praisetune
{

enum class Scale
{
    Chromatic = 0,
    Major,
    NaturalMinor,
    HarmonicMinor,
    MajorPentatonic,
    MinorPentatonic,
    Blues,
    NumScales
};

inline const bool* scaleMask (Scale s)
{
    static const bool masks[(int) Scale::NumScales][12] = {
        // C  C# D  D# E  F  F# G  G# A  A# B
        { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }, // Chromatic
        { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 }, // Major
        { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 }, // Natural minor
        { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 0, 1 }, // Harmonic minor
        { 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0 }, // Major pentatonic
        { 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0 }, // Minor pentatonic
        { 1, 0, 0, 1, 0, 1, 1, 1, 0, 0, 1, 0 }, // Blues
    };
    return masks[(int) s];
}

//==============================================================================
class YinDetector
{
public:
    void prepare (double sampleRate, float minHz, float maxHz)
    {
        fs     = sampleRate;
        maxLag = (int) std::ceil (fs / minHz) + 2;
        minLag = std::max (2, (int) std::floor (fs / maxHz));
        window = maxLag;
        diff.assign ((size_t) maxLag + 2, 0.0f);
    }

    /** Samples needed in the analysis buffer. */
    int requiredLength() const { return window + maxLag + 2; }

    /** Returns detected frequency in Hz, or 0 if unvoiced / unreliable. */
    float detect (const float* x, float threshold = 0.15f)
    {
        // energy gate
        double energy = 0.0;
        for (int j = 0; j < window; ++j)
            energy += (double) x[j] * x[j];
        if (energy / window < 1.0e-7)   // ~ -70 dBFS
            return 0.0f;

        // difference function
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            float sum = 0.0f;
            const float* a = x;
            const float* b = x + tau;
            for (int j = 0; j < window; ++j)
            {
                const float d = a[j] - b[j];
                sum += d * d;
            }
            diff[(size_t) tau] = sum;
        }

        // cumulative mean normalised difference
        diff[0] = 1.0f;
        double running = 0.0;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            running += diff[(size_t) tau];
            diff[(size_t) tau] = running > 0.0 ? (float) (diff[(size_t) tau] * tau / running) : 1.0f;
        }

        // absolute threshold -> first dip, then walk to its local minimum
        int tauEst = -1;
        for (int tau = minLag; tau < maxLag; ++tau)
        {
            if (diff[(size_t) tau] < threshold)
            {
                while (tau + 1 < maxLag && diff[(size_t) tau + 1] < diff[(size_t) tau])
                    ++tau;
                tauEst = tau;
                break;
            }
        }
        if (tauEst < 0)
            return 0.0f;

        lastClarity = 1.0f - diff[(size_t) tauEst];

        // parabolic interpolation
        double betterTau = tauEst;
        if (tauEst > 1 && tauEst < maxLag)
        {
            const double s0 = diff[(size_t) tauEst - 1];
            const double s1 = diff[(size_t) tauEst];
            const double s2 = diff[(size_t) tauEst + 1];
            const double denom = 2.0 * (2.0 * s1 - s2 - s0);
            if (std::abs (denom) > 1.0e-12)
                betterTau = tauEst + (s2 - s0) / denom;
        }
        return (float) (fs / betterTau);
    }

    float getClarity() const { return lastClarity; }

private:
    double fs = 44100.0;
    int minLag = 2, maxLag = 600, window = 600;
    float lastClarity = 0.0f;
    std::vector<float> diff;
};

//==============================================================================
class PitchCorrector
{
public:
    struct Params
    {
        int   key        = 0;               // 0 = C ... 11 = B
        Scale scale      = Scale::Chromatic;
        float retuneMs   = 20.0f;           // 0 = instant (hard-tune effect)
        float amount     = 1.0f;            // 0..1, how much correction to apply
        float transpose  = 0.0f;            // semitones
        float mix        = 1.0f;            // 0 = dry, 1 = wet
    };

    static constexpr float kMinHz = 70.0f;
    static constexpr float kMaxHz = 1000.0f;

    void prepare (double sampleRate)
    {
        fs = sampleRate;

        yin.prepare (fs, kMinHz, kMaxHz);
        analysisLen = yin.requiredLength();
        history.assign ((size_t) analysisLen, 0.0f);
        scratch.assign ((size_t) analysisLen, 0.0f);
        hop = std::max (64, (int) std::round (fs * 0.005)); // analyse every ~5 ms

        maxPeriod = fs / kMinHz;
        grainLen  = std::round (fs * 0.030);                // 30 ms grains
        minDelay  = std::ceil (maxPeriod * 0.5) + 4.0;

        const int needed = (int) (minDelay + grainLen + maxPeriod + 16);
        int size = 1;
        while (size < needed) size <<= 1;
        delayBuf.assign ((size_t) size, 0.0f);
        delayMask = size - 1;

        reset();
    }

    void reset()
    {
        std::fill (history.begin(), history.end(), 0.0f);
        std::fill (delayBuf.begin(), delayBuf.end(), 0.0f);
        histPos = 0;
        writePos = 0;
        hopCounter = 0;

        voiced = false;
        period = 0.0;
        currentShift = targetShift = 0.0;
        targetNote = -1;
        detectedHz = 0.0f;
        detectedMidi = 0.0f;

        const double mid = minDelay + grainLen * 0.5;
        taps[0] = { mid, 0.0 };
        taps[1] = { mid, 0.5 };
    }

    void setParams (const Params& p) { params = p; }

    /** Latency in samples to report to the host. */
    int getLatencySamples() const { return (int) std::round (minDelay + grainLen * 0.5); }

    /** Mono, in-place. */
    void process (float* data, int numSamples)
    {
        const double retuneSec = std::max (0.0, (double) params.retuneMs * 0.001);
        const double coef = retuneSec <= 0.0005 ? 1.0 : 1.0 - std::exp (-1.0 / (retuneSec * fs));
        const double latency = getLatencySamples();
        const float wet = std::clamp (params.mix, 0.0f, 1.0f);
        const float dry = 1.0f - wet;

        for (int i = 0; i < numSamples; ++i)
        {
            const float x = data[i];

            delayBuf[(size_t) writePos] = x;
            history[(size_t) histPos] = x;
            if (++histPos >= analysisLen) histPos = 0;

            if (++hopCounter >= hop)
            {
                hopCounter = 0;
                analyse();
            }

            currentShift += (targetShift - currentShift) * coef;
            const double ratio = std::pow (2.0, currentShift / 12.0);
            const double rate  = 1.0 - ratio;  // change in read delay per sample
            // Fixed-length grains: each grain's read delay sweeps |rate|*grainLen
            // samples, which always stays inside the allowed delay window.
            const double phaseInc = 1.0 / grainLen;

            float out = 0.0f;
            for (int t = 0; t < 2; ++t)
            {
                Tap& tap = taps[t];
                tap.phase += phaseInc;
                if (tap.phase >= 1.0)
                {
                    tap.phase -= 1.0;
                    startGrain (tap, taps[1 - t], rate);
                }
                tap.delay += rate;
                tap.delay = std::clamp (tap.delay, 2.0, (double) delayMask - 4.0);

                const double s = std::sin (3.14159265358979323846 * tap.phase);
                out += (float) (s * s) * readDelay (tap.delay);
            }

            const float dryDelayed = readDelay (latency);
            data[i] = wet * out + dry * dryDelayed;

            writePos = (writePos + 1) & delayMask;
        }
    }

    // Read-outs for the GUI (call from audio thread, publish via atomics).
    float getDetectedHz() const     { return detectedHz; }
    float getDetectedMidi() const   { return detectedMidi; }
    int   getTargetNote() const     { return voiced ? targetNote : -1; }
    float getCurrentShift() const   { return (float) currentShift; }

    // Utility: nearest note in key/scale to a fractional MIDI note.
    static int snapToScale (double midi, int key, Scale scale)
    {
        const bool* mask = scaleMask (scale);
        const int centre = (int) std::lround (midi);
        int best = centre;
        double bestDist = 1.0e9;
        for (int n = centre - 6; n <= centre + 6; ++n)
        {
            if (! mask[((n - key) % 12 + 12) % 12]) continue;
            const double d = std::abs (midi - n);
            if (d < bestDist) { bestDist = d; best = n; }
        }
        return best;
    }

private:
    struct Tap { double delay; double phase; };

    float readDelay (double delay) const
    {
        // 4-point Hermite interpolation
        const double pos = (double) writePos - delay;
        const double fl  = std::floor (pos);
        const float  f   = (float) (pos - fl);
        const int    i1  = (int) fl;
        const float xm1 = delayBuf[(size_t) ((i1 - 1) & delayMask)];
        const float x0  = delayBuf[(size_t) ((i1)     & delayMask)];
        const float x1  = delayBuf[(size_t) ((i1 + 1) & delayMask)];
        const float x2  = delayBuf[(size_t) ((i1 + 2) & delayMask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    void startGrain (Tap& tap, const Tap& other, double rate)
    {
        // Where the new grain should start so that it sweeps across the
        // allowed delay window during its lifetime.
        double start;
        if (rate < -1.0e-6)      start = minDelay + grainLen;        // pitch up: delay shrinks
        else if (rate > 1.0e-6)  start = minDelay;                   // pitch down: delay grows
        else                     start = minDelay + grainLen * 0.5;

        if (voiced && period > 2.0)
        {
            // Align to the other (currently loudest) grain by a whole number of
            // pitch periods so the cross-fade is in phase.
            const double m = std::round ((start - other.delay) / period);
            double d = other.delay + m * period;
            const double lo = minDelay - period * 0.5;
            const double hi = minDelay + grainLen + period * 0.5;
            while (d < lo) d += period;
            while (d > hi) d -= period;
            start = d;
        }
        tap.delay = std::max (2.0, start);
    }

    void analyse()
    {
        // unwrap ring buffer into linear scratch (oldest first)
        const int n1 = analysisLen - histPos;
        std::copy (history.begin() + histPos, history.end(), scratch.begin());
        std::copy (history.begin(), history.begin() + histPos, scratch.begin() + n1);

        const float hz = yin.detect (scratch.data());
        if (hz <= 0.0f)
        {
            voiced = false;
            detectedHz = 0.0f;
            // keep the last correction while unvoiced (consonants, breaths) but
            // let transpose changes through
            targetShift = lastCorrection * params.amount + params.transpose;
            return;
        }

        voiced = true;
        detectedHz = hz;
        period = fs / hz;
        const double midi = 69.0 + 12.0 * std::log2 (hz / 440.0);
        detectedMidi = (float) midi;

        // note selection with a little hysteresis to stop flip-flopping
        int note = snapToScale (midi, params.key, params.scale);
        if (targetNote >= 0 && note != targetNote
            && scaleMask (params.scale)[((targetNote - params.key) % 12 + 12) % 12]
            && std::abs (midi - targetNote) <= std::abs (midi - note) + 0.06)
        {
            note = targetNote;
        }
        targetNote = note;

        lastCorrection = (double) note - midi;
        targetShift = lastCorrection * params.amount + params.transpose;
    }

    Params params;
    double fs = 44100.0;

    YinDetector yin;
    std::vector<float> history, scratch;
    int analysisLen = 0, histPos = 0, hop = 256, hopCounter = 0;

    std::vector<float> delayBuf;
    int delayMask = 0, writePos = 0;
    double maxPeriod = 0.0, grainLen = 1323.0, minDelay = 320.0;
    Tap taps[2] { { 0.0, 0.0 }, { 0.0, 0.5 } };

    bool voiced = false;
    double period = 0.0;
    double currentShift = 0.0, targetShift = 0.0, lastCorrection = 0.0;
    int targetNote = -1;
    float detectedHz = 0.0f, detectedMidi = 0.0f;
};

} // namespace praisetune
