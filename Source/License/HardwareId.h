#pragma once
#include <JuceHeader.h>
#include "Ed25519Verify.h"
#include <string>
#include <vector>

#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
#elif defined(__APPLE__)
  #include <CoreFoundation/CoreFoundation.h>
  #include <IOKit/IOKitLib.h>
#endif

namespace ashkar::license {

class HardwareId {
public:
    // Versioned fingerprint so future revisions remain backward-compatible.
    // Intentionally excludes RAM size, GPU model, MAC address, IP, CPU model, or removable drives.
    // Shared across all plugin formats (VST3 / AU / AAX / Standalone) on the same computer.
    static juce::String getFingerprint() {
        const juce::String combined = collectStableComponents();
        const std::string hash = ashkar::crypto::sha256Hex("hwid_v1|" + combined.toStdString());
        return juce::String("hwid_v1:") + juce::String(hash);
    }

    static juce::String getShortDisplayId() {
        const juce::String fp = getFingerprint();
        const juce::String hex = fp.fromFirstOccurrenceOf(":", false, false);
        return "HW1-" + hex.substring(0, 4).toUpperCase() + "-" +
               hex.substring(4, 8).toUpperCase() + "-" +
               hex.substring(8, 12).toUpperCase();
    }

private:
    static bool isPlaceholderString(const juce::String& s) {
        const auto lower = s.trim().toLowerCase();
        return lower.isEmpty() ||
               lower.contains("to be filled") ||
               lower.contains("default string") ||
               lower == "none" ||
               lower == "n/a" ||
               lower == "00000000-0000-0000-0000-000000000000" ||
               lower == "ffffffff-ffff-ffff-ffff-ffffffffffff";
    }

    static juce::String collectStableComponents() {
        juce::StringArray parts;
#ifdef _WIN32
        // 1. Windows Cryptography MachineGuid
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", 0,
                          KEY_READ | KEY_WOW64_64KEY, &hKey) == ERROR_SUCCESS) {
            wchar_t buf[256]{};
            DWORD bufSize = sizeof(buf);
            DWORD type = 0;
            if (RegQueryValueExW(hKey, L"MachineGuid", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &bufSize) == ERROR_SUCCESS &&
                type == REG_SZ) {
                const juce::String guid(buf);
                if (!isPlaceholderString(guid)) parts.add("MG:" + guid.trim().toLowerCase());
            }
            RegCloseKey(hKey);
        }

        // 2. SMBIOS Firmware Table (System UUID Type 1 + Baseboard Serial Type 2)
        const UINT size = GetSystemFirmwareTable('RSMB', 0, nullptr, 0);
        if (size > 8 && size < 1024 * 1024) {
            std::vector<uint8_t> raw(size);
            if (GetSystemFirmwareTable('RSMB', 0, raw.data(), size) == size) {
                const uint8_t* ptr = raw.data() + 8;
                const uint8_t* end = raw.data() + size;
                while (ptr + 4 <= end) {
                    const uint8_t type = ptr[0];
                    const uint8_t length = ptr[1];
                    if (length < 4 || ptr + length > end) break;

                    if (type == 1 && length >= 0x18) {
                        const std::string uuidHex = ashkar::crypto::bytesToHex(ptr + 0x08, 16);
                        if (!isPlaceholderString(uuidHex)) parts.add("SMUUID:" + juce::String(uuidHex));
                    } else if (type == 2 && length >= 0x08) {
                        const uint8_t serialIdx = ptr[0x07];
                        const juce::String boardSerial = readSmbiosString(ptr + length, end, serialIdx);
                        if (!isPlaceholderString(boardSerial)) parts.add("MB:" + boardSerial.toLowerCase());
                    }

                    const uint8_t* strPtr = ptr + length;
                    while (strPtr + 1 < end && !(strPtr[0] == 0 && strPtr[1] == 0)) ++strPtr;
                    ptr = strPtr + 2;
                    if (type == 127) break;
                }
            }
        }
#elif defined(__APPLE__)
        // macOS IOKit IOPlatformExpertDevice (identical across Intel x86_64, Apple Silicon ARM64, VST3, AU, AAX)
        CFMutableDictionaryRef matching = IOServiceMatching("IOPlatformExpertDevice");
        if (matching != nullptr) {
            #if defined(__MAC_12_0) && __MAC_OS_X_VERSION_MIN_REQUIRED >= 120000
            io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault, matching);
            #else
            io_service_t service = IOServiceGetMatchingService(kIOMasterPortDefault, matching);
            #endif
            if (service != IO_OBJECT_NULL) {
                auto readCfProp = [service](CFStringRef key) -> juce::String {
                    CFTypeRef prop = IORegistryEntryCreateCFProperty(service, key, kCFAllocatorDefault, 0);
                    if (prop == nullptr) return {};
                    juce::String out;
                    if (CFGetTypeID(prop) == CFStringGetTypeID()) {
                        char buf[256]{};
                        if (CFStringGetCString(static_cast<CFStringRef>(prop), buf, sizeof(buf), kCFStringEncodingUTF8)) {
                            out = juce::String::fromUTF8(buf).trim();
                        }
                    }
                    CFRelease(prop);
                    return out;
                };

                const juce::String macUuid = readCfProp(CFSTR(kIOPlatformUUIDKey));
                if (!isPlaceholderString(macUuid)) parts.add("MACUUID:" + macUuid.toLowerCase());

                const juce::String macSerial = readCfProp(CFSTR(kIOPlatformSerialNumberKey));
                if (!isPlaceholderString(macSerial)) parts.add("MACSER:" + macSerial.toLowerCase());

                IOObjectRelease(service);
            }
        }
#endif
        if (parts.isEmpty()) {
            parts.add("HOST:" + juce::SystemStats::getComputerName());
            parts.add("UID:" + juce::SystemStats::getUniqueDeviceID());
        }
        return parts.joinIntoString("|");
    }

#ifdef _WIN32
    static juce::String readSmbiosString(const uint8_t* start, const uint8_t* end, uint8_t index) {
        if (index == 0) return {};
        const uint8_t* cur = start;
        uint8_t currentIdx = 1;
        while (cur < end && *cur != 0) {
            const char* str = reinterpret_cast<const char*>(cur);
            const size_t len = strnlen(str, static_cast<size_t>(end - cur));
            if (currentIdx == index) return juce::String::fromUTF8(str, static_cast<int>(len)).trim();
            cur += len + 1;
            ++currentIdx;
        }
        return {};
    }
#endif
};

} // namespace ashkar::license
