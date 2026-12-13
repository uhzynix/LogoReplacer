#include "Engine.h"
#include "Redirect.h"
#include "Wordmarks.h"

#include <atomic>
#include <cwchar>

namespace
{
    std::atomic<bool> Initialized = false;
    bool Updating = false;
    bool Started = false;

    bool Update()
    {
        if (!Engine::IsReady())
            return true;

        if (!Started)
        {
            Started = true;
            if (!Redirect::Install())
                OutputDebugStringW(L"[LogoReplacer] Redirect unavailable.\n");
        }

        if (!Wordmarks::Update())
        {
            OutputDebugStringW(L"[LogoReplacer] Unsupported UI layout.\n");
            return false;
        }
        return true;
    }

    void CALLBACK Tick(HWND Window, UINT, UINT_PTR Timer, DWORD)
    {
        if (Updating)
            return;

        Updating = true;
        __try
        {
            if (!Update())
                KillTimer(Window, Timer);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            KillTimer(Window, Timer);
            OutputDebugStringW(L"[LogoReplacer] Stopped UI updates after a runtime error.\n");
        }
        Updating = false;
    }

    bool PinModule()
    {
        HMODULE Module{};
        constexpr DWORD Flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN;
        return GetModuleHandleExW(Flags, reinterpret_cast<LPCWSTR>(&Tick), &Module) != FALSE;
    }

    BOOL CALLBACK FindGameWindow(HWND Window, LPARAM Context)
    {
        DWORD Process = 0;
        GetWindowThreadProcessId(Window, &Process);
        if (Process != GetCurrentProcessId() || GetWindow(Window, GW_OWNER))
            return TRUE;

        wchar_t ClassName[128]{};
        if (!GetClassNameW(Window, ClassName, 128) || std::wcscmp(ClassName, L"UnrealWindow") != 0)
            return TRUE;

        *reinterpret_cast<HWND*>(Context) = Window;
        return FALSE;
    }

    DWORD WINAPI StartWindowTimer(void*)
    {
        const auto Deadline = GetTickCount64() + 180000;
        while (GetTickCount64() < Deadline)
        {
            HWND Window{};
            EnumWindows(FindGameWindow, reinterpret_cast<LPARAM>(&Window));
            if (Window && SetTimer(Window, reinterpret_cast<UINT_PTR>(&Tick), 50, Tick))
            {
                OutputDebugStringW(L"[LogoReplacer] Game window timer started.\n");
                return 0;
            }
            Sleep(100);
        }
        OutputDebugStringW(L"[LogoReplacer] Game window unavailable.\n");
        Initialized = false;
        return 1;
    }
}

extern "C" __declspec(dllexport) BOOL WINAPI InitializeLogoReplacer(HMODULE GameImage)
{
    if (Initialized.exchange(true))
        return TRUE;

    if (Engine::SelectImage(GameImage ? GameImage : GetModuleHandleW(nullptr)) &&
        PinModule() && SetTimer(nullptr, 0, 50, Tick))
        return TRUE;

    Initialized = false;
    return FALSE;
}

BOOL WINAPI DllMain(HMODULE, DWORD Reason, LPVOID)
{
    if (Reason != DLL_PROCESS_ATTACH || !Engine::SelectImage(GetModuleHandleW(nullptr)))
        return TRUE;

    if (!PinModule())
        return FALSE;

    Initialized = true;
    auto Worker = CreateThread(nullptr, 0, StartWindowTimer, nullptr, 0, nullptr);
    if (!Worker)
    {
        Initialized = false;
        return TRUE;
    }
    CloseHandle(Worker);
    return TRUE;
}
