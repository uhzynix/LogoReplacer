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
        constexpr uintptr_t GetUrl      = 0x01FA1D20;
        constexpr uintptr_t SetUrl      = 0x04397350;
        constexpr uintptr_t ProcessRequest = 0x043949F0;
        constexpr size_t    ProcessIndex   = 21;

        struct RequestUrl
        {
            Engine::String Value{};

            ~RequestUrl()
            {
                Engine::Free(Value.Data);
            }
        };

        bool ReadUrl(void* Request, std::wstring& OutUrl)
        {
            RequestUrl Raw;
            Engine::At<Engine::String*(*)(void*, Engine::String*)>(GetUrl)(Request, &Raw.Value);
            const auto& Value = Raw.Value;
            if (!Value.Data || Value.Count <= 1 || Value.Count > Value.Capacity || Value.Count > 16385 ||
                Value.Data[Value.Count - 1] != 0)
                return false;

            OutUrl.assign(Value.Data, static_cast<size_t>(Value.Count - 1));
            return true;
        }

        DWORD WINAPI RunLateInits(void*)
        {
            for (auto& Callback : LateInitCallbacks)
                Callback();
            return 0;
        }

        void FireLateInitsOnce()
        {
            static std::atomic<bool> Fired = false;
            if (Fired.exchange(true))
                return;

            if (auto Thread = CreateThread(nullptr, 0, RunLateInits, nullptr, 0, nullptr))
                CloseHandle(Thread);
        }

        void Rewrite(void* Request)
        {
            std::wstring OriginalUrl;
            if (!ReadUrl(Request, OriginalUrl))
                return;

            bool IsAuth = false;
            auto Target = Resolve(OriginalUrl, IsAuth);

            if (IsAuth)
            {
                Diagnostics::Record("Authentication request detected; firing late-init callbacks");
                FireLateInitsOnce();
            }

            if (Target.empty())
                return;

            const auto Length = static_cast<int32_t>(Target.size() + 1);
            Engine::String Replacement{Target.data(), Length, Length};
            Engine::At<void(*)(void*, const Engine::String*)>(SetUrl)(Request, &Replacement);
        }

        bool Process(void* Request)
        {
            static thread_local bool Rewriting = false;
            static std::atomic<bool> Enabled = true;
            static std::atomic<unsigned> Samples = 0;
            const auto Forward = Engine::At<bool(*)(void*)>(ProcessRequest);
            if (!Enabled || Rewriting)
                return Forward(Request);

            const bool Trace = Samples.load(std::memory_order_relaxed) < 64 &&
                Samples.fetch_add(1, std::memory_order_relaxed) < 64;
            if (Trace)
                Diagnostics::Record("Checking request");
            Rewriting = true;
            try
            {
                Rewrite(Request);
            }
            catch (...)
            {
                Enabled = false;
                Diagnostics::Record("Content redirect disabled after a URL error");
            }
            Rewriting = false;
            if (Trace)
                Diagnostics::Record("Handing request to engine");
            const bool Result = Forward(Request);
            if (Trace)
                Diagnostics::Record(Result ? "Engine accepted request" : "Engine declined request");
            return Result;
        }
    }

    bool Install()
    {
        auto Table    = Engine::At<void**>(RequestTable);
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
