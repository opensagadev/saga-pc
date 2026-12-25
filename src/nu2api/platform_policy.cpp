#include "nu2api/nucore/nuapi.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nuwin32/nu2api_windows.h"
#include "nu2api/platform_policy.h"
#include <string.h>
#include "legoapi/ai/core/aisysall.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_SET()

// IGameExplorer as gameux.h declares it for C++, methods in table order.
struct PC_PLATFORM_POLICY {
    virtual HRESULT STDMETHODCALLTYPE QueryInterface(const IID *, void **) = 0; // 0x00
    virtual ULONG STDMETHODCALLTYPE AddRef() = 0;                               // 0x04
    virtual ULONG STDMETHODCALLTYPE Release() = 0;                              // 0x08
    virtual HRESULT STDMETHODCALLTYPE AddGame(BSTR, BSTR, i32, GUID *) = 0;     // 0x0c
    virtual HRESULT STDMETHODCALLTYPE RemoveGame(GUID) = 0;                     // 0x10
    virtual HRESULT STDMETHODCALLTYPE UpdateGame(GUID) = 0;                     // 0x14
    virtual HRESULT STDMETHODCALLTYPE VerifyAccess(BSTR, BOOL *) = 0;           // 0x18
};

extern "C" {
    extern const GUID PcPlatformPolicyClassId = {0x9a5ea990, 0x3034, 0x4d6f, {0x91, 0x28, 0x1, 0xf3, 0xc6, 0x10, 0x22, 0xbc}};
    extern const GUID PcPlatformPolicyInterfaceId = {0xe7b2fb72, 0xd728, 0x49b3, {0xa5, 0xf2, 0x18, 0xeb, 0xf5, 0xf1, 0x34, 0x9e}};
}

extern "C" i32 PcPlatformPolicy(u8 report_error) {
    BOOL allowed = TRUE;
    PC_PLATFORM_POLICY *policy = NULL;
    u8 initialized_com = CoInitialize(NULL) >= 0;
    HRESULT result = CoCreateInstance(PcPlatformPolicyClassId, NULL, 1, PcPlatformPolicyInterfaceId, (void **)&policy);
    if (result >= 0 && policy != NULL) {
        WCHAR executable[260] = {0};
        MultiByteToWideChar(0, 0, PcExecutableFilename, 260, executable, 260);
        BSTR name = SysAllocString(executable);
        HRESULT check_result = policy->VerifyAccess(name, &allowed);
        if (name != NULL) {
            SysFreeString(name);
        }
        if (check_result < 0) {
            allowed = FALSE;
        }
    } else {
        allowed = TRUE;
    }
    if (policy != NULL) {
        policy->Release();
    }
    if (initialized_com) {
        CoUninitialize();
    }
    if (!allowed && report_error) {
        NuLanguageGet();
        MessageBoxA(PCInputInstance, "You do not have sufficient permissions to play this game.", "Insufficient Permissions", MB_ICONERROR);
    }
    return allowed == TRUE;
}
