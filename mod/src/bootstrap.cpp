#include "diagnostics.h"
#include "executable_check.h"

#include <windows.h>

#include <string>

namespace {

enum BootstrapStatus : LONG {
    kStarting = 0,
    kCompatible = 1,
    kRejected = 2,
    kStopped = 3,
};

HMODULE g_module = nullptr;
volatile LONG g_status = kStarting;
volatile LONG g_shutdown = 0;

std::wstring module_directory() {
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(g_module, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return L".";
    }
    std::wstring directory(path, length);
    size_t separator = directory.find_last_of(L"\\/");
    if (separator == std::wstring::npos) {
        return L".";
    }
    directory.resize(separator);
    return directory;
}

DWORD WINAPI bootstrap_thread(void *) {
    saga::mod::log_line(L"diagnostic bootstrap started");
    std::wstring manifest = module_directory() + L"\\bindings.ini";
    saga::mod::ExecutableCheck check = saga::mod::check_host_executable(manifest);
    saga::mod::log_line(check.details);
    if (InterlockedCompareExchange(&g_shutdown, 0, 0) == 0) {
        InterlockedExchange(&g_status, check.compatible ? kCompatible : kRejected);
    }
    if (check.compatible) {
        saga::mod::log_line(L"no hooks installed; game state is unchanged");
    }
    return 0;
}

}

extern "C" __declspec(dllexport) LONG WINAPI SagaModGetBootstrapStatus() {
    return InterlockedCompareExchange(&g_status, 0, 0);
}

extern "C" __declspec(dllexport) void WINAPI SagaModShutdown() {
    InterlockedExchange(&g_shutdown, 1);
    InterlockedExchange(&g_status, kStopped);
    saga::mod::log_line(L"diagnostic bootstrap shut down");
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = instance;
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, bootstrap_thread, nullptr, 0, nullptr);
        if (thread != nullptr) {
            CloseHandle(thread);
        } else {
            InterlockedExchange(&g_status, kRejected);
        }
    }
    return TRUE;
}
