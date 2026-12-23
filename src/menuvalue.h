// Values in a menu's script (the game's menus are Flash files), and reading them.
#pragma once
#include "find.h"

struct MenuValue {  // GFxValue
    void* iface;
    uint32_t type, pad;
    union { double number; bool boolean; void* object; };
};
static_assert(sizeof(MenuValue) == 24, "layout used by the game");
enum : uint32_t { kTypeMask = 0x8F, kBoolean = 2, kNumber = 3, kString = 4, kObject = 6, kArray = 7, kDisplayObject = 8, kManaged = 0x40 };

// The game's own functions, set by the features that use them.
inline bool(__fastcall* g_getMember)(void* iface, void* object, const char* name, MenuValue* out, bool isDisplayObject) = nullptr;
inline void(__fastcall* g_release)(void* iface, MenuValue* value, void* object) = nullptr;

inline bool(__fastcall* g_callObject)(void* iface, void* object, MenuValue* result, const char* name, const MenuValue* args, size_t count, bool isDisplayObject) = nullptr;

inline uint8_t* FindCallObject(uint8_t* base) {
    return FindCode(base,
        "40 53 41 54 41 56 41 57 48 81 EC A8 00 00 00 80 BC 24 00 01 00 00 00 49 8B D9 4D 8B E0 4C 8B FA 4C 8B F1 74 2D 48 "
        "8B 11 49 8B CF E8 ?? ?? ?? ?? 48 85 C0 74 0C 4C 8D B8 98 00 00 00 4D 85 FF 75 11 32 C0 48 81 C4 A8 00 00 00 41 5F");
}

inline uint8_t* FindGetMember(uint8_t* base) {
    return FindCode(base,
        "48 89 5C 24 18 56 57 41 56 48 83 EC 40 80 BC 24 80 00 00 00 00 49 8B D9 49 8B F8 48 8B F2 4C 8B F1 74 48 48 8B 11 "
        "48 8B CE E8 ?? ?? ?? ?? 48 85 C0 74 0C 48 8D B0 98 00 00 00 48 85 F6 75 2C 48 85 DB 74 17 8B 43 08 C1 E8 06 A8 01 "
        "74 08 48 8B CB E8 ?? ?? ?? ?? 33 FF 89 7B 08");
}

inline uint8_t* FindRelease(uint8_t* base) {
    return FindCode(base,
        "40 53 48 83 EC 20 8B 42 08 49 8B D8 25 8F 00 00 00 83 F8 04 74 6B 83 F8 05 74 58 76 78 83 F8 07 76 2C 83 F8 08 75 "
        "6E 41 FF 08");
}

class ScriptValue {  // releases what it holds
public:
    ScriptValue() : v_{} {}
    ScriptValue(const MenuValue& of, const char* member) : v_{} {
        const uint32_t type = of.type & kTypeMask;
        if (of.iface && (type == kObject || type == kDisplayObject))
            g_getMember(of.iface, of.object, member, &v_, type == kDisplayObject);
    }
    ~ScriptValue() { if (v_.type & kManaged) g_release(v_.iface, &v_, v_.object); }
    ScriptValue(const ScriptValue&) = delete;
    ScriptValue& operator=(const ScriptValue&) = delete;
    void Swap(ScriptValue& other) { std::swap(v_, other.v_); }
    MenuValue* out() { return &v_; }
    const MenuValue& value() const { return v_; }
    bool is(uint32_t type) const { return (v_.type & kTypeMask) == type; }
    double number() const { return is(kNumber) ? v_.number : 0; }
    bool boolean() const { return is(kBoolean) && v_.boolean; }
private:
    MenuValue v_;
};
