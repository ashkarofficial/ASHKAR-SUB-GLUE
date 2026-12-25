#pragma once
#include <JuceHeader.h>
#include <functional>
#include "../License/HardwareId.h"
#include "../License/LicenseConfig.h"
#include "../License/LicenseManager.h"

namespace ashkar::ui {

class LicenseStatusComponent : public juce::Component {
public:
    explicit LicenseStatusComponent(const ashkar::license::LicenseManager& lm, std::function<void()> onClose)
        : licenseManager(lm), closeCallback(std::move(onClose)) {
        addAndMakeVisible(closeBtn);
        closeBtn.setButtonText("CLOSE");
        juce::Component::SafePointer<LicenseStatusComponent> safeSelf(this);
        closeBtn.onClick = [safeSelf] {
            if (safeSelf && safeSelf->closeCallback) {
                auto cb = safeSelf->closeCallback;
                cb();
            }
        };

        addAndMakeVisible(supportBtn);
        supportBtn.setButtonText("Support / Hardware Transfer");
        supportBtn.setURL(juce::URL(ASHKAR_SUPPORT_URL));
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colour(0xCC1E120A));
        if (getWidth() < 420 || getHeight() < 320) return;
        const auto box = getLocalBounds().reduced(180, 130);
        if (box.isEmpty()) return;
        g.setColour(juce::Colour(0xFFF6EEDB));
        g.fillRoundedRectangle(box.toFloat(), 14.0f);
        g.setColour(juce::Colour(0xFF5D412C));
        g.drawRoundedRectangle(box.toFloat(), 14.0f, 1.5f);

        const auto rec = licenseManager.getStatusSnapshot();
        g.setColour(juce::Colour(0xFF24150B));
        g.setFont(juce::Font(juce::FontOptions(16.0f, juce::Font::bold)));
        g.drawText("LICENSE INFORMATION", box.getX() + 20, box.getY() + 16, box.getWidth() - 40, 26, juce::Justification::left);

        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::plain)));
        int y = box.getY() + 56;
        auto line = [&](const juce::String& k, const juce::String& v) {
            g.setColour(juce::Colour(0xFF5E4431));
            g.drawText(k, box.getX() + 20, y, 180, 22, juce::Justification::left);
            g.setColour(juce::Colour(0xFF24150B));
            g.drawText(v, box.getX() + 205, y, juce::jmax(20, box.getWidth() - 225), 22, juce::Justification::left);
            y += 26;
        };

        line("Product:", ASHKAR_PRODUCT_NAME " (Product " ASHKAR_PRODUCT_NUMBER ")");
        line("Version:", ASHKAR_PRODUCT_VERSION);
        line("Registered Email:", rec.registeredEmail.isNotEmpty() ? rec.registeredEmail : "Authorized Customer");
        line("License Type:", rec.licenseType.toUpperCase());
        line("Activation Status:", rec.valid ? "ACTIVATED (Offline Ready)" : "NOT ACTIVATED");
        line("Authorized Device:", ashkar::license::HardwareId::getShortDisplayId() + " (1 of 1 Computer)");
    }

    void resized() override {
        if (getWidth() < 420 || getHeight() < 320) return;
        const auto box = getLocalBounds().reduced(180, 130);
        supportBtn.setBounds(box.getX() + 20, box.getBottom() - 46, 220, 28);
        closeBtn.setBounds(box.getRight() - 104, box.getBottom() - 46, 84, 28);
    }

private:
    const ashkar::license::LicenseManager& licenseManager;
    std::function<void()> closeCallback;
    juce::TextButton closeBtn;
    juce::HyperlinkButton supportBtn;
};

} // namespace ashkar::ui
