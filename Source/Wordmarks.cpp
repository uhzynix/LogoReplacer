#include "Wordmarks.h"
#include "Engine.h"
#include "GameWordmarkImages.h"

#include <algorithm>
#include <cwchar>

namespace Wordmarks
{
    using namespace Engine;

    namespace
    {
        struct Logo
        {
            const wchar_t* TextureName;
            const wchar_t* Package;
            const void* Data;
            int32_t Size;
            Name Identifier{};
            Object* Texture = nullptr;
            ULONGLONG RetryAt = 0;
        };

        Logo Logos[] = {
            {L"T-Logo-Wordmark-1024x256", L"/Game/UI/Foundation/Textures/Logo/T-Logo-Wordmark-1024x256",
                GameWordmarkImages::Wordmark256, sizeof(GameWordmarkImages::Wordmark256)},
            {L"T-Logo-Wordmark-1024x512", L"/Game/UI/Foundation/Textures/Logo/T-Logo-Wordmark-1024x512",
                GameWordmarkImages::Wordmark512, sizeof(GameWordmarkImages::Wordmark512)}
        };

        Object* ImageClass = nullptr;
        Object* TextureClass = nullptr;
        Object* RenderingLibrary = nullptr;
        Object* ImportBuffer = nullptr;
        Object* SetResource = nullptr;
        Object* Brush = nullptr;

        struct Symbol
        {
            const wchar_t* Text;
            const wchar_t* ClassName;
            const wchar_t* Owner;
            Object*& Target;
        };

        Symbol Symbols[] = {
            {L"Image", L"Class", nullptr, ImageClass},
            {L"Texture2D", L"Class", nullptr, TextureClass},
            {L"Default__KismetRenderingLibrary", L"KismetRenderingLibrary", nullptr, RenderingLibrary},
            {L"ImportBufferAsTexture2D", L"Function", L"KismetRenderingLibrary", ImportBuffer},
            {L"SetBrushResourceObject", L"Function", L"Image", SetResource},
            {L"SlateBrush", L"ScriptStruct", nullptr, Brush}
        };

        bool FindSymbols(Object* Instance)
        {
            if (!Instance || !Instance->Class)
                return false;

            auto Text = ReadName(Instance->ObjectName);
            if (!Text.Data)
                return false;

            for (auto& Entry : Symbols)
            {
                if (Entry.Target || std::wcscmp(Text.Data, Entry.Text) != 0 ||
                    !NameIs(Instance->Class->ObjectName, Entry.ClassName))
                    continue;

                if (!Entry.Owner || (Instance->Outer && NameIs(Instance->Outer->ObjectName, Entry.Owner)))
                    Entry.Target = Instance;
            }
            Free(Text.Data);
            return std::ranges::all_of(Symbols, [](const Symbol& Entry) { return Entry.Target != nullptr; });
        }

        constexpr int32_t BrushOffset = 0x108;
        constexpr int32_t ResourceOffset = 0x48;

        bool CheckLayout()
        {
            if (FieldOffset(ImageClass, L"Brush", 0x88) != BrushOffset ||
                FieldOffset(Brush, L"ResourceObject", 8) != ResourceOffset ||
                FieldOffset(ImportBuffer, L"WorldContextObject", 8) != 0 ||
                FieldOffset(ImportBuffer, L"Buffer", 16) != 8 ||
                FieldOffset(ImportBuffer, L"ReturnValue", 8) != 24 ||
                FieldOffset(SetResource, L"ResourceObject", 8) != 0)
                return false;

            OutputDebugStringW(L"[LogoReplacer] UI ready.\n");
            return true;
        }

        Object* Import(Logo& Entry, Object* Image)
        {
            if (Entry.Texture)
                return Entry.Texture;

            const auto Now = GetTickCount64();
            if (Now < Entry.RetryAt)
                return nullptr;
            Entry.RetryAt = Now + 1000;

            struct
            {
                Object* Context;
                const void* Data;
                int32_t Count;
                int32_t Capacity;
                Object* Result;
            } Parameters{Image, Entry.Data, Entry.Size, Entry.Size, nullptr};

            static_assert(sizeof(Parameters) == 32);
            Invoke(RenderingLibrary, ImportBuffer, &Parameters);
            if (IsA(Parameters.Result, TextureClass))
            {
                KeepAlive(Parameters.Result);
                Entry.Texture = Parameters.Result;
            }
            else
                OutputDebugStringW(L"[LogoReplacer] Texture import failed.\n");
            return Entry.Texture;
        }

        bool Replace(Object* Image)
        {
            constexpr int32_t ExcludedFlags = 0x10 | 0x20 | 0x400 | 0x1000 | 0x8000 | 0x10000;
            if (!Image || (Image->Flags & ExcludedFlags) || !IsA(Image, ImageClass))
                return false;

            auto& Resource = *reinterpret_cast<Object**>(reinterpret_cast<uint8_t*>(Image) + BrushOffset + ResourceOffset);
            if (!Resource || (Resource->Flags & ExcludedFlags) || !Resource->Outer || !IsA(Resource, TextureClass))
                return false;

            for (auto& Entry : Logos)
            {
                if (!Entry.Identifier.Index && NameIs(Resource->ObjectName, Entry.TextureName))
                    Entry.Identifier = Resource->ObjectName;

                if (Entry.Identifier.Index && Resource->ObjectName == Entry.Identifier &&
                    NameIs(Resource->Outer->ObjectName, Entry.Package))
                {
                    if (auto Texture = Import(Entry, Image))
                    {
                        Invoke(Image, SetResource, &Texture);
                        return Resource == Texture;
                    }
                    return false;
                }
            }
            return false;
        }
    }

    Status Update()
    {
        static int32_t NextIndex = 0;
        static int32_t PassEnd = 0;
        static bool AnyReplaced = false;
        static bool SymbolsFound = false;
        const auto Count = ObjectCount();
        if (NextIndex == 0)
            PassEnd = Count;
        PassEnd = std::min(PassEnd, Count);

        const auto End = std::min(PassEnd, NextIndex + 65536);
        while (NextIndex < End)
        {
            auto Instance = ObjectAt(NextIndex++);
            if (SymbolsFound)
                AnyReplaced |= Replace(Instance);
            else if (FindSymbols(Instance))
            {
                SymbolsFound = CheckLayout();
                NextIndex = 0;
                return SymbolsFound ? Status::Searching : Status::Unsupported;
            }
        }
        if (NextIndex >= PassEnd)
        {
            if (AnyReplaced)
                return Status::Complete;
            NextIndex = 0;
        }
        return Status::Searching;
    }
}
