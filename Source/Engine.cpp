#include "Engine.h"

#include <cstring>
#include <cwchar>

namespace Engine
{
    namespace
    {
        constexpr uintptr_t Objects = 0x093E0A40;
        constexpr uintptr_t Allocator = 0x0939A2B0;
        constexpr uintptr_t AppendString = 0x0355E530;
        constexpr uintptr_t ProcessEvent = 0x0376B220;
        constexpr uintptr_t Release = 0x0345DEC0;

        uint8_t* ObjectEntry(int32_t Index)
        {
            auto Chunks = *At<uint8_t***>(Objects);
            auto Chunk = Chunks ? Chunks[Index / 65536] : nullptr;
            return Chunk ? Chunk + (Index % 65536) * 24 : nullptr;
        }
    }

    bool SelectImage(HMODULE Image)
    {
        const auto Address = reinterpret_cast<uintptr_t>(Image);
        const auto Dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(Address);
        if (!Dos || Dos->e_magic != IMAGE_DOS_SIGNATURE || Dos->e_lfanew < 0 || Dos->e_lfanew > 4096)
            return false;

        const auto Headers = reinterpret_cast<const IMAGE_NT_HEADERS64*>(Address + Dos->e_lfanew);
        if (Headers->Signature != IMAGE_NT_SIGNATURE || Headers->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            Headers->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            Headers->FileHeader.TimeDateStamp != 0x5FB692F1 || Headers->OptionalHeader.SizeOfImage != 0x0B263A00)
            return false;

        Base = Address;
        return true;
    }

    bool IsReady()
    {
        return Base && *At<void**>(Allocator) && ObjectCount() > 0 &&
            std::memcmp(At<void*>(AppendString), "\x48\x89\x5C\x24\x18", 5) == 0 &&
            std::memcmp(At<void*>(ProcessEvent), "\x40\x55", 2) == 0 &&
            std::memcmp(At<void*>(Release), "\x48\x85\xC9\x74\x2E", 5) == 0;
    }

    int32_t ObjectCount()
    {
        return *At<int32_t*>(Objects + 0x14);
    }

    Object* ObjectAt(int32_t Index)
    {
        auto Entry = ObjectEntry(Index);
        return Entry ? *reinterpret_cast<Object**>(Entry) : nullptr;
    }

    void KeepAlive(Object* Instance)
    {
        auto Entry = ObjectEntry(Instance->InternalIndex);
        InterlockedOr(reinterpret_cast<volatile LONG*>(Entry + 8), 1L << 30);
    }

    void Free(void* Data)
    {
        if (Data)
            At<void(*)(void*)>(Release)(Data);
    }

    String ReadName(Name Value)
    {
        String Result{};
        At<void(*)(Name*, String*)>(AppendString)(&Value, &Result);
        return Result;
    }

    bool NameIs(Name Value, const wchar_t* Text)
    {
        auto Result = ReadName(Value);
        const bool Matches = Result.Data && std::wcscmp(Result.Data, Text) == 0;
        Free(Result.Data);
        return Matches;
    }

    bool IsA(Object* Instance, Object* Class)
    {
        if (!Instance || !Class)
            return false;

        for (auto Type = Instance->Class; Type; Type = *reinterpret_cast<Object**>(reinterpret_cast<uint8_t*>(Type) + 0x40))
            if (Type == Class)
                return true;

        return false;
    }

    int32_t FieldOffset(Object* Type, const wchar_t* FieldName, int32_t Size)
    {
        auto Field = *reinterpret_cast<uint8_t**>(reinterpret_cast<uint8_t*>(Type) + 0x50);
        while (Field)
        {
            if (*reinterpret_cast<int32_t*>(Field + 0x3C) == Size &&
                NameIs(*reinterpret_cast<Name*>(Field + 0x28), FieldName))
                return *reinterpret_cast<int32_t*>(Field + 0x4C);

            Field = *reinterpret_cast<uint8_t**>(Field + 0x20);
        }
        return -1;
    }

    void Invoke(Object* Instance, Object* Function, void* Parameters)
    {
        using Event = void(*)(Object*, Object*, void*);
        reinterpret_cast<Event>(Instance->VTable[0x43])(Instance, Function, Parameters);
    }
}
