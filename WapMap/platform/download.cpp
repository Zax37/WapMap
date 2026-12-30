#include "download.h"

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#include <thread>

namespace {
    struct Handle {
        HINTERNET handle;

        Handle(HINTERNET handle) : handle(handle) {}

        Handle(const Handle &) = delete;

        ~Handle() { if (handle) WinHttpCloseHandle(handle); }

        operator HINTERNET() const { return handle; }
    };

    std::string LastError(const char *what) {
        return std::string(what) + " failed with error " + std::to_string(GetLastError());
    }

    // Returns the error, empty when there was none.
    std::string Fetch(const std::string &url, Platform::Download::State &state) {
        const std::wstring address(url.begin(), url.end()); // addresses are ASCII
        URL_COMPONENTS parts{};
        parts.dwStructSize = sizeof(parts);
        parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
        if (!WinHttpCrackUrl(address.c_str(), 0, 0, &parts)) return LastError("WinHttpCrackUrl");
        const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
        const std::wstring path = std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) +
                                  std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength);

        // GitHub refuses requests without a user agent. Redirections are followed by default, but never from HTTPS to HTTP.
        const Handle session = WinHttpOpen(L"WapMap", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                           WINHTTP_NO_PROXY_BYPASS, 0);
        if (!session) return LastError("WinHttpOpen");
        const Handle connection = WinHttpConnect(session, host.c_str(), parts.nPort, 0);
        if (!connection) return LastError("WinHttpConnect");
        const Handle request = WinHttpOpenRequest(connection, L"GET", path.empty() ? L"/" : path.c_str(), nullptr,
                                                  WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                  parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
        if (!request) return LastError("WinHttpOpenRequest");
        if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
            return LastError("WinHttpSendRequest");
        if (!WinHttpReceiveResponse(request, nullptr)) return LastError("WinHttpReceiveResponse");

        DWORD status = 0, statusSize = sizeof(status);
        if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                                 &status, &statusSize, WINHTTP_NO_HEADER_INDEX))
            return LastError("WinHttpQueryHeaders");
        if (status != 200) return "the server answered with status " + std::to_string(status);

        std::string buffer(64 * 1024, '\0');
        while (!state.cancelled) {
            DWORD count = 0;
            if (!WinHttpReadData(request, buffer.data(), static_cast<DWORD>(buffer.size()), &count))
                return LastError("WinHttpReadData");
            if (!count) return "";
            state.data.append(buffer, 0, count);
            state.received = state.data.size();
        }
        return "cancelled";
    }
}
#endif

Platform::Download::Download(const std::string &url) : state(std::make_shared<State>()) {
#ifdef _WIN32
    try {
        std::thread([url, state = state] {
            try {
                state->error = Fetch(url, *state);
            } catch (const std::exception &exception) {
                state->error = exception.what();
            }
            state->finished = true;
        }).detach();
    } catch (const std::exception &exception) {
        state->error = exception.what();
        state->finished = true;
    }
#else
    state->error = "not supported on this system";
    state->finished = true;
#endif
}

Platform::Download::~Download() {
    state->cancelled = true;
}
