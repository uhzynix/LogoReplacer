#include "Redirect.h"
#include "Diagnostics.h"
#include "Engine.h"

#include <atomic>
#include <cstring>

namespace Redirect
{
    namespace
    {
        constexpr uintptr_t RequestTable = 0x076B6F38;
        constexpr uintptr_t GetUrl = 0x01FA1D20;
        constexpr uintptr_t SetUrl = 0x04397350;
        constexpr uintptr_t ProcessRequest = 0x043949F0;
        constexpr size_t ProcessIndex = 21;

        bool ReadUrl(void* Request, std::wstring& Url)
        {
            Engine::String Raw{};
            Engine::At<Engine::String*(*)(void*, Engine::String*)>(GetUrl)(Request, &Raw);

            const bool IsValid = Raw.Data && Raw.Count > 1 && Raw.Count <= Raw.Capacity &&
                Raw.Count <= 16385 && Raw.Data[Raw.Count - 1] == 0;
            if (IsValid)
                Url.assign(Raw.Data, static_cast<size_t>(Raw.Count - 1));

            Engine::Free(Raw.Data);
            return IsValid;
        }

        void Rewrite(void* Request)
        {
            std::wstring Url;
            if (!ReadUrl(Request, Url))
                return;

            auto Target = Resolve(Url);
            if (Target.empty())
                return;

            const auto Length = static_cast<int32_t>(Target.size() + 1);
            Engine::String Replacement{Target.data(), Length, Length};
            Engine::At<void(*)(void*, const Engine::String*)>(SetUrl)(Request, &Replacement);
        }

        bool Process(void* Request)
        {
            static thread_local bool IsRewriting = false;
            static std::atomic<bool> IsEnabled = true;

            const auto Forward = Engine::At<bool(*)(void*)>(ProcessRequest);
            if (!IsEnabled || IsRewriting)
                return Forward(Request);

            IsRewriting = true;
            try
            {
                Rewrite(Request);
            }
            catch (...)
            {
                IsEnabled = false;
                Diagnostics::Record("Content redirect disabled after a URL error");
            }
            IsRewriting = false;

            return Forward(Request);
        }
    }

    bool Install()
    {
        const auto Table = Engine::At<void**>(RequestTable);
        const auto Original = Engine::At<void*>(ProcessRequest);

        if (Table[0] != Engine::At<void*>(GetUrl) || Table[10] != Engine::At<void*>(SetUrl) ||
            Table[ProcessIndex] != Original || std::memcmp(Original, "\x4C\x8B\xDC\x55\x41\x54", 6) != 0)
            return false;

        const auto Slot = Table + ProcessIndex;
        DWORD Protection{};
        if (!VirtualProtect(Slot, sizeof(void*), PAGE_READWRITE, &Protection))
            return false;

        const auto Previous = InterlockedCompareExchangePointer(Slot, reinterpret_cast<void*>(&Process), Original);

        DWORD Ignored{};
        if (!VirtualProtect(Slot, sizeof(void*), Protection, &Ignored))
            OutputDebugStringW(L"[LogoReplacer] Could not restore request table protection.\n");

        return Previous == Original;
    }
}
