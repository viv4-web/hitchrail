#!/usr/bin/env python3
"""Generate src/natives/natives.h from the public RDR3 native DB.

Source: https://github.com/alloc8or/rdr3-nativedb-data (natives.json).
The script is pinned to a commit so the output is reproducible.

Usage:
    python3 tools/gen_natives.py                      # fetch pinned commit, write src/natives/natives.h
    python3 tools/gen_natives.py --input natives.json --commit <sha>
"""
import argparse
import json
import re
import sys
import urllib.request
from pathlib import Path

REPO = "alloc8or/rdr3-nativedb-data"
PINNED_COMMIT = "e8558ab99c7e990edd7200a348379d6880c14f96"

CPP_KEYWORDS = {
    "alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char", "class",
    "const", "continue", "default", "delete", "do", "double", "else", "enum", "explicit", "export",
    "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable",
    "namespace", "new", "not", "operator", "or", "private", "protected", "public", "register",
    "return", "short", "signed", "sizeof", "static", "struct", "switch", "template", "this", "throw",
    "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual", "void",
    "volatile", "while", "xor", "near", "far", "min", "max",
}

# Handle types are plain 32-bit ints, as in the Script Hook convention.
HANDLE_TYPES = [
    "Any", "Entity", "Ped", "Vehicle", "Object", "Player", "Cam", "Blip", "Pickup", "Interior",
    "AnimScene", "Volume", "Prompt", "ScrHandle", "ItemSet", "PersChar", "PropSet", "PopZone",
    "FireId",
]

PRELUDE = r"""#pragma once
// GENERATED FILE. DO NOT EDIT.
// Generator : tools/gen_natives.py
// Source    : https://github.com/{repo} (natives.json)
// Commit    : {commit}
// Natives   : {count} in {nsc} namespaces
//
// Each wrapper pushes its arguments through the Script Hook RDR2 exports that
// Hitchrail.asi imports (sh::nativeInit / nativePush64 / nativeCall, see ScriptHook.h).
// Nothing here needs the Script Hook SDK.

#include "../ScriptHook.h"

#include <cstdint>
// BOOL comes from <windows.h> (included by ScriptHook.h).
"""

TYPEDEFS = """
using Hash = std::uint32_t;
{handles}

struct Vector3 {{
    float x; std::uint32_t _px;
    float y; std::uint32_t _py;
    float z; std::uint32_t _pz;
}};
static_assert(sizeof(Vector3) == 24, "Vector3 must match the 3 x 8 byte native layout");
"""


def sanitize(name, fallback):
    name = re.sub(r"\W", "_", name or "")
    if not name or name[0].isdigit():
        name = fallback
    if name in CPP_KEYWORDS:
        name += "_"
    return name


def cpp_type(t):
    t = (t or "").strip()
    if t in ("", "..."):
        return "Any"
    if t == "char*":
        return "char*"
    return t


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--input", help="local natives.json (otherwise fetched at the pinned commit)")
    ap.add_argument("--commit", default=PINNED_COMMIT, help="commit hash of the data, recorded in the header")
    ap.add_argument("--output", default=str(Path(__file__).resolve().parent.parent / "src" / "natives" / "natives.h"))
    args = ap.parse_args()

    if args.input:
        data = json.loads(Path(args.input).read_text(encoding="utf-8"))
    else:
        url = f"https://raw.githubusercontent.com/{REPO}/{args.commit}/natives.json"
        with urllib.request.urlopen(url, timeout=60) as r:
            data = json.loads(r.read().decode("utf-8"))

    count = sum(len(v) for v in data.values())
    out = [PRELUDE.format(repo=REPO, commit=args.commit, count=count, nsc=len(data))]
    handles = "\n".join(f"using {h} = int;" for h in HANDLE_TYPES)
    out.append(TYPEDEFS.format(handles=handles))

    for ns in sorted(data):
        natives = data[ns]
        out.append(f"\nnamespace {ns} {{\n")
        seen = set()
        for h in sorted(natives, key=lambda k: (natives[k]["name"], k)):
            e = natives[h]
            fname = sanitize(e["name"], f"_{h}")
            if fname in seen:
                fname = f"{fname}_{h}"
            seen.add(fname)
            params, used = [], set()
            for i, p in enumerate(e["params"]):
                pn = sanitize(p.get("name"), f"p{i}")
                if pn in used or pn == fname:
                    pn = f"{pn}_{i}"
                used.add(pn)
                params.append((cpp_type(p["type"]), pn))
            ret = cpp_type(e["return_type"]) if e["return_type"] else "void"
            sig = ", ".join(f"{t} {n}" for t, n in params)
            body = f"sh::nativeInit({h}ull);"
            for _, n in params:
                body += f" sh::nativePush64(sh::arg({n}));"
            if ret == "void":
                body += " sh::nativeCall();"
            else:
                body += f" return sh::ret<{ret}>(sh::nativeCall());"
            out.append(f"static inline {ret} {fname}({sig}) {{ {body} }}\n")
        out.append(f"}} // namespace {ns}\n")

    Path(args.output).parent.mkdir(parents=True, exist_ok=True)
    Path(args.output).write_text("".join(out), encoding="utf-8", newline="\n")
    print(f"wrote {args.output}: {count} natives, {len(data)} namespaces, commit {args.commit}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
