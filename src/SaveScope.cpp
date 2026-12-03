#include "SaveScope.h"

namespace hr::SaveScope {

std::wstring fileName() { return L"stable.json"; }

const char* describe() { return "single shared file for all saves (no reliable save-slot native, see docs/NATIVES.md)"; }

}  // namespace hr::SaveScope
