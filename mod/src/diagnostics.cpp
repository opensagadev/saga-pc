#include "diagnostics.h"

#include <windows.h>

#include <string>

namespace saga::mod {

void log_line(const std::wstring &message) {
    std::wstring line = L"[saga-multiplayer] " + message + L"\r\n";
    OutputDebugStringW(line.c_str());

    wchar_t local_app_data[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", local_app_data, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return;
    }

    std::wstring directory = local_app_data;
    directory += L"\\SagaPC\\multiplayer";
    CreateDirectoryW((std::wstring(local_app_data) + L"\\SagaPC").c_str(), nullptr);
    CreateDirectoryW(directory.c_str(), nullptr);

    std::wstring path = directory + L"\\bootstrap.log";
    HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }

    int bytes_needed = WideCharToMultiByte(CP_UTF8, 0, line.data(),
                                           static_cast<int>(line.size()),
                                           nullptr, 0, nullptr, nullptr);
    if (bytes_needed > 0) {
        std::string utf8(static_cast<size_t>(bytes_needed), '\0');
        WideCharToMultiByte(CP_UTF8, 0, line.data(), static_cast<int>(line.size()),
                            utf8.data(), bytes_needed, nullptr, nullptr);
        DWORD bytes_written = 0;
        WriteFile(file, utf8.data(), static_cast<DWORD>(utf8.size()), &bytes_written,
                  nullptr);
    }
    CloseHandle(file);
}

}
