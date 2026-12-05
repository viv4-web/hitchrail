#include "GlobalsDump.h"

#include "Log.h"
#include "ScriptHook.h"
#include "natives/natives.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>

namespace hr::GlobalsDump {

namespace {
constexpr int kPageShift = 18;            // Script Hook pages its globals: index >> 18 selects the page
constexpr int kPageSlots = 1 << kPageShift;
constexpr int kMaxPages = 16;            // 4M slots at most; the game freezes for the length of the dump (a few seconds)
constexpr int kChunk = 512;               // slots (4 KB) checked for readability at a time
}  // namespace

std::string dump(const char* label) {
    CreateDirectoryW((log::gameDir() + L"Hitchrail").c_str(), nullptr);
    // The real-time stamp keeps two dumps of the same in-game minute apart (the game clock may stand still while the menu is open).
    SYSTEMTIME st;
    GetLocalTime(&st);
    char name[112];
    std::snprintf(name, sizeof name, "globals_%04d%02d%02d-%02d%02d_real%02d%02d%02d_%s.txt", CLOCK::GET_CLOCK_YEAR(), CLOCK::GET_CLOCK_MONTH(), CLOCK::GET_CLOCK_DAY_OF_MONTH(),
                  CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES(), st.wHour, st.wMinute, st.wSecond, label);
    const std::wstring path = log::gameDir() + L"Hitchrail\\" + std::wstring(name, name + std::char_traits<char>::length(name));
    FILE* f = _wfopen(path.c_str(), L"w");
    if (!f) {
        HR_ERROR("Globals dump: could not create %s", name);
        return "Could not create the dump file, see Hitchrail.log";
    }
    std::fprintf(f, "# Hitchrail globals dump, label %s, in-game %04d-%02d-%02d %02d:%02d. Lines: index value(hex). Zero slots are left out.\n", label,
                 CLOCK::GET_CLOCK_YEAR(), CLOCK::GET_CLOCK_MONTH(), CLOCK::GET_CLOCK_DAY_OF_MONTH(), CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES());
    long long nonZero = 0, readable = 0;
    int pages = 0;
    for (int page = 0; page < kMaxPages; ++page) {
        const int base = page << kPageShift;
        const std::uint64_t* first = sh::getGlobalPtr(base);
        if (!first || IsBadReadPtr(first, sizeof(std::uint64_t))) continue;
        ++pages;
        for (int c = 0; c < kPageSlots; c += kChunk) {
            const std::uint64_t* p = sh::getGlobalPtr(base + c);
            if (!p || IsBadReadPtr(p, kChunk * sizeof(std::uint64_t))) continue;
            readable += kChunk;
            for (int i = 0; i < kChunk; ++i)
                if (p[i] != 0) {
                    std::fprintf(f, "%d %llx\n", base + c + i, static_cast<unsigned long long>(p[i]));
                    ++nonZero;
                }
        }
    }
    std::fclose(f);
    HR_INFO("Globals dump: %s: %d page(s), %lld readable slots, %lld non-zero", name, pages, readable, nonZero);
    return std::string("Globals written to Hitchrail\\") + name + " (" + std::to_string(nonZero) + " values)";
}

}  // namespace hr::GlobalsDump
