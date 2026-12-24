#pragma once
#include <JuceHeader.h>
#include <vector>

namespace ashkar::presets {

struct FactoryPresetSpec {
    const char* id;
    const char* name;
    const char* category;
    float duckAmount;
    float attackMs;
    float holdMs;
    float releaseMs;
    float dynFocusHz;
    float dynDepthDb;
    float satDrive;
    float harmonics;
    float lowWeightDb;
    float transientPreserve;
    float glueCompress;
    float glueMix;
    int duckMode;
    int duckCurve;
};

class PresetManager {
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& apvtsRef) : apvts(apvtsRef) {
        userDirectory = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                            .getChildFile("AshkarAudio")
                            .getChildFile("SubGluePresets");
        if (!userDirectory.exists()) userDirectory.createDirectory();
    }

    static const std::vector<FactoryPresetSpec>& getFactorySpecs() {
        static const std::vector<FactoryPresetSpec> specs = {
        {"sub-glue-punch-dynamic", "SUB-GLUE PUNCH - DYNAMIC", "GENERAL PURPOSE", 45.0f, 4.0f, 14.0f, 115.0f, 62.0f, 8.5f, 24.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"init-neutral", "NEUTRAL INIT", "GENERAL PURPOSE", 18.0f, 4.0f, 14.0f, 115.0f, 62.0f, 2.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 3},
        {"afrobeat-bounce", "LAGOS BOUNCE POCKET", "AFROBEAT", 42.0f, 4.0f, 14.0f, 125.0f, 68.0f, 7.5f, 28.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"amapiano-log-drum", "LOG DRUM SCULPTOR", "AMAPIANO", 38.0f, 4.0f, 14.0f, 115.0f, 54.0f, 11.0f, 44.0f, 52.0f, 1.5f, 72.0f, 36.0f, 82.0f, 0, 3},
        {"amapiano-sghubu", "DEEP SGHUBU SUB", "AMAPIANO", 52.0f, 4.0f, 14.0f, 145.0f, 46.0f, 10.5f, 32.0f, 32.0f, 4.5f, 48.0f, 52.0f, 72.0f, 0, 3},
        {"mombathon-108", "108 BPM DEM-SUB SLAM", "MOMBATHON", 62.0f, 4.0f, 14.0f, 98.0f, 66.0f, 11.5f, 42.0f, 32.0f, 1.5f, 48.0f, 58.0f, 82.0f, 1, 2},
        {"afro-fusion-silk", "AFRO-FUSION SILK SUB", "AFROBEATS FUSION", 32.0f, 4.0f, 14.0f, 132.0f, 54.0f, 7.0f, 24.0f, 46.0f, 2.4f, 48.0f, 26.0f, 72.0f, 0, 1},
        {"trap-808-long", "HEAVY 808 LONG SUSTAIN", "TRAP", 52.0f, 1.0f, 14.0f, 75.0f, 52.0f, 13.5f, 52.0f, 32.0f, 3.8f, 48.0f, 36.0f, 86.0f, 1, 3},
        {"trap-punchy-short", "PUNCHY SHORT 808", "TRAP", 64.0f, 0.8f, 8.0f, 48.0f, 60.0f, 11.0f, 24.0f, 32.0f, 1.5f, 72.0f, 45.0f, 72.0f, 0, 2},
        {"drill-glide-carve", "UK DRILL SLIDE CARVE", "DRILL", 54.0f, 4.0f, 14.0f, 68.0f, 48.0f, 14.0f, 58.0f, 68.0f, 1.5f, 48.0f, 36.0f, 72.0f, 1, 3},
        {"hiphop-modern-knock", "MODERN HIP-HOP KNOCK", "HIP-HOP", 44.0f, 4.0f, 14.0f, 118.0f, 58.0f, 9.5f, 38.0f, 32.0f, 3.2f, 62.0f, 48.0f, 72.0f, 0, 3},
        {"boombap-90s-sp", "90S DUSTY SAMPLER GLUE", "BOOM BAP", 34.0f, 4.0f, 14.0f, 155.0f, 72.0f, 8.5f, 48.0f, 32.0f, 1.5f, 58.0f, 36.0f, 72.0f, 0, 3},
        {"phonk-drift-808", "DRIFT COWBELL 808", "PHONK", 68.0f, 4.0f, 14.0f, 115.0f, 55.0f, 12.5f, 80.0f, 78.0f, 1.5f, 48.0f, 68.0f, 88.0f, 1, 3},
        {"edm-festival-drop", "MAINSTAGE FESTIVAL DROP", "EDM", 84.0f, 4.0f, 14.0f, 165.0f, 58.0f, 16.5f, 36.0f, 58.0f, 3.2f, 48.0f, 64.0f, 90.0f, 1, 2},
        {"house-classic-4x4", "CLASSIC 4X4 PUMP", "HOUSE", 62.0f, 4.0f, 14.0f, 138.0f, 62.0f, 9.5f, 38.0f, 32.0f, 2.8f, 48.0f, 46.0f, 72.0f, 0, 3},
        {"tech-house-rolling", "ROLLING TECH SUB", "TECH HOUSE", 54.0f, 4.0f, 14.0f, 88.0f, 52.0f, 10.5f, 48.0f, 32.0f, 1.5f, 72.0f, 68.0f, 86.0f, 1, 1},
        {"tech-house-warehouse", "WAREHOUSE RUMBLE LOCK", "TECH HOUSE", 52.0f, 4.0f, 14.0f, 95.0f, 48.0f, 14.0f, 44.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"deep-house-velvet", "VELVET DEEP SUB", "DEEP HOUSE", 36.0f, 4.0f, 14.0f, 158.0f, 50.0f, 6.5f, 16.0f, 32.0f, 3.0f, 48.0f, 28.0f, 72.0f, 0, 1},
        {"techno-berlin-rumble", "BERLIN INDUSTRIAL RUMBLE", "TECHNO", 70.0f, 4.0f, 14.0f, 128.0f, 46.0f, 16.0f, 62.0f, 32.0f, 4.5f, 48.0f, 36.0f, 72.0f, 1, 3},
        {"melodic-techno-afterlife", "WIDE ARP SUB ANCHOR", "MELODIC TECHNO", 48.0f, 4.0f, 14.0f, 105.0f, 56.0f, 8.5f, 24.0f, 46.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"prog-house-glide", "PROGRESSIVE LIFT", "PROGRESSIVE HOUSE", 42.0f, 4.0f, 14.0f, 195.0f, 64.0f, 7.5f, 14.0f, 62.0f, 0.5f, 48.0f, 28.0f, 64.0f, 0, 1},
        {"future-bass-superpump", "SUPER-SAW SUB DUCK", "FUTURE BASS", 76.0f, 4.0f, 14.0f, 160.0f, 64.0f, 8.5f, 24.0f, 54.0f, 1.5f, 48.0f, 36.0f, 72.0f, 1, 3},
        {"dubstep-brostep-sub", "140 BPM SUB-WOBBLE LOCK", "DUBSTEP", 68.0f, 4.0f, 14.0f, 78.0f, 50.0f, 16.0f, 56.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 1, 3},
        {"dnb-neuro-snap", "174 BPM NEURO SNAP", "DRUM & BASS", 60.0f, 0.5f, 14.0f, 40.0f, 68.0f, 13.0f, 54.0f, 32.0f, 1.5f, 68.0f, 36.0f, 72.0f, 1, 3},
        {"reggaeton-dembow", "DEMBOW SUB-LOCK", "REGGAETON", 62.0f, 4.0f, 14.0f, 82.0f, 60.0f, 12.0f, 44.0f, 32.0f, 3.4f, 48.0f, 36.0f, 86.0f, 1, 3},
        {"dancehall-yard-sub", "YARD HEAVY SUB", "DANCEHALL", 40.0f, 4.0f, 14.0f, 115.0f, 56.0f, 8.5f, 24.0f, 32.0f, 4.0f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"pop-radio-clean", "MODERN RADIO POLISH", "POP", 32.0f, 4.0f, 14.0f, 88.0f, 64.0f, 8.5f, 24.0f, 48.0f, 1.5f, 55.0f, 36.0f, 72.0f, 0, 3},
        {"rnb-silk-sub", "VELVET R&B POCKET", "R&B", 28.0f, 4.0f, 14.0f, 130.0f, 54.0f, 8.5f, 24.0f, 32.0f, 2.6f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"soul-motown-warm", "VINTAGE MOTOWN WARMTH", "SOUL", 22.0f, 4.0f, 14.0f, 140.0f, 78.0f, 8.5f, 38.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"funk-slap-pocket", "SLAP & KICK TIGHT POCKET", "FUNK", 30.0f, 4.0f, 14.0f, 65.0f, 76.0f, 8.5f, 24.0f, 32.0f, 1.5f, 78.0f, 36.0f, 72.0f, 0, 3},
        {"rock-arena-drive", "ARENA ROCK PICKED BASS", "ROCK", 26.0f, 4.0f, 14.0f, 62.0f, 66.0f, 8.5f, 48.0f, 58.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"metal-double-kick", "DOUBLE-KICK PRECISION", "METAL", 34.0f, 0.6f, 14.0f, 32.0f, 72.0f, 8.5f, 58.0f, 32.0f, 1.5f, 76.0f, 36.0f, 72.0f, 1, 3},
        {"cinematic-braam-sub", "TRAILER IMPACT & SUB BRAAM", "CINEMATIC", 45.0f, 4.0f, 14.0f, 240.0f, 44.0f, 8.5f, 24.0f, 32.0f, 5.0f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"orchestral-timpani", "TIMPANI & CONTRABASS", "ORCHESTRAL", 18.0f, 4.0f, 14.0f, 190.0f, 62.0f, 4.5f, 8.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"lofi-warm-tape", "WARM CASSETTE SUB", "LO-FI", 30.0f, 4.0f, 14.0f, 165.0f, 68.0f, 8.5f, 42.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"ambient-drone-anchor", "SUB DRONE SPACE", "AMBIENT", 22.0f, 14.0f, 14.0f, 320.0f, 52.0f, 8.5f, 24.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"acoustic-upright-clean", "UPRIGHT & KICK CLARITY", "ACOUSTIC", 16.0f, 4.0f, 14.0f, 120.0f, 74.0f, 8.5f, 24.0f, 32.0f, 1.5f, 62.0f, 36.0f, 72.0f, 0, 3}
        };
        return specs;
    }

    bool applyFactoryPreset(const juce::String& presetId) {
        for (const auto& spec : getFactorySpecs()) {
            if (presetId == spec.id) {
                auto setP = [this](const char* id, float val) {
                    if (auto* param = apvts.getParameter(id))
                        param->setValueNotifyingHost(param->convertTo0to1(val));
                };
                setP("duck_amount", spec.duckAmount);
                setP("duck_attack", spec.attackMs);
                setP("duck_hold", spec.holdMs);
                setP("duck_release", spec.releaseMs);
                setP("dyn_focus", spec.dynFocusHz);
                setP("dyn_depth", spec.dynDepthDb);
                setP("sat_drive", spec.satDrive);
                setP("harmonics", spec.harmonics);
                setP("low_weight", spec.lowWeightDb);
                setP("transient_pres", spec.transientPreserve);
                setP("glue_comp", spec.glueCompress);
                setP("glue_mix", spec.glueMix);
                setP("duck_mode", static_cast<float>(spec.duckMode));
                setP("duck_curve", static_cast<float>(spec.duckCurve));
                return true;
            }
        }
        return false;
    }

    static juce::String sanitizePresetName(const juce::String& raw) {
        juce::String cleaned = juce::File::createLegalFileName(raw.trim())
            .removeCharacters("/\\:")
            .replace("..", "_");
        return cleaned.substring(0, 64).trim();
    }

    bool saveUserPreset(const juce::String& name) {
        const auto safeName = sanitizePresetName(name);
        if (safeName.isEmpty()) return false;
        const auto target = userDirectory.getChildFile(safeName + ".asgpreset");
        if (!target.isAChildOf(userDirectory)) return false;
        auto state = apvts.copyState();
        std::unique_ptr<juce::XmlElement> xml(state.createXml());
        if (!xml) return false;
        return xml->writeTo(target);
    }

    bool loadUserPreset(const juce::String& name) {
        const auto safeName = sanitizePresetName(name);
        if (safeName.isEmpty()) return false;
        const auto target = userDirectory.getChildFile(safeName + ".asgpreset");
        if (!target.isAChildOf(userDirectory) || !target.existsAsFile()) return false;
        if (auto xml = juce::XmlDocument::parse(target)) {
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            return true;
        }
        return false;
    }

    bool deleteUserPreset(const juce::String& name) {
        const auto safeName = sanitizePresetName(name);
        if (safeName.isEmpty()) return false;
        const auto target = userDirectory.getChildFile(safeName + ".asgpreset");
        if (!target.isAChildOf(userDirectory)) return false;
        return target.deleteFile();
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::File userDirectory;
};

} // namespace ashkar::presets
