#pragma once
#include <JuceHeader.h>
#include <vector>

namespace ashkar::presets {

struct FactoryPresetSpec {
    const char* id;
    const char* name;
    const char* category;
    const char* description;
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

struct UserPresetInfo {
    juce::String id;
    juce::String name;
    juce::String category;
    juce::String description;
    float duckAmount = 45.0f;
    float releaseMs = 115.0f;
    float dynFocusHz = 62.0f;
    float dynDepthDb = 8.5f;
    float satDrive = 24.0f;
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
        {"sub-glue-punch-dynamic", "SUB-GLUE PUNCH - DYNAMIC", "GENERAL PURPOSE", "Signature punchy kick-bass pocket with balanced dynamic carving and warm glue.", 45.0f, 4.0f, 14.0f, 115.0f, 62.0f, 8.5f, 24.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"init-neutral", "NEUTRAL INIT", "GENERAL PURPOSE", "Transparent starting configuration for custom low-end sculpting.", 18.0f, 4.0f, 14.0f, 115.0f, 62.0f, 2.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 3},
        {"afrobeat-bounce", "LAGOS BOUNCE POCKET", "AFROBEAT", "Warm percussive kick pocket preserving organic bassline bounce.", 42.0f, 4.0f, 14.0f, 125.0f, 68.0f, 7.5f, 28.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"amapiano-log-drum", "LOG DRUM SCULPTOR", "AMAPIANO", "Carves kick fundamental around 54 Hz while saturating log-drum knock.", 38.0f, 4.0f, 14.0f, 115.0f, 54.0f, 11.0f, 44.0f, 52.0f, 1.5f, 72.0f, 36.0f, 82.0f, 0, 3},
        {"amapiano-sghubu", "DEEP SGHUBU SUB", "AMAPIANO", "Extended sub weight with smooth dynamic notch for nocturnal grooves.", 52.0f, 4.0f, 14.0f, 145.0f, 46.0f, 10.5f, 32.0f, 32.0f, 4.5f, 48.0f, 52.0f, 72.0f, 0, 3},
        {"mombathon-108", "108 BPM DEM-SUB SLAM", "MOMBATHON", "Tight reggaeton-house crossover pump with assertive 65 Hz punch.", 62.0f, 4.0f, 14.0f, 98.0f, 66.0f, 11.5f, 42.0f, 32.0f, 1.5f, 48.0f, 58.0f, 82.0f, 1, 2},
        {"afro-fusion-silk", "AFRO-FUSION SILK SUB", "AFROBEATS FUSION", "Smooth modern pop-afro separation keeping 808 glides articulate.", 32.0f, 4.0f, 14.0f, 132.0f, 54.0f, 7.0f, 24.0f, 46.0f, 2.4f, 48.0f, 26.0f, 72.0f, 0, 1},
        {"trap-808-long", "HEAVY 808 LONG SUSTAIN", "TRAP", "Fast transient ducking with surgical 52 Hz carve for massive 808 tails.", 52.0f, 1.0f, 14.0f, 75.0f, 52.0f, 13.5f, 52.0f, 32.0f, 3.8f, 48.0f, 36.0f, 86.0f, 1, 3},
        {"trap-punchy-short", "PUNCHY SHORT 808", "TRAP", "Short release pocket built for bouncy rapid kick-808 patterns.", 64.0f, 0.8f, 8.0f, 48.0f, 60.0f, 11.0f, 24.0f, 32.0f, 1.5f, 72.0f, 45.0f, 72.0f, 0, 2},
        {"drill-glide-carve", "UK DRILL SLIDE CARVE", "DRILL", "Preserves upper-bass 808 slide harmonics while clearing 48 Hz impact.", 54.0f, 4.0f, 14.0f, 68.0f, 48.0f, 14.0f, 58.0f, 68.0f, 1.5f, 48.0f, 36.0f, 72.0f, 1, 3},
        {"hiphop-modern-knock", "MODERN HIP-HOP KNOCK", "HIP-HOP", "Balanced head-nod pump with thick low-end weight and tube saturation.", 44.0f, 4.0f, 14.0f, 118.0f, 58.0f, 9.5f, 38.0f, 32.0f, 3.2f, 62.0f, 48.0f, 72.0f, 0, 3},
        {"boombap-90s-sp", "90S DUSTY SAMPLER GLUE", "BOOM BAP", "Analog dynamic carving with warm tape saturation and relaxed release.", 34.0f, 4.0f, 14.0f, 155.0f, 72.0f, 8.5f, 48.0f, 32.0f, 1.5f, 58.0f, 36.0f, 72.0f, 0, 3},
        {"phonk-drift-808", "DRIFT COWBELL 808", "PHONK", "Aggressive overdrive and hard sidechain pump for Memphis sub bass.", 68.0f, 4.0f, 14.0f, 115.0f, 55.0f, 12.5f, 80.0f, 78.0f, 1.5f, 48.0f, 68.0f, 88.0f, 1, 3},
        {"edm-festival-drop", "MAINSTAGE FESTIVAL DROP", "EDM", "Deep rhythmic sidechain clearing maximum headroom for big-room kicks.", 84.0f, 4.0f, 14.0f, 165.0f, 58.0f, 16.5f, 36.0f, 58.0f, 3.2f, 48.0f, 64.0f, 90.0f, 1, 2},
        {"house-classic-4x4", "CLASSIC 4X4 PUMP", "HOUSE", "Musical quarter-note sidechain breathing with warm synth bass sheen.", 62.0f, 4.0f, 14.0f, 138.0f, 62.0f, 9.5f, 38.0f, 32.0f, 2.8f, 48.0f, 46.0f, 72.0f, 0, 3},
        {"tech-house-rolling", "ROLLING TECH SUB", "TECH HOUSE", "Tight club-ready offbeat lock with crisp 52 Hz dynamic notch.", 54.0f, 4.0f, 14.0f, 88.0f, 52.0f, 10.5f, 48.0f, 32.0f, 1.5f, 72.0f, 68.0f, 86.0f, 1, 1},
        {"tech-house-warehouse", "WAREHOUSE RUMBLE LOCK", "TECH HOUSE", "Aggressive low-band ducking leaving upper bass percussive stabs intact.", 52.0f, 4.0f, 14.0f, 95.0f, 48.0f, 14.0f, 44.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"deep-house-velvet", "VELVET DEEP SUB", "DEEP HOUSE", "Silky low-end blend stabilizing sub fundamentals without pumping.", 36.0f, 4.0f, 14.0f, 158.0f, 50.0f, 6.5f, 16.0f, 32.0f, 3.0f, 48.0f, 28.0f, 72.0f, 0, 1},
        {"techno-berlin-rumble", "BERLIN INDUSTRIAL RUMBLE", "TECHNO", "Deep sub-rumble carving with heavy saturation and locked phase.", 70.0f, 4.0f, 14.0f, 128.0f, 46.0f, 16.0f, 62.0f, 32.0f, 4.5f, 48.0f, 36.0f, 72.0f, 1, 3},
        {"melodic-techno-afterlife", "WIDE ARP SUB ANCHOR", "MELODIC TECHNO", "Clean separation for rolling 16th-note synth basses.", 48.0f, 4.0f, 14.0f, 105.0f, 56.0f, 8.5f, 24.0f, 46.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"prog-house-glide", "PROGRESSIVE LIFT", "PROGRESSIVE HOUSE", "Smooth logarithmic contour breathing naturally across chord progressions.", 42.0f, 4.0f, 14.0f, 195.0f, 64.0f, 7.5f, 14.0f, 62.0f, 0.5f, 48.0f, 28.0f, 64.0f, 0, 1},
        {"future-bass-superpump", "SUPER-SAW SUB DUCK", "FUTURE BASS", "Deep dramatic sidechain keeping wide chord bass stacks crystal clear.", 76.0f, 4.0f, 14.0f, 160.0f, 64.0f, 8.5f, 24.0f, 54.0f, 1.5f, 48.0f, 36.0f, 72.0f, 1, 3},
        {"dubstep-brostep-sub", "140 BPM SUB-WOBBLE LOCK", "DUBSTEP", "Instantaneous transient carve for heavy sub-bass beneath halftime kicks.", 68.0f, 4.0f, 14.0f, 78.0f, 50.0f, 16.0f, 56.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 1, 3},
        {"dnb-neuro-snap", "174 BPM NEURO SNAP", "DRUM & BASS", "Razor-fast 40 ms recovery preserving high-speed Reese bass mid-range.", 60.0f, 0.5f, 14.0f, 40.0f, 68.0f, 13.0f, 54.0f, 32.0f, 1.5f, 68.0f, 36.0f, 72.0f, 1, 3},
        {"reggaeton-dembow", "DEMBOW SUB-LOCK", "REGGAETON", "Syncopated groove alignment for dembow kicks and heavy chest bass.", 62.0f, 4.0f, 14.0f, 82.0f, 60.0f, 12.0f, 44.0f, 32.0f, 3.4f, 48.0f, 36.0f, 86.0f, 1, 3},
        {"dancehall-yard-sub", "YARD HEAVY SUB", "DANCEHALL", "Chest-thumping 45 Hz weight with focused mid-bass clarity.", 40.0f, 4.0f, 14.0f, 115.0f, 56.0f, 8.5f, 24.0f, 32.0f, 4.0f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"pop-radio-clean", "MODERN RADIO POLISH", "POP", "Inaudible dynamic ducking locking kick punch on all speaker systems.", 32.0f, 4.0f, 14.0f, 88.0f, 64.0f, 8.5f, 24.0f, 48.0f, 1.5f, 55.0f, 36.0f, 72.0f, 0, 3},
        {"rnb-silk-sub", "VELVET R&B POCKET", "R&B", "Lush sub warmth and gentle 54 Hz dip for smooth finger-bass.", 28.0f, 4.0f, 14.0f, 130.0f, 54.0f, 8.5f, 24.0f, 32.0f, 2.6f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"soul-motown-warm", "VINTAGE MOTOWN WARMTH", "SOUL", "Tube harmonic bloom for P-Bass and acoustic kick resonance.", 22.0f, 4.0f, 14.0f, 140.0f, 78.0f, 8.5f, 38.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"funk-slap-pocket", "SLAP & KICK TIGHT POCKET", "FUNK", "Preserves percussive slap transients while cleaning 76 Hz overlap.", 30.0f, 4.0f, 14.0f, 65.0f, 76.0f, 8.5f, 24.0f, 32.0f, 1.5f, 78.0f, 36.0f, 72.0f, 0, 3},
        {"rock-arena-drive", "ARENA ROCK PICKED BASS", "ROCK", "Carves 66 Hz kick punch without thinning gritty picked bass growl.", 26.0f, 4.0f, 14.0f, 62.0f, 66.0f, 8.5f, 48.0f, 58.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"metal-double-kick", "DOUBLE-KICK PRECISION", "METAL", "Ultra-fast 32 ms recovery for rapid double-kick clarity.", 34.0f, 0.6f, 14.0f, 32.0f, 72.0f, 8.5f, 58.0f, 32.0f, 1.5f, 76.0f, 36.0f, 72.0f, 1, 3},
        {"cinematic-braam-sub", "TRAILER IMPACT & SUB BRAAM", "CINEMATIC", "Massive 38 Hz weight and slow release for taiko impacts.", 45.0f, 4.0f, 14.0f, 240.0f, 44.0f, 8.5f, 24.0f, 32.0f, 5.0f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"orchestral-timpani", "TIMPANI & CONTRABASS", "ORCHESTRAL", "Ultra-transparent phase-aligned dip for acoustic bass resonance.", 18.0f, 4.0f, 14.0f, 190.0f, 62.0f, 4.5f, 8.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"lofi-warm-tape", "WARM CASSETTE SUB", "LO-FI", "Soft rounded saturation with gentle kick breathing.", 30.0f, 4.0f, 14.0f, 165.0f, 68.0f, 8.5f, 42.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"ambient-drone-anchor", "SUB DRONE SPACE", "AMBIENT", "Long smooth curves preventing abrupt gain jumps on sustained pads.", 22.0f, 14.0f, 14.0f, 320.0f, 52.0f, 8.5f, 24.0f, 32.0f, 1.5f, 48.0f, 36.0f, 72.0f, 0, 3},
        {"acoustic-upright-clean", "UPRIGHT & KICK CLARITY", "ACOUSTIC", "Subtle frequency carving preserving wooden body tone of upright bass.", 16.0f, 4.0f, 14.0f, 120.0f, 74.0f, 8.5f, 24.0f, 32.0f, 1.5f, 62.0f, 36.0f, 72.0f, 0, 3}
        };
        return specs;
    }

    static juce::StringArray getGenreCategories() {
        return {
            "AFROBEAT", "AMAPIANO", "MOMBATHON", "AFROBEATS FUSION", "TRAP", "DRILL",
            "HIP-HOP", "BOOM BAP", "PHONK", "EDM", "HOUSE", "TECH HOUSE", "DEEP HOUSE",
            "TECHNO", "MELODIC TECHNO", "PROGRESSIVE HOUSE", "FUTURE BASS", "DUBSTEP",
            "DRUM & BASS", "REGGAETON", "DANCEHALL", "POP", "R&B", "SOUL", "FUNK",
            "ROCK", "METAL", "CINEMATIC", "ORCHESTRAL", "LO-FI", "AMBIENT",
            "ACOUSTIC", "GENERAL PURPOSE"
        };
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

    bool saveUserPreset(const juce::String& name,
                        const juce::String& category = "GENERAL PURPOSE",
                        const juce::String& description = "Custom user low-end configuration.") {
        const auto safeName = sanitizePresetName(name);
        if (safeName.isEmpty()) return false;
        const auto target = userDirectory.getChildFile(safeName + ".asgpreset");
        if (!target.isAChildOf(userDirectory)) return false;
        auto state = apvts.copyState();
        state.setProperty("presetCategory", category.isNotEmpty() ? category : "GENERAL PURPOSE", nullptr);
        state.setProperty("presetDescription", description.isNotEmpty() ? description : "Custom user low-end configuration.", nullptr);
        std::unique_ptr<juce::XmlElement> xml(state.createXml());
        if (!xml) return false;
        return xml->writeTo(target);
    }

    bool loadUserPreset(const juce::String& name, juce::String* outCategory = nullptr) {
        const auto safeName = sanitizePresetName(name);
        if (safeName.isEmpty()) return false;
        const auto target = userDirectory.getChildFile(safeName + ".asgpreset");
        if (!target.isAChildOf(userDirectory) || !target.existsAsFile()) return false;
        if (auto xml = juce::XmlDocument::parse(target)) {
            auto tree = juce::ValueTree::fromXml(*xml);
            if (!tree.isValid() || !tree.hasType(apvts.state.getType())) return false;
            if (outCategory != nullptr)
                *outCategory = tree.getProperty("presetCategory", "USER").toString();
            apvts.replaceState(tree);
            return true;
        }
        return false;
    }

    bool renameUserPreset(const juce::String& oldName, const juce::String& newName) {
        const auto safeOld = sanitizePresetName(oldName);
        const auto safeNew = sanitizePresetName(newName);
        if (safeOld.isEmpty() || safeNew.isEmpty() || safeOld == safeNew) return false;
        const auto src = userDirectory.getChildFile(safeOld + ".asgpreset");
        const auto dst = userDirectory.getChildFile(safeNew + ".asgpreset");
        if (!src.isAChildOf(userDirectory) || !dst.isAChildOf(userDirectory) || !src.existsAsFile()) return false;
        return src.moveFileTo(dst);
    }

    bool deleteUserPreset(const juce::String& name) {
        const auto safeName = sanitizePresetName(name);
        if (safeName.isEmpty()) return false;
        const auto target = userDirectory.getChildFile(safeName + ".asgpreset");
        if (!target.isAChildOf(userDirectory)) return false;
        return target.deleteFile();
    }

    std::vector<UserPresetInfo> listUserPresets() const {
        std::vector<UserPresetInfo> out;
        if (!userDirectory.exists()) return out;
        auto files = userDirectory.findChildFiles(juce::File::findFiles, false, "*.asgpreset");
        files.sort();
        for (const auto& f : files) {
            UserPresetInfo info;
            info.name = f.getFileNameWithoutExtension();
            info.id = "user:" + info.name;
            info.category = "GENERAL PURPOSE";
            info.description = "Custom user low-end configuration.";
            if (auto xml = juce::XmlDocument::parse(f)) {
                auto tree = juce::ValueTree::fromXml(*xml);
                info.category = tree.getProperty("presetCategory", "GENERAL PURPOSE").toString();
                info.description = tree.getProperty("presetDescription", info.description).toString();
                for (int i = 0; i < tree.getNumChildren(); ++i) {
                    auto ch = tree.getChild(i);
                    const auto pid = ch.getProperty("id").toString();
                    const float val = static_cast<float>(ch.getProperty("value", 0.0));
                    if (pid == "duck_amount") info.duckAmount = val;
                    else if (pid == "duck_release") info.releaseMs = val;
                    else if (pid == "dyn_focus") info.dynFocusHz = val;
                    else if (pid == "dyn_depth") info.dynDepthDb = val;
                    else if (pid == "sat_drive") info.satDrive = val;
                }
            }
            out.push_back(info);
        }
        return out;
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::File userDirectory;
};

} // namespace ashkar::presets
