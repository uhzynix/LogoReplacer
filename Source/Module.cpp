#include "Engine.h"
#include "Redirect.h"
#include "Wordmarks.h"

namespace
{
    UINT_PTR Timer = 0;
    bool Updating = false;
    bool Started = false;

    void Update()
    {
        if (!Engine::IsReady())
            return;

        if (!Started)
        {
            Started = true;
            if (!Redirect::Install())
                OutputDebugStringW(L"[LogoReplacer] Redirect unavailable.\n");
        }

        if (!Wordmarks::Update())
        {
            KillTimer(nullptr, Timer);
            OutputDebugStringW(L"[LogoReplacer] Unsupported UI layout.\n");
        }
    }

    void CALLBACK Tick(HWND, UINT, UINT_PTR, DWORD)
    {
        if (Updating)
            return;

        Updating = true;
        __try
        {
            Update();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            KillTimer(nullptr, Timer);
            OutputDebugStringW(L"[LogoReplacer] Stopped UI updates after a runtime error.\n");
        }
        Updating = false;
    }
}

extern "C" __declspec(dllexport) BOOL WINAPI InitializeLogoReplacer(HMODULE GameImage)
{
    if (Timer)
        return TRUE;

    if (!Engine::SelectImage(GameImage ? GameImage : GetModuleHandleW(nullptr)))
        return FALSE;

    HMODULE Module{};
    constexpr DWORD Flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN;
    if (!GetModuleHandleExW(Flags, reinterpret_cast<LPCWSTR>(&InitializeLogoReplacer), &Module))
        return FALSE;

    Timer = SetTimer(nullptr, 0, 50, Tick);
    return Timer != 0;
}
