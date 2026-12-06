#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <complex>
#include <vector>

/** DSP von FH Comb Filter: rückgekoppelter Kammfilter, ohne Latenz.
    Frequenz = Grundton der Kammzähne (Verzögerung 1/f), Feedback -99..+99 % (negativ: Zähne eine Oktave tiefer,
    nur ungerade Obertöne), Damping = Tiefpass in der Rückkopplung (hohe Zähne klingen kürzer).
    Polarität Minus kehrt das Feedback um (wie negatives Feedback, schnell umschaltbar).
    Stereo verstimmt links und rechts gegeneinander (bis +-50 Cent) - die Zähne liegen dann versetzt.
    Pegel: Energie-Normierung sqrt (1 - g^2) - breitbandige Signale bleiben bei jedem Feedback etwa gleich laut,
    die Zähne werden lauter, die Täler leiser (wie bei einem echten Kamm).
    Die Phasenverzögerung des Dämpfungs-Tiefpasses wird von der Verzögerung abgezogen - der Kamm bleibt gestimmt. */
class CombFilterDsp
{
public:
    static constexpr float minHz = 20.0f, maxHz = 5000.0f;
    static constexpr double maxStereoCents = 50.0;

    struct Settings
    {
        float frequencyHz = 440.0f;   // 20..5000
        float feedback = 0.7f;        // -0,99..0,99
        float damping = 0.2f;         // 0..1
        float mix = 1.0f;             // 0..1
        int polarity = 0;             // 0 = Plus, 1 = Minus
        float stereo = 0.0f;          // 0..1 (Versatz links/rechts)
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    void process (juce::AudioBuffer<float>&, const Settings&);

    /** Exakter Frequenzgang (mit Mix) - für Anzeige und Test. channel: -1 = Mitte (ohne Stereo-Versatz), 0 = links, 1 = rechts. */
    static double responseDb (const Settings&, double hz, double sampleRate, int channel = -1);

    /** Schutzbegrenzer auf dem Effektanteil: linear bis 0,8, darüber weich bis höchstens 1,0
        (laute Dauertöne genau auf einem Zahn können sonst bei 99 % Feedback um +23 dB anwachsen). */
    static float limit (float x) noexcept;

    /** Ausgangsfaktor für Feedback g (Energie-Normierung). */
    static double normalisation (double g);

    /** Koeffizient des Dämpfungs-Tiefpasses (y += a * (x - y)); 1 = keine Dämpfung. */
    static double dampingCoefficient (double damping, double sampleRate);

    /** Verzögerung in Samples (ohne Tiefpass-Ausgleich wäre sie sampleRate / f). */
    static double delaySamples (double hz, double feedback, double a, double sampleRate);

    /** Frequenz eines Kanals mit Stereo-Versatz (channel -1 = Mitte). */
    static double channelHz (double hz, double stereo, int channel);

    /** Wirksames Feedback (mit Polarität). */
    static float effectiveFeedback (const Settings& s) { return juce::jlimit (-0.99f, 0.99f, s.feedback) * (s.polarity == 1 ? -1.0f : 1.0f); }

private:
    void updateCoefficients();

    double sampleRate = 44100.0;
    int mask = 0;
    int writePos = 0;
    std::vector<float> lines[2];
    float lp[2] {};
    bool fresh = true;

    double delay[2] { 100.0, 100.0 }, a = 1.0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> frequency { 440.0f };
    juce::SmoothedValue<float> feedback { 0.7f }, damping { 0.2f }, mix { 1.0f }, stereo { 0.0f };
};
