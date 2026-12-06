// FH Comb Filter: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter
        { "param.frequency", "Frequency", "Frequenz" },
        { "param.feedback",  "Feedback",  "Feedback" },
        { "param.damping",   "Damping",   "Damping" },
        { "param.mix",       "Mix",       "Mix" },
        { "param.polarity",  "Polarity",  "Polarität" },
        { "param.stereo",    "Stereo",    "Stereo" },
        { "choice.polarity.plus",  "Positive", "Plus" },
        { "choice.polarity.minus", "Negative", "Minus" },

        // Preset-Kategorien (Breite, Kreativ aus dem Kit)
        { "Klang",            "Tone",             "Klang" },

        // Werks-Presets
        { "Breiter, dezent",  "Wider, Subtle",    "Breiter, dezent" },
        { "Breiter",          "Wider",            "Breiter" },
        { "Ganz breit",       "Very Wide",        "Ganz breit" },
        { "Hohl",             "Hollow",           "Hohl" },
        { "Metallisch",       "Metallic",         "Metallisch" },
        { "Rohr",             "Tube",             "Rohr" },
        { "Saite A",          "String A",         "Saite A" },
        { "Saite E hell",     "Bright String E",  "Saite E hell" },
        { "Brummton tief",    "Deep Drone",       "Brummton tief" },
        { "Roboter",          "Robot",            "Roboter" },
        { "Gläsern",          "Glassy",           "Gläsern" },
    };
    return table;
}
