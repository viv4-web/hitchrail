#pragma once
// Hitchrail.log: plain-text, one line per event, written next to RDR2.exe.

#include <string>

namespace hr::log {

enum class Level { Error = 0, Warn = 1, Info = 2, Debug = 3 };

// Directory that holds RDR2.exe (with trailing backslash).
const std::wstring& gameDir();

// Open <gameDir>\Hitchrail.log. The previous log is kept once as Hitchrail.old.log.
void init(Level level);
void setLevel(Level level);
void shutdown();

// UTF-16 to UTF-8, for paths in log lines.
std::string narrow(const std::wstring& text);

void write(Level level, const char* fmt, ...) __attribute__((format(printf, 2, 3)));

// Parse "Error|Warn|Info|Debug" (case-insensitive). Returns fallback if unknown.
Level parseLevel(const std::string& text, Level fallback);

// "a.b.c.d" file version of an executable or DLL, or "" if it has none. Loads version.dll, so
// never call it while holding the loader lock (i.e. from DllMain).
std::string fileVersion(const std::wstring& path);

}  // namespace hr::log

#define HR_ERROR(...) ::hr::log::write(::hr::log::Level::Error, __VA_ARGS__)
#define HR_WARN(...) ::hr::log::write(::hr::log::Level::Warn, __VA_ARGS__)
#define HR_INFO(...) ::hr::log::write(::hr::log::Level::Info, __VA_ARGS__)
#define HR_DEBUG(...) ::hr::log::write(::hr::log::Level::Debug, __VA_ARGS__)
