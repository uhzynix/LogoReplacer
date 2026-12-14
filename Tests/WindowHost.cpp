#include <Windows.h>
#include <cassert>
#include <cstdio>

int main()
{
    WNDCLASSW Class{};
    Class.lpfnWndProc = DefWindowProcW;
    Class.hInstance = GetModuleHandleW(nullptr);
    Class.lpszClassName = L"UnrealWindow";
    assert(RegisterClassW(&Class));

    auto Module = LoadLibraryW(L"Build\\TestRuntime.dll");
    assert(Module);
    auto Check = reinterpret_cast<BOOL(WINAPI*)(DWORD)>(GetProcAddress(Module, "CheckWordmarks"));
    assert(Check);

    Sleep(200);
    assert(!Check(GetCurrentThreadId()));
    auto Window = CreateWindowW(Class.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1,
        nullptr, nullptr, Class.hInstance, nullptr);
    assert(Window);

    const auto Deadline = GetTickCount64() + 5000;
    while (!Check(GetCurrentThreadId()) && GetTickCount64() < Deadline)
    {
        MSG Message{};
        while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
            DispatchMessageW(&Message);
        Sleep(5);
    }
    assert(Check(GetCurrentThreadId()));
    const auto SettleUntil = GetTickCount64() + 300;
    while (GetTickCount64() < SettleUntil)
    {
        MSG Message{};
        while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
            DispatchMessageW(&Message);
        Sleep(5);
    }
    assert(Check(GetCurrentThreadId()));
    DestroyWindow(Window);
    std::puts("Automatic startup and both wordmark replacements passed.");
}
