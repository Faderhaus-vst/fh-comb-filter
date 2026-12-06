#include "PbPlugin.h"
#include "CombFilterDsp.h"
#include "PbDisplays.h"

using namespace juce;

/** FH Comb Filter: Frequenz, Feedback, Damping, Mix - ohne Latenz. */
class CombFilterProcessor : public pb::Processor
{
public:
    CombFilterProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::hzParam ("frequency", "param.frequency", CombFilterDsp::minHz, CombFilterDsp::maxHz, 440.0f));
        layout.add (pb::floatParam ("feedback", "param.feedback", -99.0f, 99.0f, 70.0f, "%", 0.0f, 0));
        layout.add (pb::percentParam ("damping", "param.damping", 0.2f));
        layout.add (pb::percentParam ("mix", "param.mix", 1.0f));
        layout.add (pb::choiceParam ("polarity", "param.polarity", { "choice.polarity.plus", "choice.polarity.minus" }, 0));
        layout.add (pb::percentParam ("stereo", "param.stereo", 0.0f));
        return layout;
    }

    StringArray getEditorParameters() const override { return { "frequency", "feedback", "damping", "mix", "polarity", "stereo" }; }
    Point<int> getEditorSize() const override { return { 700, 360 }; }

    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (440 Hz, Feedback 70 %, Damping 20 %, Mix 100 %, Polarität Plus, Stereo 0 %).
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Breite", "Breiter, dezent",            { { "frequency", 1200 }, { "feedback", 20 }, { "damping", 40 }, { "mix", 30 }, { "stereo", 40 } } },
            { "Breite", "Breiter",                    { { "frequency", 800 },  { "feedback", 35 }, { "damping", 30 }, { "mix", 45 }, { "stereo", 70 } } },
            { "Breite", "Ganz breit",                 { { "frequency", 500 },  { "feedback", 50 }, { "damping", 25 }, { "mix", 55 }, { "stereo", 100 } } },

            { "Klang", "Hohl",                        { { "frequency", 900 },  { "feedback", 40 }, { "damping", 30 }, { "mix", 60 }, { "polarity", 1 } } },
            { "Klang", "Metallisch",                  { { "frequency", 1800 }, { "feedback", 85 }, { "damping", 10 }, { "mix", 70 } } },
            { "Klang", "Rohr",                        { { "frequency", 220 },  { "feedback", 75 }, { "damping", 50 }, { "mix", 80 }, { "polarity", 1 } } },

            { "Tonal", "Saite A",                 { { "frequency", 110 },  { "feedback", 92 }, { "damping", 35 } } },
            { "Tonal", "Saite E hell",            { { "frequency", 329.6f }, { "feedback", 95 }, { "damping", 10 } } },
            { "Tonal", "Brummton tief",               { { "frequency", 55 },   { "feedback", 97 }, { "damping", 60 }, { "polarity", 1 } } },

            { "Kreativ", "Roboter",                   { { "frequency", 150 },  { "feedback", -90 }, { "damping", 5 }, { "stereo", 30 } } },
            { "Kreativ", "Gläsern",               { { "frequency", 3000 }, { "feedback", 97 }, { "damping", 0 }, { "mix", 50 } } },
        };
    }

    std::unique_ptr<Component> createDisplay() override
    {
        return std::make_unique<pb::ResponseDisplay> (
            [this] { const auto s = settings(); return String (s.frequencyHz) + "/" + String (s.feedback) + "/" + String (s.damping) + "/"
                                                       + String (s.mix) + "/" + String (s.polarity) + "/" + String (displayRate()); },
            [this] (double hz) { return CombFilterDsp::responseDb (settings(), hz, displayRate()); },
            -36.0f, 24.0f, 12.0f,
            [this] { return params.getParameter ("frequency")->getCurrentValueAsText() + String::fromUTF8 (" · ") + params.getParameter ("feedback")->getCurrentValueAsText(); });   // Statuszeile (7a)
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override { dsp.process (buffer, settings()); }

private:
    CombFilterDsp::Settings settings() const
    {
        CombFilterDsp::Settings s;
        s.frequencyHz = param ("frequency");
        s.feedback = param ("feedback") / 100.0f;
        s.damping = param ("damping");
        s.mix = param ("mix");
        s.polarity = roundToInt (param ("polarity"));
        s.stereo = param ("stereo");
        return s;
    }

    double displayRate() const { return jmax (44100.0, getProcessingSampleRate()); }

    CombFilterDsp dsp;
};

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CombFilterProcessor(); }
