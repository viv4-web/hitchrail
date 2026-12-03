#include "ScriptHook.h"

#include "Log.h"

#include <vector>

namespace sh {

void (*scriptRegister)(HINSTANCE, ScriptFn) = nullptr;
void (*scriptUnregister)(HINSTANCE) = nullptr;
void (*scriptWait)(DWORD) = nullptr;
void (*nativeInit)(std::uint64_t) = nullptr;
void (*nativePush64)(std::uint64_t) = nullptr;
std::uint64_t* (*nativeCall)() = nullptr;
std::uint64_t* (*getGlobalPtr)(int) = nullptr;

namespace {

HMODULE g_module = nullptr;

struct Export {
    const char* label;
    const char* decorated;    // MSVC x64 mangled name, as exported by ScriptHookRDR2.dll
    const char* undecorated;  // fallback in case a build exports plain names
    FARPROC* slot;
    bool required;
};

// Comma-separated list of every export name, for the log when binding fails.
std::string listExports(HMODULE mod) {
    auto base = reinterpret_cast<const unsigned char*>(mod);
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return "(no DOS header)";
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return "(no NT header)";
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (dir.VirtualAddress == 0) return "(no export table)";
    auto exp = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + dir.VirtualAddress);
    auto names = reinterpret_cast<const DWORD*>(base + exp->AddressOfNames);
    std::string out;
    for (DWORD i = 0; i < exp->NumberOfNames; ++i) {
        if (i) out += ", ";
        out += reinterpret_cast<const char*>(base + names[i]);
    }
    return out;
}

}  // namespace

BindResult bind() {
    BindResult r;

    // Script Hook loads the .asi files itself, so its DLL is already in the process. We do not call
    // LoadLibrary here: bind() runs inside DllMain, under the loader lock.
    g_module = GetModuleHandleW(L"ScriptHookRDR2.dll");
    const char* how = "already loaded";
    if (!g_module) {
        r.detail = "ScriptHookRDR2.dll is not loaded in the game process. Install Script Hook RDR2 next to "
                   "RDR2.exe and start the game with it.";
        return r;
    }

    const Export table[] = {
        {"scriptRegister", "?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z", "scriptRegister",
         reinterpret_cast<FARPROC*>(&scriptRegister), true},
        {"scriptUnregister", "?scriptUnregister@@YAXPEAUHINSTANCE__@@@Z", "scriptUnregister",
         reinterpret_cast<FARPROC*>(&scriptUnregister), false},
        {"scriptWait", "?scriptWait@@YAXK@Z", "scriptWait", reinterpret_cast<FARPROC*>(&scriptWait), true},
        {"nativeInit", "?nativeInit@@YAX_K@Z", "nativeInit", reinterpret_cast<FARPROC*>(&nativeInit), true},
        {"nativePush64", "?nativePush64@@YAX_K@Z", "nativePush64", reinterpret_cast<FARPROC*>(&nativePush64), true},
        {"nativeCall", "?nativeCall@@YAPEA_KXZ", "nativeCall", reinterpret_cast<FARPROC*>(&nativeCall), true},
        {"getGlobalPtr", "?getGlobalPtr@@YAPEA_KH@Z", "getGlobalPtr", reinterpret_cast<FARPROC*>(&getGlobalPtr), true},
    };

    std::string missing, optionalMissing;
    for (const Export& e : table) {
        FARPROC p = GetProcAddress(g_module, e.decorated);
        if (!p) p = GetProcAddress(g_module, e.undecorated);
        *e.slot = p;
        if (!p) (e.required ? missing : optionalMissing) += std::string(e.label) + " ";
    }

    if (!missing.empty()) {
        r.detail = "ScriptHookRDR2.dll (" + std::string(how) + ") is missing required exports: " + missing +
                   "| exports present: " + listExports(g_module);
        scriptRegister = nullptr;
        scriptWait = nullptr;
        nativeInit = nullptr;
        nativePush64 = nullptr;
        nativeCall = nullptr;
        getGlobalPtr = nullptr;
        return r;
    }

    r.ok = true;
    r.detail = std::string("all exports bound (ScriptHookRDR2.dll ") + how + ")";
    if (!optionalMissing.empty()) r.detail += "; optional exports missing: " + optionalMissing;
    return r;
}

std::string hookFileVersion() {
    if (!g_module) return {};
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(g_module, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return {};
    return hr::log::fileVersion(path);
}

}  // namespace sh
