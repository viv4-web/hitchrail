#!/bin/sh
# Verify Hitchrail.asi imports only system DLLs plus ScriptHookRDR2.dll, and that the ScriptHookRDR2.dll
# imports are exactly the names listed in src/scripthook/ScriptHookRDR2.def.
# Usage: tools/check_imports.sh build/Hitchrail.asi
set -eu
asi="${1:-build/Hitchrail.asi}"
root="$(cd "$(dirname "$0")/.." && pwd)"
dump="$(x86_64-w64-mingw32-objdump -p "$asi")"

echo "$dump" | grep "DLL Name"
if echo "$dump" | grep "DLL Name" | grep -iE "libgcc|libstdc|libwinpthread|libgomp"; then
  echo "FAIL: MinGW runtime DLL dependency" >&2; exit 1
fi

actual="$(echo "$dump" | awk '/DLL Name: ScriptHookRDR2.dll/{f=1;next} f&&/DLL Name/{f=0} f&&/^\t[0-9a-f]+\t +[0-9]+ +/{print $3}' | sort)"
expected="$(grep '^ *"' "$root/src/scripthook/ScriptHookRDR2.def" | tr -d ' "' | sort)"
echo "ScriptHookRDR2.dll imports:"; echo "$actual"
if [ "$actual" != "$expected" ]; then
  echo "FAIL: ScriptHookRDR2.dll imports differ from the .def" >&2
  echo "expected:" >&2; echo "$expected" >&2
  exit 1
fi
echo "OK: ScriptHookRDR2.dll imports match the .def exactly"
