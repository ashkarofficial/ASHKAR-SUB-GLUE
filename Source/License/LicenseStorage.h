#pragma once
#include <JuceHeader.h>
#include "Ed25519Verify.h"
#include "HardwareId.h"
#include "LicenseConfig.h"

#ifdef _WIN32
  #include <wincrypt.h>
#elif defined(__APPLE__)
  #include <CoreFoundation/CoreFoundation.h>
  #include <Security/Security.h>
#endif

namespace ashkar::license {

struct VerifiedLicenseRecord {
    bool valid = false;
    juce::String licenseId;
    juce::String productId;
    juce::String registeredEmail;
    juce::String licenseType;
    juce::String issuedAt;
    juce::String expiresAt;
    bool offlinePermanent = true;
    juce::String errorMessage;
};

class LicenseStorage {
public:
    static juce::File getLicenseFile() {
        auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("AshkarAudio")
                       .getChildFile("AshkarSubGlue");
        if (!dir.exists()) dir.createDirectory();
        return dir.getChildFile("license.dat");
    }

    static bool saveEncryptedActivation(const juce::String& email,
                                        const juce::String& tokenJson,
                                        const juce::String& signatureHex) {
        auto obj = new juce::DynamicObject();
        obj->setProperty("email", email.trim().toLowerCase());
        obj->setProperty("tokenJson", tokenJson);
        obj->setProperty("signatureHex", signatureHex);
        const juce::String serialized = juce::JSON::toString(juce::var(obj), true);

        juce::MemoryBlock plain(serialized.toRawUTF8(), serialized.getNumBytesAsUTF8());
        bool savedAny = false;

#ifdef _WIN32
        juce::MemoryBlock protectedData;
        if (dpapiProtect(plain, protectedData)) {
            savedAny = getLicenseFile().replaceWithData(protectedData.getData(), protectedData.getSize());
        }
#elif defined(__APPLE__)
        // Save both in macOS Keychain (shared across sandboxed Logic AUHostingService & non-sandboxed VST3/AAX)
        // and in ~/Library/Application Support/AshkarAudio/AshkarSubGlue/license.dat
        const bool kcSaved = macKeychainSave(plain);
        const bool fileSaved = getLicenseFile().replaceWithData(plain.getData(), plain.getSize());
        savedAny = kcSaved || fileSaved;
#else
        savedAny = getLicenseFile().replaceWithData(plain.getData(), plain.getSize());
#endif
        return savedAny;
    }

    static VerifiedLicenseRecord loadAndVerifyOffline() {
        VerifiedLicenseRecord out;
        juce::MemoryBlock plain;

#ifdef _WIN32
        auto file = getLicenseFile();
        if (!file.existsAsFile()) {
            out.errorMessage = "Product not activated on this computer.";
            return out;
        }
        juce::MemoryBlock encrypted;
        if (!file.loadFileAsData(encrypted) || encrypted.getSize() == 0) {
            out.errorMessage = "License data unreadable.";
            return out;
        }
        if (!dpapiUnprotect(encrypted, plain)) {
            out.errorMessage = "Local license protection could not be unlocked for this Windows user/computer.";
            return out;
        }
#elif defined(__APPLE__)
        if (!macKeychainLoad(plain)) {
            auto file = getLicenseFile();
            if (!file.existsAsFile() || !file.loadFileAsData(plain) || plain.getSize() == 0) {
                out.errorMessage = "Product not activated on this Mac.";
                return out;
            }
        }
#else
        auto file = getLicenseFile();
        if (!file.existsAsFile() || !file.loadFileAsData(plain) || plain.getSize() == 0) {
            out.errorMessage = "Product not activated on this computer.";
            return out;
        }
#endif

        const juce::String jsonText = juce::String::fromUTF8(
            static_cast<const char*>(plain.getData()), static_cast<int>(plain.getSize()));
        const juce::var wrapper = juce::JSON::parse(jsonText);
        if (!wrapper.isObject()) {
            out.errorMessage = "Corrupted license container.";
            return out;
        }

        const juce::String storedEmail = wrapper.getProperty("email", "").toString().trim().toLowerCase();
        const juce::String tokenJson = wrapper.getProperty("tokenJson", "").toString();
        const juce::String signatureHex = wrapper.getProperty("signatureHex", "").toString();
        return verifySignedToken(tokenJson, signatureHex, storedEmail);
    }

    static VerifiedLicenseRecord verifySignedToken(const juce::String& tokenJson,
                                                   const juce::String& signatureHex,
                                                   const juce::String& expectedEmailLower) {
        VerifiedLicenseRecord out;
        if (!ashkar::crypto::verifyEd25519Hex(
                ASHKAR_ED25519_PUBKEY_HEX, tokenJson.toStdString(), signatureHex.toStdString())) {
            out.errorMessage = "Invalid or tampered activation token signature.";
            return out;
        }

        const juce::var tokenVar = juce::JSON::parse(tokenJson);
        if (!tokenVar.isObject()) {
            out.errorMessage = "Malformed activation token.";
            return out;
        }

        const juce::String productId = tokenVar.getProperty("productId", "").toString();
        const juce::String tokenFp = tokenVar.getProperty("deviceFingerprint", "").toString().toLowerCase();
        const juce::String emailHash = tokenVar.getProperty("emailHash", "").toString().toLowerCase();
        const juce::String expiresAt = tokenVar.getProperty("expiresAt", "").toString();

        if (productId != ASHKAR_PRODUCT_ID) {
            out.errorMessage = "Product mismatch in activation token.";
            return out;
        }

        const juce::String currentFp = HardwareId::getFingerprint().toLowerCase();
        if (tokenFp != currentFp) {
            out.errorMessage = "Activation token is bound to a different computer.";
            return out;
        }

        if (expectedEmailLower.isNotEmpty()) {
            const juce::String expectedHash = juce::String(ashkar::crypto::sha256Hex(expectedEmailLower.toStdString()));
            if (emailHash != expectedHash) {
                out.errorMessage = "Email mismatch in activation token.";
                return out;
            }
        }

        if (expiresAt.isNotEmpty() && expiresAt != "null") {
            const auto expTime = juce::Time::fromISO8601(expiresAt);
            if (expTime.toMilliseconds() > 0 && juce::Time::getCurrentTime() > expTime) {
                out.errorMessage = "License has expired.";
                return out;
            }
        }

        out.valid = true;
        out.licenseId = tokenVar.getProperty("licenseId", "").toString();
        out.productId = productId;
        out.registeredEmail = expectedEmailLower;
        out.licenseType = tokenVar.getProperty("licenseType", "perpetual").toString();
        out.issuedAt = tokenVar.getProperty("issuedAt", "").toString();
        out.expiresAt = expiresAt;
        out.offlinePermanent = static_cast<bool>(tokenVar.getProperty("offlinePermanent", true));
        return out;
    }

    static void clearLocalActivation() {
        auto f = getLicenseFile();
        if (f.existsAsFile()) f.deleteFile();
#ifdef __APPLE__
        macKeychainDelete();
#endif
    }

private:
#ifdef _WIN32
    static bool dpapiProtect(const juce::MemoryBlock& in, juce::MemoryBlock& out) {
        DATA_BLOB inBlob { static_cast<DWORD>(in.getSize()), static_cast<BYTE*>(const_cast<void*>(in.getData())) };
        DATA_BLOB outBlob {};
        if (!CryptProtectData(&inBlob, L"AshkarSubGlueLicense", nullptr, nullptr, nullptr,
                              CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
            return false;
        }
        out.replaceAll(outBlob.pbData, outBlob.cbData);
        LocalFree(outBlob.pbData);
        return true;
    }

    static bool dpapiUnprotect(const juce::MemoryBlock& in, juce::MemoryBlock& out) {
        DATA_BLOB inBlob { static_cast<DWORD>(in.getSize()), static_cast<BYTE*>(const_cast<void*>(in.getData())) };
        DATA_BLOB outBlob {};
        if (!CryptUnprotectData(&inBlob, nullptr, nullptr, nullptr, nullptr,
                                CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
            return false;
        }
        out.replaceAll(outBlob.pbData, outBlob.cbData);
        LocalFree(outBlob.pbData);
        return true;
    }
#elif defined(__APPLE__)
    static CFMutableDictionaryRef makeKeychainQuery() {
        CFMutableDictionaryRef dict = CFDictionaryCreateMutable(
            kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionarySetValue(dict, kSecClass, kSecClassGenericPassword);
        CFDictionarySetValue(dict, kSecAttrService, CFSTR("com.ashkaraudio.subglue.license"));
        CFDictionarySetValue(dict, kSecAttrAccount, CFSTR("activation_v1"));
        return dict;
    }

    static bool macKeychainSave(const juce::MemoryBlock& data) {
        macKeychainDelete();
        CFMutableDictionaryRef query = makeKeychainQuery();
        CFDataRef payload = CFDataCreate(kCFAllocatorDefault, static_cast<const UInt8*>(data.getData()),
                                         static_cast<CFIndex>(data.getSize()));
        CFDictionarySetValue(query, kSecValueData, payload);
        CFDictionarySetValue(query, kSecAttrAccessible, kSecAttrAccessibleAfterFirstUnlock);
        const OSStatus status = SecItemAdd(query, nullptr);
        CFRelease(payload);
        CFRelease(query);
        return status == errSecSuccess;
    }

    static bool macKeychainLoad(juce::MemoryBlock& out) {
        CFMutableDictionaryRef query = makeKeychainQuery();
        CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
        CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitOne);
        CFTypeRef result = nullptr;
        const OSStatus status = SecItemCopyMatching(query, &result);
        CFRelease(query);
        if (status == errSecSuccess && result != nullptr && CFGetTypeID(result) == CFDataGetTypeID()) {
            CFDataRef d = static_cast<CFDataRef>(result);
            out.replaceAll(CFDataGetBytePtr(d), static_cast<size_t>(CFDataGetLength(d)));
            CFRelease(result);
            return out.getSize() > 0;
        }
        if (result != nullptr) CFRelease(result);
        return false;
    }

    static void macKeychainDelete() {
        CFMutableDictionaryRef query = makeKeychainQuery();
        SecItemDelete(query);
        CFRelease(query);
    }
#endif
};

} // namespace ashkar::license
