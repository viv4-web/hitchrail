#pragma once
// Script Hook RDR2 imports. There is no Script Hook SDK in this repo: the seven exports are declared
// here with their MSVC-decorated names (asm labels), and CMake generates an import library for them
// from src/scripthook/ScriptHookRDR2.def with dlltool. Because the ASI links against that library,
// Windows loads ScriptHookRDR2.dll before Hitchrail.asi and resolves the names at load time.
// (x64 Windows has a single calling convention, so no attribute is needed.)

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

namespace sh {

using ScriptFn = void (*)();

extern "C" {
void scriptRegister(HINSTANCE module, ScriptFn mainFn) __asm__("\"?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z\"");
void scriptUnregister(HINSTANCE module) __asm__("\"?scriptUnregister@@YAXPEAUHINSTANCE__@@@Z\"");
void scriptWait(DWORD ms) __asm__("\"?scriptWait@@YAXK@Z\"");
void nativeInit(std::uint64_t hash) __asm__("\"?nativeInit@@YAX_K@Z\"");
void nativePush64(std::uint64_t value) __asm__("\"?nativePush64@@YAX_K@Z\"");
std::uint64_t* nativeCall() __asm__("\"?nativeCall@@YAPEA_KXZ\"");
std::uint64_t* getGlobalPtr(int index) __asm__("\"?getGlobalPtr@@YAPEA_KH@Z\"");
}

// Does nothing at runtime, but references all seven imports so they all appear in the import table.
void referenceAllImports();

// Full path of the loaded ScriptHookRDR2.dll ("" if it is not loaded).
std::string hookModulePath();

// File version of that DLL ("" if unavailable). Not for use under the loader lock.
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
