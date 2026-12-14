#include "../Source/Engine.h"
#include "../Source/GameWordmarkImages.h"
#include "../Source/Redirect.h"

#include <cassert>
#include <cwchar>
#include <iterator>

namespace
{
    using namespace Engine;

    struct Widget
    {
        Object Instance{};
        unsigned char Padding[0x150 - sizeof(Object)]{};
        Object* Resource{};
    };

    static_assert(offsetof(Widget, Resource) == 0x150);

    const wchar_t* Names[] = {
        L"None", L"Class", L"Function", L"ScriptStruct", L"KismetRenderingLibrary",
        L"Image", L"Texture2D", L"Default__KismetRenderingLibrary", L"ImportBufferAsTexture2D",
        L"SetBrushResourceObject", L"SlateBrush",
        L"T-Logo-Wordmark-1024x256", L"T-Logo-Wordmark-1024x512",
        L"/Game/UI/Foundation/Textures/Logo/T-Logo-Wordmark-1024x256",
        L"/Game/UI/Foundation/Textures/Logo/T-Logo-Wordmark-1024x512"
    };

    Object Objects[std::size(Names)]{};
    Widget Images[3]{};
    Object Imported[2]{};
    DWORD ThreadId = 0;
    int Imports = 0;
    int Installations = 0;
    int Passes = 0;
}

namespace Redirect
{
    bool Install()
    {
        ++Installations;
        return true;
    }
}

namespace Engine
{
    bool SelectImage(HMODULE Image)
    {
        return Image == GetModuleHandleW(nullptr);
    }

    bool IsReady()
    {
        if (ThreadId)
            return true;

        ThreadId = GetCurrentThreadId();
        for (int Index = 0; Index < std::ssize(Names); ++Index)
            Objects[Index].ObjectName.Index = Index;

        Objects[5].Class = Objects[6].Class = &Objects[1];
        Objects[7].Class = &Objects[4];
        Objects[8].Class = Objects[9].Class = &Objects[2];
        Objects[8].Outer = &Objects[4];
        Objects[9].Outer = &Objects[5];
        Objects[10].Class = &Objects[3];

        for (int Index = 0; Index < 2; ++Index)
        {
            Objects[11 + Index].Class = &Objects[6];
            Objects[11 + Index].Outer = &Objects[13 + Index];
            Images[Index].Instance.Class = &Objects[5];
            Images[Index].Resource = &Objects[11 + Index];
            Imported[Index].Class = &Objects[6];
        }
        Images[2] = Images[0];
        Images[2].Instance.Flags = 0x10;
        return true;
    }

    int32_t ObjectCount()
    {
        ++Passes;
        return 16386;
    }

    Object* ObjectAt(int32_t Index)
    {
        if (Index < 6)
            return &Objects[Index + 5];
        if (Index == 6)
            return &Images[0].Instance;
        if (Index >= 16384)
            return &Images[Index - 16383].Instance;
        return nullptr;
    }

    String ReadName(Name Value)
    {
        return {const_cast<wchar_t*>(Names[Value.Index]), 0, 0};
    }

    void Free(void*) {}
    void KeepAlive(Object*) {}

    bool NameIs(Name Value, const wchar_t* Text)
    {
        return std::wcscmp(Names[Value.Index], Text) == 0;
    }

    bool IsA(Object* Instance, Object* Class)
    {
        return Instance && Instance->Class == Class;
    }

    int32_t FieldOffset(Object* Type, const wchar_t* Field, int32_t)
    {
        if (Type == &Objects[5]) return 0x108;
        if (Type == &Objects[10]) return 0x48;
        if (std::wcscmp(Field, L"Buffer") == 0) return 8;
        if (std::wcscmp(Field, L"ReturnValue") == 0) return 24;
        return 0;
    }

    void Invoke(Object* Instance, Object* Function, void* Parameters)
    {
        assert(ThreadId == GetCurrentThreadId());
        if (Function == &Objects[8])
        {
            struct ImportCall
            {
                Object* Context;
                const void* Data;
                int32_t Count;
                int32_t Capacity;
                Object* Result;
            };
            auto& Call = *static_cast<ImportCall*>(Parameters);
            const int Index = Call.Context == &Images[0].Instance ? 0 : 1;
            assert(Call.Context == &Images[Index].Instance);
            assert(Call.Data == (Index ? GameWordmarkImages::Wordmark512 : GameWordmarkImages::Wordmark256));
            assert(Call.Count == (Index ? sizeof(GameWordmarkImages::Wordmark512) : sizeof(GameWordmarkImages::Wordmark256)));
            Call.Result = &Imported[Index];
            ++Imports;
            return;
        }

        assert(Function == &Objects[9]);
        reinterpret_cast<Widget*>(Instance)->Resource = *static_cast<Object**>(Parameters);
    }
}

extern "C" __declspec(dllexport) BOOL WINAPI CheckWordmarks(DWORD Owner)
{
    return Owner == ThreadId && Installations == 1 && Imports == 2 && Passes == 3 &&
        Images[0].Resource == &Imported[0] && Images[1].Resource == &Imported[1] &&
        Images[2].Resource == &Objects[11];
}
