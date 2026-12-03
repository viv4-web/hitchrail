// Prints the menu scene as JSON for a given resolution, so tools/render_scene.py can draw a preview PNG.
//   g++ -std=c++20 -Isrc tools/scene_dump.cpp -o scene_dump && ./scene_dump 2560 1440 > scene.json
// Uses the same MenuScene.h the mod does, so the preview shows the real geometry.

#include "MenuScene.h"

#include <cstdio>
#include <cstdlib>

using namespace hr;

static void dump(const char* name, const std::vector<scene::Prim>& prims, bool& firstScene) {
    std::printf("%s\"%s\": [\n", firstScene ? "" : ",\n", name);
    firstScene = false;
    for (size_t i = 0; i < prims.size(); ++i) {
        const scene::Prim& p = prims[i];
        const char* kind = p.kind == scene::Kind::Rect ? "rect" : p.kind == scene::Kind::Sprite ? "sprite" : "text";
        std::printf("  {\"kind\":\"%s\",\"l\":%.2f,\"t\":%.2f,\"w\":%.2f,\"h\":%.2f,\"rgba\":[%d,%d,%d,%d],\"fallback\":[%d,%d,%d,%d],\"tex\":\"%s\",\"text\":\"%s\",\"scale\":%.3f}%s\n",
                    kind, p.l, p.t, p.w, p.h, p.r, p.g, p.b, p.a, p.fr, p.fg, p.fb, p.fa, p.tex, p.text.c_str(), p.scale, i + 1 < prims.size() ? "," : "");
    }
    std::printf("]");
}

int main(int argc, char** argv) {
    const int w = argc > 1 ? std::atoi(argv[1]) : 2560, h = argc > 2 ? std::atoi(argv[2]) : 1440;
    const layout::Screen screen{w, h};

    scene::Model main;
    main.subtitle = "Horses - Playthrough 2";
    main.rows = {{"Store current horse", "", false}, {"Stored horses (1 of 50)", "", true}, {"Settings", "", true}, {"Close", "", true}};
    main.selected = 1;
    main.description = "See your stored horses.";
    main.hints = {{"Esc", "Back"}, {"Enter", "Select"}};

    scene::Model settings;
    settings.subtitle = "Settings";
    settings.rows = {{"Profile", "Playthrough 2", true}, {"Stable radius", "30 m", true}, {"Max stored horses", "50", true},
                     {"Menu key", "F7", true}, {"Stablehand prompt", "On", true}, {"Log level", "Info", true}};
    settings.selected = 0;
    settings.description = "Which stable your horses are kept in.";
    settings.hints = {{"Esc", "Cancel"}, {"Enter", "Save"}, {"Left/Right", "Change"}};

    std::printf("{\n\"screen\": [%d, %d],\n\"designWidth\": %.2f,\n", w, h, screen.designWidth());
    bool first = true;
    dump("main", scene::build(main, screen), first);
    dump("settings", scene::build(settings, screen), first);
    dump("notice", scene::buildNotice("Settings saved", screen), first);
    std::printf("\n}\n");
    return 0;
}
