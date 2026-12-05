#include "StoryGate.h"

#include "Config.h"
#include "Log.h"

namespace hr::StoryGate {

namespace {
bool g_logged = false;
rotation::Story g_last = rotation::Story::Unknown;
bool g_lastIgnore = false;
}  // namespace

rotation::Story state() {
    // No reliable detector (docs/NATIVES.md): the pinned native DB has no chapter or story-progress native, and the
    // unlock and stat natives need hashes that are not documented. Unknown = not enforced.
    return rotation::Story::Unknown;
}

static bool ignoring() { return config().logLevel == log::Level::Debug && config().ignoreStoryGate; }

bool locked() { return rotation::storyLocked(state(), ignoring()); }

void tick() {
    if (config().logLevel != log::Level::Debug) return;
    const rotation::Story s = state();
    const bool ign = ignoring();
    if (g_logged && s == g_last && ign == g_lastIgnore) return;
    HR_DEBUG("story gate: %s%s, %s (%s)", rotation::storyName(s), ign ? " (ignored: Ignore story gate is on)" : "", locked() ? "LOCKED" : "not locked",
             g_logged ? "changed" : "session load");
    g_logged = true;
    g_last = s;
    g_lastIgnore = ign;
}

}  // namespace hr::StoryGate
