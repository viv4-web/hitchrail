#include "Storage.h"

#include "Config.h"
#include "Log.h"
#include "SaveScope.h"

#include <windows.h>

#include <cstdio>

namespace hr::Storage {

namespace {

storage::Data g_data;
bool g_readOnly = false;  // set when an existing file could not be read; we then never write
bool g_mainGood = true;   // the file on disk is the last good version (so it may become the backup)

std::wstring dir() { return log::gameDir() + L"Hitchrail\\"; }
std::wstring mainPath() { return dir() + SaveScope::fileName(); }

enum class ReadStatus { Ok, Missing, Error };

ReadStatus readFile(const std::wstring& path, std::string& out, DWORD& err) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        err = GetLastError();
        return (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) ? ReadStatus::Missing : ReadStatus::Error;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size) || size.QuadPart > 64 * 1024 * 1024) {
        err = GetLastError();
        CloseHandle(h);
        return ReadStatus::Error;
    }
    out.assign(static_cast<size_t>(size.QuadPart), '\0');
    size_t done = 0;
    while (done < out.size()) {
        DWORD got = 0;
        if (!ReadFile(h, out.data() + done, static_cast<DWORD>(out.size() - done), &got, nullptr) || got == 0) {
            err = GetLastError();
            CloseHandle(h);
            return ReadStatus::Error;
        }
        done += got;
    }
    CloseHandle(h);
    return ReadStatus::Ok;
}

bool writeFile(const std::wstring& path, const std::string& text, DWORD& err) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        err = GetLastError();
        return false;
    }
    size_t done = 0;
    bool ok = true;
    while (done < text.size()) {
        DWORD put = 0;
        if (!WriteFile(h, text.data() + done, static_cast<DWORD>(text.size() - done), &put, nullptr) || put == 0) {
            ok = false;
            break;
        }
        done += put;
    }
    if (ok && !FlushFileBuffers(h)) ok = false;
    if (!ok) err = GetLastError();
    CloseHandle(h);
    return ok;
}

std::string nowIso() {
    SYSTEMTIME t;
    GetSystemTime(&t);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:%02dZ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return buf;
}

bool save(const storage::Data& data) {
    if (g_readOnly) {
        HR_ERROR("Storage: not saving, the existing stable file could not be read (it is left untouched)");
        return false;
    }
    const std::wstring main = mainPath();
    const std::wstring tmp = main + L".tmp";
    const std::wstring bak = main + L".bak";

    CreateDirectoryW(dir().c_str(), nullptr);  // fails harmlessly if it exists

    DWORD err = 0;
    if (!writeFile(tmp, storage::serialize(data), err)) {
        HR_ERROR("Storage: cannot write temp file (Windows error %lu)", err);
        DeleteFileW(tmp.c_str());
        return false;
    }

    if (GetFileAttributesW(main.c_str()) != INVALID_FILE_ATTRIBUTES) {
        if (g_mainGood) {
            if (!CopyFileW(main.c_str(), bak.c_str(), FALSE))
                HR_WARN("Storage: could not refresh the .bak (Windows error %lu)", GetLastError());
        } else {
            // The file on disk was unreadable and we recovered from the backup: keep the bad one aside,
            // and leave the good .bak alone.
            MoveFileExW(main.c_str(), (main + L".corrupt").c_str(), MOVEFILE_REPLACE_EXISTING);
            HR_WARN("Storage: the unusable stable.json was moved to stable.json.corrupt");
        }
    }

    if (!MoveFileExW(tmp.c_str(), main.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        HR_ERROR("Storage: cannot move the temp file into place (Windows error %lu)", GetLastError());
        DeleteFileW(tmp.c_str());
        return false;
    }
    g_mainGood = true;
    return true;
}

}  // namespace

LoadResult load() {
    LoadResult r;
    const std::wstring main = mainPath();
    const std::wstring bak = main + L".bak";
    HR_INFO("Storage: %s; file %s", SaveScope::describe(), log::narrow(main).c_str());

    std::string text, error;
    DWORD err = 0;
    storage::Data parsed;

    ReadStatus st = readFile(main, text, err);
    if (st == ReadStatus::Ok && storage::parse(text, parsed, error)) {
        g_data = std::move(parsed);
        g_mainGood = true;
        r.ok = true;
    } else {
        if (st == ReadStatus::Ok) HR_WARN("Storage: stable.json is not usable (%s); trying the backup", error.c_str());
        else if (st == ReadStatus::Error) HR_WARN("Storage: cannot read stable.json (Windows error %lu)", err);

        std::string btext, berror;
        DWORD berr = 0;
        ReadStatus bst = readFile(bak, btext, berr);
        if (bst == ReadStatus::Ok && storage::parse(btext, parsed, berror)) {
            g_data = std::move(parsed);
            g_mainGood = (st == ReadStatus::Missing);
            r.ok = true;
            r.fromBackup = true;
            HR_WARN("Storage: recovered from stable.json.bak");
        } else if (st == ReadStatus::Missing && bst == ReadStatus::Missing) {
            g_data = {};
            g_mainGood = true;
            r.ok = true;
            r.fileMissing = true;
        } else {
            g_readOnly = true;
            r.ok = false;
            r.detail = "stable.json and stable.json.bak both unreadable; Storage is read-only this session";
            HR_ERROR("Storage: %s", r.detail.c_str());
        }
    }
    r.count = g_data.horses.size();
    if (r.ok) HR_INFO("Storage: loaded %llu stored horse(s)%s", static_cast<unsigned long long>(r.count), r.fileMissing ? " (no file yet)" : "");
    return r;
}

size_t count() { return g_data.horses.size(); }

bool full() { return g_data.horses.size() >= static_cast<size_t>(config().maxHorses); }

const storage::Data& data() { return g_data; }

bool upsert(const storage::HorseRecord& record) {
    storage::Data next = g_data;
    bool replaced = false;
    for (storage::HorseRecord& h : next.horses)
        if (h.id == record.id) {
            h = record;
            replaced = true;
        }
    if (!replaced) {
        if (full()) {
            HR_WARN("Storage: refused to add '%s', the stable is full (%llu of %d)", record.id.c_str(),
                    static_cast<unsigned long long>(g_data.horses.size()), config().maxHorses);
            return false;
        }
        next.horses.push_back(record);
    }
    if (!save(next)) return false;
    g_data = std::move(next);
    HR_INFO("Storage: %s record '%s'; %llu stored horse(s) now", replaced ? "replaced" : "added", record.id.c_str(),
            static_cast<unsigned long long>(g_data.horses.size()));
    return true;
}

storage::HorseRecord makeTestRecord() {
    storage::HorseRecord h;
    h.id = "00000000-test-record";
    h.name = "Hitchrail test record";
    h.model = "0x00000000";
    h.gender = 0;
    h.components = {"0xDEADBEEF"};
    h.bondLevel = 1;
    h.bondXp = 10;
    h.stats = nlohmann::json{{"note", "written by WriteTestRecord=1"}};
    h.storedAt = nowIso();
    return h;
}

}  // namespace hr::Storage
