#include "Diagnostics.h"
#include "Engine.h"
#include "Redirect.h"
#include "Wordmarks.h"

#include <atomic>
#include <cwchar>

namespace
{
    std::atomic<bool> Initialized = false;
    bool Updating = false;
    bool Stopped = false;
    bool Started = false;

    bool Update()
    {
        if (!Engine::IsReady())
            return true;

        if (!Started)
        {
            Started = true;
            Diagnostics::Record(Redirect::Install() ? "Content redirect active" : "Content redirect unavailable");
        }

        static const auto Deadline = GetTickCount64() + 120000;
        if (GetTickCount64() >= Deadline)
            return false;

        const auto Result = Wordmarks::Update();
        if (Result == Wordmarks::Status::Searching)
            return true;

        Diagnostics::Record(Result == Wordmarks::Status::Complete
            ? "Wordmarks replaced. UI scan stopped" : "Unsupported UI layout");
        return false;
    }

    void CALLBACK Tick(HWND Window, UINT, UINT_PTR Timer, DWORD)
    {
        if (Updating || Stopped)
            return;

        Updating = true;
        __try
        {
            Stopped = !Update();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Stopped = true;
            Diagnostics::Record("UI updates stopped after a runtime error");
        }
        if (Stopped)
            KillTimer(Window, Timer);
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
            if (Window && SetTimer(Window, reinterpret_cast<UINT_PTR>(&Tick), 16, Tick))
            {
                Diagnostics::Record("Game window timer started");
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
