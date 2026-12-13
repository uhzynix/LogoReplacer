#pragma once

#include <Windows.h>
#include <cstdint>

namespace Engine
{
    struct Name
    {
        int32_t Index;
        int32_t Number;

        bool operator==(const Name&) const = default;
    };

    struct String
    {
        wchar_t* Data;
        int32_t Count;
        int32_t Capacity;
    };

    struct Object
    {
        void** VTable;
        int32_t Flags;
        int32_t InternalIndex;
        Object* Class;
        Name ObjectName;
        Object* Outer;
    };

    static_assert(sizeof(Object) == 0x28);
    static_assert(sizeof(String) == 0x10);

    inline uintptr_t Base = 0;

    template<typename Type>
    Type At(uintptr_t Offset)
    {
        return reinterpret_cast<Type>(Base + Offset);
    }

    bool SelectImage(HMODULE Image);
    bool IsReady();
    int32_t ObjectCount();
    Object* ObjectAt(int32_t Index);
    bool IsA(Object* Instance, Object* Class);
    String ReadName(Name Value);
    bool NameIs(Name Value, const wchar_t* Text);
    int32_t FieldOffset(Object* Type, const wchar_t* FieldName, int32_t Size);
    void Invoke(Object* Instance, Object* Function, void* Parameters);
    void KeepAlive(Object* Instance);
    void Free(void* Data);
}
