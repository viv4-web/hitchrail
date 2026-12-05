#include "GlobalsDump.h"

#include "Log.h"
#include "ScriptHook.h"
#include "natives/natives.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>

namespace hr::GlobalsDump {

namespace {
constexpr int kPageShift = 18;                  // Script Hook pages its globals: index >> 18 selects the page (layout not verified in the game)
constexpr int kPageSlots = 1 << kPageShift;
constexpr int kChunk = 512;                     // slots (4 KB) checked for readability at a time
constexpr int kBlockShift = 16;                 // a "block" in the log is 65,536 slots
constexpr ULONGLONG kBudgetMs = 6;              // reading time per frame
constexpr int kSkipLogLimit = 20;               // unreadable chunks that are logged one by one

struct State {
    bool active = false;
    FILE* file = nullptr;
    std::string name;
    int next = 0;
    long long nonZero = 0;
    long long readable = 0;
    int skipped = 0;
    std::string result;
    bool resultReady = false;
};
State g;

bool readableProtection(DWORD p) {
    if (p & (PAGE_GUARD | PAGE_NOACCESS)) return false;
    const DWORD base = p & 0xFF;
    return base == PAGE_READONLY || base == PAGE_READWRITE || base == PAGE_WRITECOPY || base == PAGE_EXECUTE_READ || base == PAGE_EXECUTE_READWRITE ||
           base == PAGE_EXECUTE_WRITECOPY;
}

// True when every byte of [p, p + bytes) is committed, readable memory (VirtualQuery per region; no exception handling needed).
bool readable(const void* p, std::size_t bytes) {
    std::uintptr_t at = reinterpret_cast<std::uintptr_t>(p);
    const std::uintptr_t end = at + bytes;
    while (at < end) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery(reinterpret_cast<const void*>(at), &mbi, sizeof mbi) != sizeof mbi) return false;
        if (mbi.State != MEM_COMMIT || !readableProtection(mbi.Protect)) return false;
        at = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    }
    return true;
}

void finish(const char* why) {
    if (g.file) {
        std::fflush(g.file);
        std::fclose(g.file);
        g.file = nullptr;
    }
    HR_INFO("dump: %s (%s): %lld readable slots, %lld non-zero, %d unreadable chunk(s) skipped, reached index %d of cap %d", g.name.c_str(), why, g.readable, g.nonZero,
            g.skipped, g.next, kMaxIndex);
    g.result = std::string("Globals written to Hitchrail\\") + g.name + " (" + std::to_string(g.nonZero) + " values)";
    g.resultReady = true;
    g.active = false;
}
}  // namespace

bool start(const char* label) {
    if (g.active) return false;
    CreateDirectoryW((log::gameDir() + L"Hitchrail").c_str(), nullptr);
    // The real-time stamp keeps two dumps of the same in-game minute apart (the game clock may stand still while the menu is open).
    SYSTEMTIME st;
    GetLocalTime(&st);
    char name[112];
    std::snprintf(name, sizeof name, "globals_%04d%02d%02d-%02d%02d_real%02d%02d%02d_%s.txt", CLOCK::GET_CLOCK_YEAR(), CLOCK::GET_CLOCK_MONTH(), CLOCK::GET_CLOCK_DAY_OF_MONTH(),
                  CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES(), st.wHour, st.wMinute, st.wSecond, label);
    g = State();
    g.name = name;
    const std::wstring path = log::gameDir() + L"Hitchrail\\" + std::wstring(name, name + std::char_traits<char>::length(name));
    g.file = _wfopen(path.c_str(), L"w");
    if (!g.file) {
        HR_ERROR("dump: could not create %s", name);
        g.result = "Could not create the dump file, see Hitchrail.log";
        g.resultReady = true;
        return false;
    }
    std::fprintf(g.file, "# Hitchrail globals dump, label %s, in-game %04d-%02d-%02d %02d:%02d. Lines: index value(hex). Zero slots are left out.\n", label,
                 CLOCK::GET_CLOCK_YEAR(), CLOCK::GET_CLOCK_MONTH(), CLOCK::GET_CLOCK_DAY_OF_MONTH(), CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES());
    std::fflush(g.file);
    g.active = true;
    HR_INFO("dump: start %s, cap %d indices (pages of %d slots; Script Hook has no page count, so the cap is the limit)", name, kMaxIndex, kPageSlots);
    return true;
}

void tick() {
    if (!g.active) return;
    const ULONGLONG deadline = GetTickCount64() + kBudgetMs;
    while (g.next < kMaxIndex) {
        if (GetTickCount64() >= deadline) return;  // the next frame carries on
        if ((g.next & (kPageSlots - 1)) == 0) {
            // A page that does not exist crashes inside Script Hook, so say what is coming before it is touched (the log is written at once).
            HR_INFO("dump: page %d next (index %d)", g.next >> kPageShift, g.next);
            const std::uint64_t* first = sh::getGlobalPtr(g.next);
            if (!first) {
                HR_INFO("dump: page %d has no block pointer, stopping here", g.next >> kPageShift);
                finish("stopped at a null block");
                return;
            }
        }
        const int len = std::min(kChunk, kMaxIndex - g.next);
        const std::uint64_t* p = sh::getGlobalPtr(g.next);
        if (!p || !readable(p, static_cast<std::size_t>(len) * sizeof(std::uint64_t))) {
            if (g.skipped < kSkipLogLimit) HR_INFO("dump: chunk at index %d is not readable, skipped%s", g.next, g.skipped + 1 == kSkipLogLimit ? " (further skips only counted)" : "");
            ++g.skipped;
        } else {
            g.readable += len;
            for (int i = 0; i < len; ++i)
                if (p[i] != 0) {
                    std::fprintf(g.file, "%d %llx\n", g.next + i, static_cast<unsigned long long>(p[i]));
                    ++g.nonZero;
                }
        }
        const int before = g.next >> kBlockShift;
        g.next += len;
        if ((g.next >> kBlockShift) != before || g.next >= kMaxIndex) {
            std::fflush(g.file);
            HR_INFO("dump: block %d done (index %d, %lld non-zero so far)", before, g.next, g.nonZero);
        }
    }
    finish("complete");
}

bool readGlobal(int index, unsigned long long& value) {
    if (index < 0 || index >= kPageSlots) return false;
    const std::uint64_t* p = sh::getGlobalPtr(index);
    if (!p || !readable(p, sizeof(std::uint64_t))) return false;
    value = *p;
    return true;
}

bool active() { return g.active; }

int percent() { return g.active ? static_cast<int>(100LL * g.next / kMaxIndex) : 0; }

bool takeResult(std::string& text) {
    if (!g.resultReady) return false;
    text = g.result;
    g.resultReady = false;
    return true;
}

void abort() {
    if (!g.active) return;
    HR_INFO("dump: script restarted, dump stopped at index %d (the file keeps what was flushed)", g.next);
    finish("aborted");
    g.resultReady = false;
}

}  // namespace hr::GlobalsDump
