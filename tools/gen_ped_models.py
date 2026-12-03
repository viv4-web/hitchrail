#!/usr/bin/env python3
"""Generate src/data/PedModels.h (ped model hash -> name) from the PedHash list of scripthookrdr2dotnet (Zlib).

Used for readable horse labels and to name the ped models in the Debug ped dump.

Usage: python3 tools/gen_ped_models.py PedHash.cs [--commit SHA]
The file is source/scripting_v3/RDR2/Entities/Peds/PedHash.cs at the pinned commit below.
"""
import argparse
import re
import sys
from pathlib import Path

COMMIT = "0c607f51f31d14786c4d6cdaa54f3dde59e2bdb6"

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("input")
    ap.add_argument("--commit", default=COMMIT)
    ap.add_argument("--output", default=str(Path(__file__).resolve().parent.parent / "src" / "data" / "PedModels.h"))
    a = ap.parse_args()
    entries = {}
    for m in re.finditer(r"^\s*([A-Za-z0-9_]+)\s*=\s*0x([0-9A-Fa-f]{1,8}),", Path(a.input).read_text(encoding="utf-8"), re.M):
        h = int(m.group(2), 16)
        entries.setdefault(h, m.group(1))  # first name wins for aliases
    rows = sorted(entries.items())
    out = ["#pragma once\n",
           "// GENERATED FILE. DO NOT EDIT. Generator: tools/gen_ped_models.py\n",
           f"// Source: scripthookrdr2dotnet PedHash.cs (Zlib licence), commit {a.commit}. {len(rows)} models, sorted by hash.\n\n",
           "namespace hr::data {\n\nstruct PedModel {\n    unsigned hash;\n    const char* name;\n};\n\n",
           "inline constexpr PedModel kPedModels[] = {\n"]
    for h, n in rows:
        out.append(f'    {{0x{h:08X}u, "{n}"}},\n')
    out.append("};\ninline constexpr unsigned kPedModelCount = sizeof(kPedModels) / sizeof(kPedModels[0]);\n\n}  // namespace hr::data\n")
    Path(a.output).write_text("".join(out), encoding="utf-8", newline="\n")
    print(f"wrote {a.output}: {len(rows)} models")

if __name__ == "__main__":
    sys.exit(main())
