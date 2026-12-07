#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace game {
static_assert(sizeof(void*) == 4);

template<std::uintptr_t Address, class Result, class... Args>
Result Call(Args... args)
{
    return reinterpret_cast<Result (__cdecl*)(Args...)>(Address)(args...);
}

template<std::uintptr_t Address, class Result, class Self, class... Args>
Result Method(Self* self, Args... args)
{
    return reinterpret_cast<Result (__thiscall*)(Self*, Args...)>(Address)(self, args...);
}

template<class T, class Object>
T Field(const Object* object, std::size_t offset)
{
    return *reinterpret_cast<const T*>(reinterpret_cast<const std::byte*>(object) + offset);
}

struct DialogMenu;
struct MenuTopic;
struct Tile;
struct TileValue;

struct TileAction {
    std::uintptr_t vtable;
    unsigned operation;
    const TileAction* next;
};

struct TileRefAction {
    TileAction action;
    const TileValue* source;
};
static_assert(sizeof(TileAction) == 0x0C && offsetof(TileRefAction, source) == 0x0C);

struct TileValue {
    int trait;
    Tile* owner;
    float number;
    const char* string;
    const TileAction* actions;
};
static_assert(sizeof(TileValue) == 0x14);

struct ListNode {
    void* item;
    ListNode* next;
};
static_assert(sizeof(ListNode) == 8);

enum Trait {
    x = 4001, alpha = 4009, red = 4018, green = 4019,
    blue = 4020, height = 4016, width = 4017, wrapWidth = 4026,
    filename = 4044, systemColor = 4084, brightness = 4085
};

constexpr int copy = 2000;
constexpr int add = 2001;
constexpr int subtract = 2002;
constexpr std::uintptr_t refActionVtable = 0x1094C44;

enum class WrapLayout { unsupported, followsX, independent };

inline WrapLayout DialogueWrapLayout(const TileValue& labelX, const TileValue& wrap,
                                     const TileValue* rowWidth, float iconAdvance, bool mux)
{
    if (!std::isfinite(labelX.number) || !std::isfinite(wrap.number) ||
        wrap.number <= iconAdvance + 48.0f)
        return WrapLayout::unsupported;
    if (mux)
        return WrapLayout::followsX;

    // VUI+ and VUIE subtract ListItemText.x in their existing wrapwidth expression.
    for (const auto* action = wrap.actions; action; action = action->next) {
        if (action->operation == subtract && action->vtable == refActionVtable &&
            reinterpret_cast<const TileRefAction*>(action)->source == &labelX)
            return WrapLayout::followsX;
    }
    // The stock template uses x=25 and wrapwidth=parent.width-40.
    if (rowWidth && labelX.number == 25.0f &&
        std::abs(wrap.number - (rowWidth->number - 40.0f)) <= 0.01f)
        return WrapLayout::independent;
    return WrapLayout::unsupported;
}

inline const char* OriginPlugin(std::uint32_t formId)
{
    const auto* handler = *reinterpret_cast<void* const*>(0x11C3F2C);
    const auto* file = handler ? Method<0x465010, const void*>(handler, formId >> 24) : nullptr;
    // TESFile::cFilename is the plugin's basename.
    return file ? static_cast<const char*>(file) + 0x20 : "";
}

inline Tile* Child(Tile* tile, const char* name)
{
    return Method<0xA03DA0, Tile*>(tile, name);
}

inline TileValue* Value(Tile* tile, int trait)
{
    return Method<0xA00E90, TileValue*>(tile, trait);
}

inline void Set(Tile* tile, int trait, float value)
{
    Method<0xA012D0, void>(tile, trait, value, true);
}

inline void Set(Tile* tile, int trait, const char* value)
{
    Method<0xA01350, void>(tile, trait, value, true);
}

inline void React(Tile* tile, int dest, Tile* source, int trait)
{
    if (auto* value = Value(source, trait)) {
        auto* output = Method<0xA01000, TileValue*>(tile, dest);
        if (output && output != value) {
            Method<0xA09130, void>(output, copy, source, trait);
            Method<0xA09410, void>(output, false);
        }
    }
}

inline void Adjust(Tile* tile, TileValue* value, int operation, float delta)
{
    if (value->actions) {
        Method<0xA09080, void>(value, operation, delta);
        Method<0xA09410, void>(value, false);
    } else {
        Set(tile, value->trait, value->number + (operation == add ? delta : -delta));
    }
}

// A row's dependencies and image properties participate in the normal Tile update.
struct TileLock {
    TileLock() { Call<0xA044F0, void>(); }
    ~TileLock() { Call<0xA04500, void>(); }
};
}
