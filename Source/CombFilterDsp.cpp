#include "CombFilterDsp.h"

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    /** Phasenverzögerung (Samples) des Tiefpasses y += a (x - y) bei der Kreisfrequenz w. */
    double lowpassPhaseDelay (double a, double w)
    {
        if (a >= 1.0)
            return 0.0;
        const double b = 1.0 - a;
        const double phase = std::atan2 (b * std::sin (w), 1.0 - b * std::cos (w));   // = -arg H
        return phase / w;
    }

    /** 4-Punkt-Hermite: liest die Leitung 'd' Samples vor der Schreibposition (d >= 3). */
    inline float readHermite (const std::vector<float>& line, int mask, int writePos, double d) noexcept
    {
        const double pos = (double) writePos - d;
        const int i = (int) std::floor (pos);
        const float t = (float) (pos - i);
        const float xm1 = line[(size_t) ((i - 1) & mask)], x0 = line[(size_t) (i & mask)];
        const float x1 = line[(size_t) ((i + 1) & mask)], x2 = line[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
}

float CombFilterDsp::limit (float x) noexcept
{
    const float m = std::abs (x);
    if (m <= 0.8f)
        return x;
    return std::copysign (0.8f + 0.2f * std::tanh ((m - 0.8f) / 0.2f), x);
}

double CombFilterDsp::normalisation (double g)
{
    // Energie-Normierung: weißes Rauschen kommt bei jedem Feedback gleich laut heraus.
    // Bei 70 %: Zähne +7,5 dB, Täler -7,5 dB.
    return std::sqrt (1.0 - g * g);
}

double CombFilterDsp::dampingCoefficient (double d, double sr)
{
    d = juce::jlimit (0.0, 1.0, d);
    // Grenzfrequenz 20 kHz .. 200 Hz, bei 0 % ganz ohne Filter (sanft dorthin übergeblendet)
    const double fc = 20000.0 * std::pow (0.01, d);
    const double raw = 1.0 - std::exp (-twoPi * juce::jmin (fc, 0.45 * sr) / sr);
    return raw + (1.0 - raw) * (1.0 - d) * (1.0 - d);
}

double CombFilterDsp::delaySamples (double hz, double fb, double coeff, double sr)
{
    // Positives Feedback: erster Zahn bei f, negatives: bei f/2 - dort wird die Tiefpass-Verzögerung ausgeglichen
    const double peakHz = fb >= 0.0 ? hz : 0.5 * hz;
    const double d = sr / hz - lowpassPhaseDelay (coeff, twoPi * peakHz / sr);
    return juce::jmax (3.0, d);   // Hermite braucht 2 Samples Vorlauf vor der Schreibposition
}

double CombFilterDsp::channelHz (double hz, double st, int channel)
{
    if (channel < 0)
        return hz;
    const double cents = (channel == 0 ? -1.0 : 1.0) * maxStereoCents * juce::jlimit (0.0, 1.0, st);
    return juce::jlimit ((double) minHz, (double) maxHz * 1.03, hz * std::pow (2.0, cents / 1200.0));
}

void CombFilterDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    int size = 1;
    while (size < (int) (sr / (minHz * 0.97)) + 8)
        size <<= 1;
    mask = size - 1;
    for (auto& l : lines)
        l.assign ((size_t) size, 0.0f);

    frequency.reset (sr, 0.05);
    feedback.reset (sr, 0.02);
    damping.reset (sr, 0.02);
    mix.reset (sr, 0.02);
    stereo.reset (sr, 0.05);
    reset();
}

void CombFilterDsp::reset()
{
    for (auto& l : lines)
        std::fill (l.begin(), l.end(), 0.0f);
    lp[0] = lp[1] = 0.0f;
    writePos = 0;
    frequency.setCurrentAndTargetValue (frequency.getTargetValue());
    feedback.setCurrentAndTargetValue (feedback.getTargetValue());
    damping.setCurrentAndTargetValue (damping.getTargetValue());
    mix.setCurrentAndTargetValue (mix.getTargetValue());
    stereo.setCurrentAndTargetValue (stereo.getTargetValue());
    updateCoefficients();
    fresh = true;
}

void CombFilterDsp::updateCoefficients()
{
    a = dampingCoefficient (damping.getCurrentValue(), sampleRate);
    for (int ch = 0; ch < 2; ++ch)
    {
        const double hz = channelHz (frequency.getCurrentValue(), stereo.getCurrentValue(), ch);
        delay[ch] = delaySamples (hz, feedback.getCurrentValue(), a, sampleRate);
    }
}

void CombFilterDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    frequency.setTargetValue (juce::jlimit (minHz, maxHz, s.frequencyHz));
    feedback.setTargetValue (effectiveFeedback (s));
    damping.setTargetValue (juce::jlimit (0.0f, 1.0f, s.damping));
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix));

    const int n = buffer.getNumSamples();
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    stereo.setTargetValue (numChannels > 1 ? juce::jlimit (0.0f, 1.0f, s.stereo) : 0.0f);   // Mono: kein Versatz

    if (fresh)   // nach prepare/reset: erste Einstellungen direkt übernehmen, nicht hingleiten
    {
        fresh = false;
        frequency.setCurrentAndTargetValue (frequency.getTargetValue());
        feedback.setCurrentAndTargetValue (feedback.getTargetValue());
        damping.setCurrentAndTargetValue (damping.getTargetValue());
        mix.setCurrentAndTargetValue (mix.getTargetValue());
        stereo.setCurrentAndTargetValue (stereo.getTargetValue());
        updateCoefficients();
    }

    for (int i = 0; i < n; ++i)
    {
        const bool moving = frequency.isSmoothing() || damping.isSmoothing() || feedback.isSmoothing() || stereo.isSmoothing();
        frequency.getNextValue();
        damping.getNextValue();
        stereo.getNextValue();
        const float g = feedback.getNextValue();
        if (moving)
            updateCoefficients();

        const float m = mix.getNextValue();
        const float norm = (float) normalisation (g);
        const float af = (float) a;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& line = lines[ch];
            float* x = buffer.getWritePointer (ch);
            const float dry = x[i];

            lp[ch] += af * (readHermite (line, mask, writePos, delay[ch]) - lp[ch]);
            const float v = dry + g * lp[ch];
            line[(size_t) writePos] = v;

            x[i] = dry + m * (limit (norm * v) - dry);
        }

        writePos = (writePos + 1) & mask;
    }

    // Denormale vermeiden
    for (auto& v : lp)
        if (std::abs (v) < 1.0e-20f)
            v = 0.0f;
}

double CombFilterDsp::responseDb (const Settings& s, double hz, double sr, int channel)
{
    const double g = effectiveFeedback (s);
    const double f0 = channelHz (juce::jlimit ((double) minHz, (double) maxHz, (double) s.frequencyHz), s.stereo, channel);
    const double coeff = dampingCoefficient (s.damping, sr);
    const double d = delaySamples (f0, g, coeff, sr);
    const double w = twoPi * juce::jmin (hz, 0.4999 * sr) / sr;

    const std::complex<double> z1 = std::polar (1.0, -w);
    const std::complex<double> lowpass = coeff / (1.0 - (1.0 - coeff) * z1);
    const std::complex<double> comb = normalisation (g) / (1.0 - g * lowpass * std::polar (1.0, -w * d));
    const double m = juce::jlimit (0.0, 1.0, (double) s.mix);
    const auto h = (1.0 - m) + m * comb;
    return 20.0 * std::log10 (std::max (1.0e-9, std::abs (h)));
}
