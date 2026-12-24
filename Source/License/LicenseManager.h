#pragma once
#include <JuceHeader.h>
#include <atomic>
#include <functional>
#include <memory>
#include <thread>
#include "LicenseClient.h"
#include "LicenseStorage.h"

namespace ashkar::license {

class LicenseManager {
public:
    LicenseManager() {
        refreshFromLocalStorage();
    }

    ~LicenseManager() {
        aliveFlag->store(false, std::memory_order_release);
    }

    // Lock-free read on real-time audio thread
    bool isLicensed() const noexcept {
        return licensedFlag.load(std::memory_order_acquire);
    }

    VerifiedLicenseRecord getStatusSnapshot() const {
        const juce::ScopedLock sl(lock);
        return currentRecord;
    }

    void refreshFromLocalStorage() {
        const auto rec = LicenseStorage::loadAndVerifyOffline();
        {
            const juce::ScopedLock sl(lock);
            currentRecord = rec;
        }
        licensedFlag.store(rec.valid, std::memory_order_release);
    }

    // Executes network call on background thread; invokes callback on JUCE Message Thread safely
    void activateAsync(const juce::String& email,
                       const juce::String& licenseKey,
                       std::function<void(bool success, juce::String message)> onComplete) {
        const juce::String cleanEmail = email.trim().toLowerCase();
        const juce::String cleanKey = licenseKey.trim().toUpperCase();
        auto alive = aliveFlag;

        std::thread([this, alive, cleanEmail, cleanKey, cb = std::move(onComplete)]() {
            const ApiResponse resp = LicenseClient::activate(cleanEmail, cleanKey);
            if (!alive->load(std::memory_order_acquire)) return;

            bool success = false;
            juce::String finalMsg = resp.message;

            if (resp.ok && resp.tokenJson.isNotEmpty() && resp.signatureHex.isNotEmpty()) {
                const auto verified = LicenseStorage::verifySignedToken(resp.tokenJson, resp.signatureHex, cleanEmail);
                if (verified.valid) {
                    if (LicenseStorage::saveEncryptedActivation(cleanEmail, resp.tokenJson, resp.signatureHex)) {
                        if (!alive->load(std::memory_order_acquire)) return;
                        {
                            const juce::ScopedLock sl(lock);
                            currentRecord = verified;
                        }
                        licensedFlag.store(true, std::memory_order_release);
                        success = true;
                        finalMsg = "Activation Successful.";
                    } else {
                        finalMsg = "Activation verified, but failed to save encrypted local license.";
                    }
                } else {
                    finalMsg = verified.errorMessage;
                }
            }

            if (cb && alive->load(std::memory_order_acquire)) {
                juce::MessageManager::callAsync([alive, cb, success, finalMsg]() {
                    if (alive->load(std::memory_order_acquire)) cb(success, finalMsg);
                });
            }
        }).detach();
    }

private:
    std::shared_ptr<std::atomic<bool>> aliveFlag = std::make_shared<std::atomic<bool>>(true);
    std::atomic<bool> licensedFlag { false };
    mutable juce::CriticalSection lock;
    VerifiedLicenseRecord currentRecord;
};

} // namespace ashkar::license
