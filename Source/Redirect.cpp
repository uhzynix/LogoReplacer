#include "Redirect.h"
#include "Engine.h"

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

        struct RequestUrl
        {
            Engine::String Value{};

            ~RequestUrl()
            {
                Engine::Free(Value.Data);
            }
        };

        void Rewrite(void* Request)
        {
            RequestUrl Original;
            Engine::At<Engine::String*(*)(void*, Engine::String*)>(GetUrl)(Request, &Original.Value);
            const auto& Value = Original.Value;
            if (!Value.Data || Value.Count <= 1 || Value.Count > Value.Capacity || Value.Count > 16385 ||
                Value.Data[Value.Count - 1] != 0)
                return;

            auto Target = Resolve({Value.Data, static_cast<size_t>(Value.Count - 1)});
            if (Target.empty())
                return;

            const auto Length = static_cast<int32_t>(Target.size() + 1);
            Engine::String Replacement{Target.data(), Length, Length};
            Engine::At<void(*)(void*, const Engine::String*)>(SetUrl)(Request, &Replacement);
        }

        bool Process(void* Request)
        {
            try
            {
                Rewrite(Request);
            }
            catch (...)
            {
                OutputDebugStringW(L"[LogoReplacer] URL rewrite failed.\n");
            }
            return Engine::At<bool(*)(void*)>(ProcessRequest)(Request);
        }
    }

    bool Install()
    {
        auto Table = Engine::At<void**>(RequestTable);
        auto Original = Engine::At<void*>(ProcessRequest);
        if (Table[0] != Engine::At<void*>(GetUrl) || Table[10] != Engine::At<void*>(SetUrl) ||
            Table[ProcessIndex] != Original || std::memcmp(Original, "\x4C\x8B\xDC\x55\x41\x54", 6) != 0)
            return false;

        auto Slot = Table + ProcessIndex;
        DWORD Protection{};
        if (!VirtualProtect(Slot, sizeof(void*), PAGE_READWRITE, &Protection))
            return false;

        auto Previous = InterlockedCompareExchangePointer(Slot, reinterpret_cast<void*>(&Process), Original);
        DWORD Ignored{};
        if (!VirtualProtect(Slot, sizeof(void*), Protection, &Ignored))
            OutputDebugStringW(L"[LogoReplacer] Could not restore request table protection.\n");
        return Previous == Original;
    }
}
