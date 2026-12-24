#pragma once
#include <JuceHeader.h>
#include "HardwareId.h"
#include "LicenseConfig.h"
#include "LicenseStorage.h"

#ifdef _WIN32
  #include <winhttp.h>
#endif

namespace ashkar::license {

struct ApiResponse {
    bool networkOk = false;
    int httpStatus = 0;
    bool ok = false;
    juce::String code;
    juce::String message;
    juce::String tokenJson;
    juce::String signatureHex;
};

class LicenseClient {
public:
    static ApiResponse activate(const juce::String& email, const juce::String& licenseKey) {
        auto payload = new juce::DynamicObject();
        payload->setProperty("productId", ASHKAR_PRODUCT_ID);
        payload->setProperty("email", email.trim().toLowerCase());
        payload->setProperty("licenseKey", licenseKey.trim().toUpperCase());
        payload->setProperty("deviceFingerprint", HardwareId::getFingerprint());
        payload->setProperty("pluginVersion", ASHKAR_PRODUCT_VERSION);
        payload->setProperty("requestId", juce::Uuid().toString());
        payload->setProperty("timestamp", static_cast<juce::int64>(juce::Time::getCurrentTime().toMilliseconds() / 1000));

        return postJson("/api/v1/licenses/activate", juce::JSON::toString(juce::var(payload), true));
    }

    static ApiResponse requestTransfer(const juce::String& email,
                                       const juce::String& licenseKey,
                                       const juce::String& reason) {
        auto payload = new juce::DynamicObject();
        payload->setProperty("productId", ASHKAR_PRODUCT_ID);
        payload->setProperty("email", email.trim().toLowerCase());
        payload->setProperty("licenseKey", licenseKey.trim().toUpperCase());
        payload->setProperty("newDeviceFingerprint", HardwareId::getFingerprint());
        payload->setProperty("reason", reason.trim());

        return postJson("/api/v1/licenses/transfer-request", juce::JSON::toString(juce::var(payload), true));
    }

private:
    static ApiResponse postJson(const juce::String& endpointPath, const juce::String& jsonBody) {
        ApiResponse resp;
        const juce::URL url(juce::String(ASHKAR_LICENSE_API_URL) + endpointPath);

#ifdef _WIN32
        const juce::String host = url.getDomain();
        const int port = url.getPort() > 0 ? url.getPort() : (url.getScheme() == "https" ? 443 : 80);
        const bool isHttps = url.getScheme() == "https";
        const juce::String pathOnly = "/" + url.getSubPath();

        HINTERNET hSession = WinHttpOpen(L"AshkarSubGlue-Plugin/1.0.0",
                                         WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                         WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hSession) {
            resp.message = "Connection Failed: Unable to initialize HTTP session.";
            return resp;
        }
        WinHttpSetTimeouts(hSession, 8000, 8000, 10000, 10000);

        HINTERNET hConnect = WinHttpConnect(hSession, host.toWideCharPointer(), static_cast<INTERNET_PORT>(port), 0);
        if (!hConnect) {
            WinHttpCloseHandle(hSession);
            resp.message = "Connection Failed: Unable to reach activation server.";
            return resp;
        }

        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", pathOnly.toWideCharPointer(), nullptr,
                                                WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                isHttps ? WINHTTP_FLAG_SECURE : 0);
        if (!hRequest) {
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            resp.message = "Connection Failed: Could not open request.";
            return resp;
        }

        const wchar_t* headers = L"Content-Type: application/json\r\n";
        const std::string bodyUtf8 = jsonBody.toStdString();
        BOOL sent = WinHttpSendRequest(hRequest, headers, static_cast<DWORD>(-1L),
                                       const_cast<char*>(bodyUtf8.data()), static_cast<DWORD>(bodyUtf8.size()),
                                       static_cast<DWORD>(bodyUtf8.size()), 0);
        if (sent && WinHttpReceiveResponse(hRequest, nullptr)) {
            DWORD statusCode = 0, statusSize = sizeof(statusCode);
            WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
            resp.networkOk = true;
            resp.httpStatus = static_cast<int>(statusCode);

            std::string rawResp;
            DWORD avail = 0;
            while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
                std::vector<char> chunk(avail);
                DWORD read = 0;
                if (WinHttpReadData(hRequest, chunk.data(), avail, &read) && read > 0) {
                    rawResp.append(chunk.data(), read);
                } else break;
            }
            parseJsonResponse(juce::String::fromUTF8(rawResp.c_str()), resp);
        } else {
            resp.message = "Connection Failed. Check your internet connection and try again.";
        }

        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
#else
        juce::StringPairArray respHeaders;
        int status = 0;
        const auto postUrl = url.withPOSTData(jsonBody);
        if (auto stream = postUrl.createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inPostData)
                                                        .withExtraHeaders("Content-Type: application/json")
                                                        .withConnectionTimeoutMs(10000)
                                                        .withStatusCode(&status))) {
            resp.networkOk = true;
            resp.httpStatus = status;
            parseJsonResponse(stream->readEntireStreamAsString(), resp);
        } else {
            resp.message = "Connection Failed. Check your internet connection and try again.";
        }
#endif
        if (resp.networkOk && resp.httpStatus >= 500 && resp.message.isEmpty()) {
            resp.message = "Activation Server Temporarily Unavailable. Please try again shortly.";
        }
        return resp;
    }

    static void parseJsonResponse(const juce::String& text, ApiResponse& out) {
        const juce::var v = juce::JSON::parse(text);
        if (!v.isObject()) {
            out.message = "Activation Server Temporarily Unavailable.";
            return;
        }
        out.ok = static_cast<bool>(v.getProperty("ok", false));
        out.code = v.getProperty("code", "").toString();
        out.message = v.getProperty("message", "").toString();
        out.tokenJson = v.getProperty("tokenJson", "").toString();
        out.signatureHex = v.getProperty("signatureHex", "").toString();
    }
};

} // namespace ashkar::license
