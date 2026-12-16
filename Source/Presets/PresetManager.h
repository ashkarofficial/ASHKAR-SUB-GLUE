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
        {"sub-glue-punch-dynamic", "SUB-GLUE PUNCH - DYNAMIC", "GENERAL PURPOSE", 45.0f, 4f, 14.0f, 115.0f, 62.0f, 8.5f, 24.0f},
        {"init-neutral", "NEUTRAL INIT", "GENERAL PURPOSE", 25.0f, 4f, 14.0f, 115.0f, 62.0f, 4f, 8.0f},
        {"afrobeat-bounce", "LAGOS BOUNCE POCKET", "AFROBEAT", 42.0f, 4f, 14.0f, 125.0f, 68.0f, 7.5f, 28.0f},
        {"amapiano-log-drum", "LOG DRUM SCULPTOR", "AMAPIANO", 38.0f, 4f, 14.0f, 115.0f, 54.0f, 11f, 44.0f},
        {"amapiano-sghubu", "DEEP SGHUBU SUB", "AMAPIANO", 46.0f, 4f, 14.0f, 135.0f, 48.0f, 8.5f, 24.0f},
        {"mombathon-108", "108 BPM DEM-SUB SLAM", "MOMBATHON", 58.0f, 4f, 14.0f, 105.0f, 66.0f, 8.5f, 38.0f},
        {"afro-fusion-silk", "AFRO-FUSION SILK SUB", "AFROBEATS FUSION", 36.0f, 4f, 14.0f, 115.0f, 56.0f, 8.5f, 24.0f},
        {"trap-808-long", "HEAVY 808 LONG SUSTAIN", "TRAP", 52.0f, 1f, 14.0f, 75.0f, 52.0f, 13.5f, 52.0f},
        {"trap-punchy-short", "PUNCHY SHORT 808", "TRAP", 60.0f, 0.8f, 14.0f, 52.0f, 62.0f, 8.5f, 24.0f},
        {"drill-glide-carve", "UK DRILL SLIDE CARVE", "DRILL", 54.0f, 4f, 14.0f, 68.0f, 48.0f, 14f, 58.0f},
        {"hiphop-modern-knock", "MODERN HIP-HOP KNOCK", "HIP-HOP", 44.0f, 4f, 14.0f, 118.0f, 58.0f, 8.5f, 36.0f},
        {"boombap-90s-sp", "90S DUSTY SAMPLER GLUE", "BOOM BAP", 34.0f, 4f, 14.0f, 155.0f, 72.0f, 8.5f, 48.0f}
        };
        return specs;
    }

    bool saveUserPreset(const juce::String& name) {
        auto state = apvts.copyState();
        std::unique_ptr<juce::XmlElement> xml(state.createXml());
        if (!xml) return false;
        return xml->writeTo(userDirectory.getChildFile(name + ".asgpreset"));
    }

    bool loadUserPreset(const juce::String& name) {
        auto target = userDirectory.getChildFile(name + ".asgpreset");
        if (!target.existsAsFile()) return false;
        if (auto xml = juce::XmlDocument::parse(target)) {
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            return true;
        }
        return false;
    }

    bool deleteUserPreset(const juce::String& name) {
        return userDirectory.getChildFile(name + ".asgpreset").deleteFile();
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::File userDirectory;
};

} // namespace ashkar::presets
