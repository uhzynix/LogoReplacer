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
        Object* StringLibrary = nullptr;
        Object* ConvertName = nullptr;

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
            {L"SlateBrush", L"ScriptStruct", nullptr, Brush},
            {L"Default__KismetStringLibrary", L"KismetStringLibrary", nullptr, StringLibrary},
            {L"Conv_StringToName", L"Function", L"KismetStringLibrary", ConvertName}
        };

        bool Discover(Object* Instance)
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

        bool Prepare()
        {
            if (FieldOffset(ImageClass, L"Brush", 0x88) != BrushOffset ||
                FieldOffset(Brush, L"ResourceObject", 8) != ResourceOffset ||
                FieldOffset(ImportBuffer, L"WorldContextObject", 8) != 0 ||
                FieldOffset(ImportBuffer, L"Buffer", 16) != 8 ||
                FieldOffset(ImportBuffer, L"ReturnValue", 8) != 24 ||
                FieldOffset(SetResource, L"ResourceObject", 8) != 0 ||
                FieldOffset(ConvertName, L"InString", 16) != 0 ||
                FieldOffset(ConvertName, L"ReturnValue", 8) != 16)
                return false;

            for (auto& Entry : Logos)
            {
                wchar_t Text[64]{};
                wcscpy_s(Text, Entry.TextureName);
                const auto Length = static_cast<int32_t>(std::wcslen(Text) + 1);
                struct
                {
                    String Input;
                    Name Result;
                } Parameters{{Text, Length, Length}, {}};

                Invoke(StringLibrary, ConvertName, &Parameters);
                if (!Parameters.Result.Index)
                    return false;
                Entry.Identifier = Parameters.Result;
            }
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
            return Entry.Texture;
        }

        void Replace(Object* Image)
        {
            constexpr int32_t ExcludedFlags = 0x10 | 0x20 | 0x400 | 0x1000 | 0x8000 | 0x10000;
            if (!Image || (Image->Flags & ExcludedFlags) || !IsA(Image, ImageClass))
                return;

            auto Resource = *reinterpret_cast<Object**>(reinterpret_cast<uint8_t*>(Image) + BrushOffset + ResourceOffset);
            if (!Resource || !Resource->Outer)
                return;

            for (auto& Entry : Logos)
            {
                if (Resource->ObjectName == Entry.Identifier && IsA(Resource, TextureClass) &&
                    NameIs(Resource->Outer->ObjectName, Entry.Package))
                {
                    if (auto Texture = Import(Entry, Image))
                        Invoke(Image, SetResource, &Texture);
                    return;
                }
            }
        }
    }

    bool Update()
    {
        static int32_t Cursor = 0;
        static bool Ready = false;
        const auto Count = ObjectCount();
        if (Cursor >= Count)
            Cursor = 0;

        const auto End = std::min(Count, Cursor + (Ready ? 16384 : 4096));
        while (Cursor < End)
        {
            auto Instance = ObjectAt(Cursor++);
            if (Ready)
                Replace(Instance);
            else if (Discover(Instance))
            {
                Ready = Prepare();
                Cursor = 0;
                return Ready;
            }
        }
        return true;
    }
}
