#pragma once
// Runtime binding to ScriptHookRDR2.dll. We never link against the Script Hook SDK;
// we look the exports up by their decorated names with GetProcAddress.
// The decorated names other than scriptRegister, scriptWait and nativeInit are derived from MSVC x64
// mangling and are not yet confirmed against a real ScriptHookRDR2.dll.

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

namespace sh {

using ScriptFn = void (*)();

// Bound by sh::bind(). All null until binding succeeds.
extern void (*scriptRegister)(HINSTANCE, ScriptFn);
extern void (*scriptUnregister)(HINSTANCE);  // optional
extern void (*scriptWait)(DWORD);
extern void (*nativeInit)(std::uint64_t);
extern void (*nativePush64)(std::uint64_t);
extern std::uint64_t* (*nativeCall)();
extern std::uint64_t* (*getGlobalPtr)(int);

struct BindResult {
    bool ok = false;
    std::string detail;  // human-readable, goes to Hitchrail.log
};

// Find the already loaded ScriptHookRDR2.dll and bind every export. Safe to call from DllMain.
BindResult bind();

// File version of the loaded ScriptHookRDR2.dll ("" if unavailable). Not safe under the loader lock.
std::string hookFileVersion();

// Argument and result marshalling used by the generated natives (src/natives/natives.h).
template <class T>
inline std::uint64_t arg(T value) {
    static_assert(sizeof(T) <= sizeof(std::uint64_t), "native arguments are at most 8 bytes");
    std::uint64_t slot = 0;
    std::memcpy(&slot, &value, sizeof(T));
    return slot;
}

template <class R>
inline R ret(std::uint64_t* slots) {
    R value;
    std::memcpy(&value, slots, sizeof(R));
    return value;
}

}  // namespace sh
