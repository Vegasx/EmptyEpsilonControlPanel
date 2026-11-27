#pragma once
#include <windows.h>
#include <winhttp.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include "json.h"

namespace epsilon {
inline std::wstring wide(std::string_view s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (!n) throw std::runtime_error("Invalid UTF-8 text");
    std::wstring result(n, 0); MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), result.data(), n); return result;
}
inline std::string narrow(std::wstring_view s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    if (!n) throw std::runtime_error("Invalid UTF-16 text");
    std::string result(n, 0); WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), result.data(), n, nullptr, nullptr); return result;
}
struct InternetHandle {
    HINTERNET value = nullptr;
    InternetHandle() = default; explicit InternetHandle(HINTERNET h) : value(h) { if (!h) throw std::runtime_error("WinHTTP error " + std::to_string(GetLastError())); }
    ~InternetHandle() { if (value) WinHttpCloseHandle(value); }
    InternetHandle(const InternetHandle&) = delete; InternetHandle& operator=(const InternetHandle&) = delete;
};
struct Endpoint {
    std::wstring host, path; INTERNET_PORT port; bool secure;
    explicit Endpoint(const std::wstring& url) {
        URL_COMPONENTS u{}; u.dwStructSize = sizeof(u); u.dwHostNameLength = u.dwUrlPathLength = u.dwExtraInfoLength = u.dwUserNameLength = u.dwPasswordLength = static_cast<DWORD>(-1);
        if (url.find(L'\0') != std::wstring::npos || !WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &u) ||
            (u.nScheme != INTERNET_SCHEME_HTTP && u.nScheme != INTERNET_SCHEME_HTTPS) || !u.dwHostNameLength || u.dwUserNameLength || u.dwPasswordLength || url.find(L'#') != std::wstring::npos)
            throw std::runtime_error("Endpoint must be an http:// or https:// URL without credentials or fragment");
        host.assign(u.lpszHostName, u.dwHostNameLength); path.assign(u.lpszUrlPath, u.dwUrlPathLength); if (path.empty()) path = L"/";
        if (u.dwExtraInfoLength) path.append(u.lpszExtraInfo, u.dwExtraInfoLength);
        port = u.nPort; secure = u.nScheme == INTERNET_SCHEME_HTTPS;
    }
};

}
