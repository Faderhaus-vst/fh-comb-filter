// Messprogramm für FH Comb Filter - läuft im Release-CI, Release nur wenn alles grün ist.
#include "CombFilterDsp.h"
#include "PbTest.h"

using namespace pbtest;

namespace
{
    constexpr double sr = 48000.0;

    CombFilterDsp::Settings make (float hz, float fb, float damping = 0.0f, float mix = 1.0f)
    {
        CombFilterDsp::Settings s;
        s.frequencyHz = hz;
        s.feedback = fb;
        s.damping = damping;
        s.mix = mix;
        return s;
    }

    CombFilterDsp preparedWith (const CombFilterDsp::Settings& s)
    {
        CombFilterDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto prime = silence (0.1, sr);
        dsp.process (prime, s);
        dsp.reset();
        return dsp;
    }

    /** Pegel (dB) eines eingeschwungenen Sinus nach dem Filter (2 s Signal, gemessen in der zweiten Sekunde). */
    float measureDb (const CombFilterDsp::Settings& s, double hz)
    {
        auto dsp = preparedWith (s);
        auto x = sine (hz, 2.0, sr, 0.02f);
        dsp.process (x, s);
        return toDb (magnitudeAt (x, hz, sr, 0, 48000, 48000) / 0.02f);
    }
}

int main()
{
    Report r ("FH Comb Filter");

    // Positives Feedback 90 %: Zähne bei k * 500 Hz auf norm / (1-g), Täler dazwischen bei norm / (1+g)
    const float norm90 = (float) CombFilterDsp::normalisation (0.9);
    const float tooth = toDb (norm90 / 0.1f), valley90 = toDb (norm90 / 1.9f);
    {
        const auto s = make (500.0f, 0.9f);
        const auto p1 = measureDb (s, 500.0), p3 = measureDb (s, 1500.0), valley = measureDb (s, 750.0);
        r.check (near (p1, tooth, 0.2f) && near (p3, tooth, 0.3f), "Feedback +90 %: Zähne bei 500 / 1500 Hz " + fmt (p1) + " / " + fmt (p3)
                                                                   + " dB (soll " + fmt (tooth) + ")");
        r.check (near (valley, valley90, 0.5f), "Feedback +90 %: Tal bei 750 Hz " + fmt (valley, 1) + " dB (soll " + fmt (valley90, 1) + ")");
    }

    // Negatives Feedback: Zähne eine Oktave tiefer (250, 750 Hz), Tal bei 500 Hz
    {
        const auto s = make (500.0f, -0.9f);
        const auto p = measureDb (s, 250.0), p2 = measureDb (s, 750.0), v = measureDb (s, 500.0);
        r.check (near (p, tooth, 0.2f) && near (p2, tooth, 0.3f) && near (v, valley90, 0.5f),
                 "Feedback -90 %: Zähne bei 250 / 750 Hz " + fmt (p) + " / " + fmt (p2) + " dB, Tal bei 500 Hz " + fmt (v, 1) + " dB");
    }

    // Pegel: Rauschen bleibt bei jedem Feedback gleich laut (Energie-Normierung)
    for (float fb : { 0.7f, 0.99f, -0.9f })
    {
        const auto s = make (300.0f, fb);
        auto dsp = preparedWith (s);
        auto x = noise (4.0, sr, 0.1f);
        const float before = rmsDb (x, (int) sr);
        dsp.process (x, s);
        const float change = rmsDb (x, (int) sr) - before;
        r.check (near (change, 0.0f, 0.6f), "Feedback " + fmt (fb * 100.0f, 0) + " %, Rauschen: Pegel " + fmt (change, 1) + " dB (soll 0)");
    }

    // Pegel mit Standardwerten (wie im Referenz-Vergleich): 1 kHz bei -18 dBFS und rosa-ähnliches Rauschen
    {
        const CombFilterDsp::Settings s;
        const auto tone = measureDb (s, 1000.0);
        auto dsp = preparedWith (s);
        auto x = noise (3.0, sr, 0.125f);
        const float before = rmsDb (x, (int) sr);
        dsp.process (x, s);
        const float change = rmsDb (x, (int) sr) - before;
        r.check (tone > -6.0f && tone < 6.0f && near (change, 0.0f, 1.5f),
                 "Standardwerte (440 Hz, 70 %): 1 kHz " + fmt (tone, 1) + " dB (zwischen zwei Zähnen), Rauschen " + fmt (change, 1) + " dB (soll ~0)");
    }

    // Polarität Minus = negatives Feedback
    {
        auto plus = make (500.0f, -0.8f), minus = make (500.0f, 0.8f);
        minus.polarity = 1;
        float worst = 0.0f;
        for (double hz : { 250.0, 500.0, 750.0, 1300.0 })
            worst = juce::jmax (worst, std::abs (measureDb (plus, hz) - measureDb (minus, hz)));
        r.check (worst < 0.01f && measureDb (minus, 250.0) > 5.0f, "Polarität Minus bei +80 % = Feedback -80 % (Abweichung " + fmt (worst, 3) + " dB), Zahn bei 250 Hz");
    }

    // Stereo 100 %: links -50 Cent, rechts +50 Cent - die Zähne liegen versetzt
    {
        auto s = make (500.0f, 0.9f);
        s.stereo = 1.0f;
        const double fl = CombFilterDsp::channelHz (500.0, 1.0, 0), fr = CombFilterDsp::channelHz (500.0, 1.0, 1);
        auto dsp = preparedWith (s);
        auto x = sine (std::round (fl * 2.0) / 2.0, 2.0, sr, 0.02f);
        dsp.process (x, s);
        const auto hzTest = std::round (fl * 2.0) / 2.0;
        const auto l = toDb (magnitudeAt (x, hzTest, sr, 0, 48000, 48000) / 0.02f), rr = toDb (magnitudeAt (x, hzTest, sr, 1, 48000, 48000) / 0.02f);
        r.check (near ((float) fl, 485.7f, 0.2f) && near ((float) fr, 514.7f, 0.2f) && l > rr + 6.0f,
                 "Stereo 100 %: Zähne links " + fmt ((float) fl, 1) + " Hz, rechts " + fmt ((float) fr, 1) + " Hz; bei " + fmt ((float) hzTest, 1) + " Hz links "
                     + fmt (l, 1) + " / rechts " + fmt (rr, 1) + " dB");
    }

    // Gestimmt auch mit Dämpfung: der erste Zahn liegt genau auf der eingestellten Frequenz
    {
        const auto s = make (440.0f, 0.95f, 0.6f);
        float best = -200.0f, bestHz = 0.0f;
        for (float hz = 430.0f; hz <= 450.0f; hz += 0.5f)
        {
            const auto db = (float) CombFilterDsp::responseDb (s, hz, sr);
            if (db > best) { best = db; bestHz = hz; }
        }
        r.check (std::abs (bestHz - 440.0f) <= 0.5f, "Damping 60 %: Zahn bei " + fmt (bestHz, 1) + " Hz (soll 440)");
        const auto low = measureDb (s, 440.0), high = measureDb (s, 440.0 * 8);
        r.check (high < low - 3.0f, "Damping 60 %: hohe Zähne leiser (3,5 kHz " + fmt (high, 1) + " dB, 440 Hz " + fmt (low, 1) + " dB)");
    }

    // Anzeige = Messung
    {
        float worst = 0.0f;
        for (auto s : { make (300.0f, 0.8f, 0.0f), make (1000.0f, -0.7f, 0.4f), make (90.0f, 0.95f, 0.8f, 0.5f) })
            for (double hz : { 100.0, 250.0, 620.0, 1000.0, 2400.0, 5000.0 })
            {
                const auto m = measureDb (s, hz);
                if (m > -30.0f)
                    worst = juce::jmax (worst, std::abs (m - (float) CombFilterDsp::responseDb (s, hz, sr)));
            }
        r.check (worst < 0.3f, "Anzeige zeigt den echten Frequenzgang (größte Abweichung " + fmt (worst, 3) + " dB)");
    }

    // Stabil: Feedback +-99 %, keine Dämpfung, lautes Rauschen und Dauerton auf dem Zahn - begrenzt, keine ungültigen Werte.
    // Ohne Schutzbegrenzer wäre die Obergrenze norm / (1 - |g|) = 14,1 bei 99 % (Summe der Impulsantwort).
    const float bound99 = (float) (CombFilterDsp::normalisation (0.99) / 0.01);
    for (float fb : { 0.99f, -0.99f })
    {
        for (float hz : { 20.0f, 5000.0f })
        {
            const auto s = make (hz, fb);
            auto dsp = preparedWith (s);
            auto x = noise (3.0, sr, 1.0f);
            dsp.process (x, s);
            r.check (allFinite (x) && peak (x) <= 1.0f, "Feedback " + fmt (fb * 100.0f, 0) + " % bei " + fmt (hz, 0) + " Hz, Rauschen 0 dBFS: Spitze "
                                                                  + fmt (peak (x), 3) + " (Schutzbegrenzer: nie über 1,0; ohne ihn bis " + fmt (bound99, 1) + ")");
        }
    }
    {
        const auto s = make (500.0f, 0.99f);
        auto dsp = preparedWith (s);
        auto x = sine (500.0, 4.0, sr, 0.25f);
        dsp.process (x, s);
        r.check (allFinite (x) && peak (x) <= 1.0f, "Dauerton genau auf dem Zahn bei 99 %: Spitze " + fmt (peak (x), 3) + " (ohne Begrenzer wären es " + fmt (0.25f * bound99, 2) + ")");
    }

    // Ausklingen: Impuls bei 99 % - klingt ab, steht nach 10 s unter -60 dB
    {
        const auto s = make (220.0f, 0.99f, 0.0f);
        auto dsp = preparedWith (s);
        auto x = impulse ((int) (12.0 * sr), 0);
        dsp.process (x, s);
        r.check (peakDb (x, (int) (11.0 * sr)) < -60.0f, "Impuls bei 99 %: nach 11 s " + fmt (peakDb (x, (int) (11.0 * sr)), 1) + " dB (klingt ab)");
    }

    // Latenz 0
    {
        const auto s = make (1000.0f, 0.7f);
        auto dsp = preparedWith (s);
        auto x = impulse (4096, 200);
        dsp.process (x, s);
        r.check (peak (x, 0, 200) == 0.0f && near (x.getSample (0, 200), (float) CombFilterDsp::normalisation (0.7), 0.001f), "Latenz 0: Antwort beginnt im Impuls-Sample");
    }

    // Mix 0 = unverändert
    {
        const auto s = make (700.0f, 0.9f, 0.3f, 0.0f);
        auto dsp = preparedWith (s);
        auto x = noise (0.5, sr, 0.5f);
        auto ref = x;
        dsp.process (x, s);
        float diff = 0.0f;
        for (int i = 0; i < x.getNumSamples(); ++i)
            diff = juce::jmax (diff, std::abs (x.getSample (0, i) - ref.getSample (0, i)));
        r.check (diff < 1.0e-6f, "Mix 0 %: Signal unverändert");
    }

    // Regler fahren während der Wiedergabe: kein Sprung
    {
        CombFilterDsp dsp;
        dsp.prepare (sr, 512, 2);
        auto x = sine (110.0, 4.0, sr, 0.5f);
        for (int start = 0, block = 0; start < x.getNumSamples(); start += 256, ++block)
        {
            CombFilterDsp::Settings s;
            s.frequencyHz = (block / 12) % 2 == 0 ? 150.0f : 1200.0f;
            s.feedback = (block / 20) % 2 == 0 ? 0.9f : -0.9f;
            s.damping = (block / 9) % 2 == 0 ? 0.0f : 0.9f;
            s.mix = (block / 15) % 2 == 0 ? 1.0f : 0.3f;
            juce::AudioBuffer<float> view (x.getArrayOfWritePointers(), 2, start, juce::jmin (256, x.getNumSamples() - start));
            dsp.process (view, s);
        }
        r.check (maxStep (x) < 0.08f && allFinite (x), "Frequenz/Feedback/Damping/Mix umschalten ohne Sprung (größter Schritt " + fmt (maxStep (x), 4) + ")");
    }

    // Mono, Stille, andere Abtastrate
    {
        CombFilterDsp mono;
        mono.prepare (96000.0, 512, 1);
        auto m = sine (1000.0, 1.0, 96000.0, 0.02f, 1);
        const auto s = make (500.0f, 0.9f);
        mono.process (m, s);
        const auto db = toDb (magnitudeAt (m, 1000.0, 96000.0, 0, 48000, 48000) / 0.02f);
        r.check (near (db, tooth, 0.3f), "Mono, 96 kHz: Zahn bei 1 kHz " + fmt (db) + " dB (soll " + fmt (tooth) + ")");

        auto dsp = preparedWith (make (200.0f, 0.99f));
        auto quiet = silence (0.5, sr);
        dsp.process (quiet, make (200.0f, 0.99f));
        r.check (peak (quiet) == 0.0f, "Stille bleibt still");
    }

    return r.finish();
}
