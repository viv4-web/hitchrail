#include "Storage.h"

#include "Config.h"
#include "Log.h"
#include "Limits.h"
#include "NameMemory.h"
#include "Profile.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>

namespace hr::Storage {

namespace {

storage::Data g_data;
bool g_readOnly = false;  // set when an existing file could not be read; we then never write
bool g_mainGood = true;   // the file on disk is the last good version (so it may become the backup)

std::wstring dir() { return log::gameDir() + L"Hitchrail\\"; }
std::string g_name = limits::kDefaultProfile;  // active profile name
std::string g_slug = profile::slug(limits::kDefaultProfile);

std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }  // slugs are ASCII
std::wstring pathFor(const std::string& slug) { return dir() + L"stable_" + widen(slug) + L".json"; }
std::wstring mainPath() { return pathFor(g_slug); }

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

bool saveTo(const std::wstring& main, const storage::Data& data) {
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
            HR_WARN("Storage: the unusable stable file was moved to the .corrupt file");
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

bool save(const storage::Data& data) {
    if (g_readOnly) {
        HR_ERROR("Storage: not saving, the existing stable file could not be read (it is left untouched)");
        return false;
    }
    return saveTo(mainPath(), data);
}

}  // namespace

void setProfile(const std::string& name) {
    std::string s = profile::slug(name);
    if (s.empty()) {
        g_name = limits::kDefaultProfile;
        g_slug = profile::slug(g_name);
    } else {
        g_name = name;
        g_slug = s;
    }
}

const std::string& profileName() { return g_name; }

void migrateLegacy() {
    const std::wstring oldMain = dir() + L"stable.json";
    const std::wstring target = pathFor("playthrough-1");
    if (GetFileAttributesW(oldMain.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    if (GetFileAttributesW(target.c_str()) != INVALID_FILE_ATTRIBUTES) {
        HR_WARN("Profile: old stable.json and stable_playthrough-1.json both exist; leaving stable.json alone");
        return;
    }
    if (MoveFileExW(oldMain.c_str(), target.c_str(), 0)) {
        MoveFileExW((oldMain + L".bak").c_str(), (target + L".bak").c_str(), 0);  // fine if there is none
        HR_INFO("Profile: migrated stable.json to stable_playthrough-1.json (profile 'Playthrough 1')");
    } else {
        HR_ERROR("Profile: could not rename stable.json to stable_playthrough-1.json (Windows error %lu)", GetLastError());
    }
}

std::vector<std::string> listProfiles() {
    std::vector<std::string> slugs;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir() + L"stable_*.json").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName;  // stable_<slug>.json
            if (n.size() <= 12) continue;
            std::string s;
            for (wchar_t c : n.substr(7, n.size() - 12)) s += c < 128 ? static_cast<char>(c) : '?';
            if (!s.empty() && profile::slug(s) == s) slugs.push_back(s);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (std::find(slugs.begin(), slugs.end(), g_slug) == slugs.end()) slugs.push_back(g_slug);
    std::sort(slugs.begin(), slugs.end(), profile::slugLess);
    return slugs;
}

bool createProfile(const std::string& name) {
    const std::string s = profile::slug(name);
    if (s.empty()) return false;
    const std::wstring path = pathFor(s);
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    const bool keepGood = g_mainGood;
    const bool ok = saveTo(path, storage::Data{});
    g_mainGood = keepGood;
    if (ok) HR_INFO("Profile: created '%s' (%s)", name.c_str(), log::narrow(path).c_str());
    else HR_ERROR("Profile: could not create '%s'", name.c_str());
    return ok;
}

LoadResult switchProfile(const std::string& name) {
    setProfile(name);
    LoadResult r = load();
    HR_INFO("Profile: switched to '%s' (%llu stored horse(s))", g_name.c_str(), static_cast<unsigned long long>(r.count));
    return r;
}

LoadResult load() {
    LoadResult r;
    g_readOnly = false;
    g_mainGood = true;
    g_data = {};
    const std::wstring main = mainPath();
    const std::wstring bak = main + L".bak";
    HR_INFO("Storage: profile '%s', file %s", g_name.c_str(), log::narrow(main).c_str());

    std::string text, error;
    DWORD err = 0;
    storage::Data parsed;

    ReadStatus st = readFile(main, text, err);
    if (st == ReadStatus::Ok && storage::parse(text, parsed, error)) {
        // A file from an older schema is copied once to stable_x.json.schemaN.bak and that copy is never overwritten (1.0.x can still read it).
        if (parsed.fileSchema < storage::kSchema) {
            const std::wstring keep = main + L".schema" + std::to_wstring(parsed.fileSchema) + L".bak";
            if (!CopyFileW(main.c_str(), keep.c_str(), TRUE)) {
                if (GetLastError() != ERROR_FILE_EXISTS) HR_WARN("Storage: could not copy the schema %d file to %s (Windows error %lu)", parsed.fileSchema, log::narrow(keep).c_str(), GetLastError());
            } else HR_INFO("Storage: schema %d file copied to %s before it is rewritten as schema %d", parsed.fileSchema, log::narrow(keep).c_str(), storage::kSchema);
        }
        g_data = std::move(parsed);
        g_mainGood = true;
        r.ok = true;
    } else {
        if (st == ReadStatus::Ok) HR_WARN("Storage: the stable file is not usable (%s); trying the backup", error.c_str());
        else if (st == ReadStatus::Error) HR_WARN("Storage: cannot read the stable file (Windows error %lu)", err);

        std::string btext, berror;
        DWORD berr = 0;
        ReadStatus bst = readFile(bak, btext, berr);
        if (bst == ReadStatus::Ok && storage::parse(btext, parsed, berror)) {
            g_data = std::move(parsed);
            g_mainGood = (st == ReadStatus::Missing);
            r.ok = true;
            r.fromBackup = true;
            HR_WARN("Storage: recovered from the .bak");
        } else if (st == ReadStatus::Missing && bst == ReadStatus::Missing) {
            g_data = {};
            g_mainGood = true;
            r.ok = true;
            r.fileMissing = true;
        } else {
            g_readOnly = true;
            r.ok = false;
            r.detail = "the stable file and its .bak both unreadable; Storage is read-only this session";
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

bool rememberName(const std::string& fingerprint, const std::string& name) {
    storage::Data next = g_data;
    if (!names::remember(next.names, fingerprint, name)) return false;
    if (!save(next)) return false;
    g_data = std::move(next);
    HR_INFO("Storage: name memory %s -> \"%s\" (%llu remembered)", fingerprint.c_str(), name.c_str(), static_cast<unsigned long long>(g_data.names.size()));
    return true;
}

std::string recallName(const std::string& fingerprint) { return names::recall(g_data.names, fingerprint); }

const storage::HorseRecord* find(const std::string& id) {
    for (const storage::HorseRecord& h : g_data.horses)
        if (h.id == id) return &h;
    return nullptr;
}

bool remove(const std::string& id) {
    storage::Data next = g_data;
    size_t before = next.horses.size();
    for (size_t i = 0; i < next.horses.size(); ++i)
        if (next.horses[i].id == id) {
            next.horses.erase(next.horses.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    if (next.horses.size() == before) {
        HR_WARN("Storage: remove: no record '%s'", id.c_str());
        return false;
    }
    if (!save(next)) return false;
    g_data = std::move(next);
    HR_INFO("Storage: removed record '%s'; %llu stored horse(s) now", id.c_str(), static_cast<unsigned long long>(g_data.horses.size()));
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
