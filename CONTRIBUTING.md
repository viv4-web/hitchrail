# Contributing

Bugs and ideas go in [GitHub Issues](../../issues). Fill in the issue form; for bugs, attach `Hitchrail.log`.

## Build

You need a Linux box (or WSL) with `mingw-w64`, `cmake` and `ninja-build`:

```sh
sudo apt-get install -y mingw-w64 cmake ninja-build
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build
ninja -C build package          # build/Hitchrail-<version>.zip
```

Check the import table: no MinGW runtime DLL, and the `ScriptHookRDR2.dll` imports must match `src/scripthook/ScriptHookRDR2.def` exactly:

```sh
tools/check_imports.sh build/Hitchrail.asi
```

Expected DLLs: `KERNEL32.dll`, `msvcrt.dll`, `VERSION.dll`, `ScriptHookRDR2.dll`. CI runs the same script.

## Tests

The JSON layer has a host-side unit test (needs a normal `g++`, which CI has):

```sh
g++ -std=c++20 -Isrc -Ithird_party tests/storage_json_test.cpp src/StorageJson.cpp -o /tmp/storage_json_test && /tmp/storage_json_test
```

Everything that touches the game is checked by running it. Record results in [docs/NATIVES.md](docs/NATIVES.md).

## Regenerate the native declarations

`src/natives/natives.h` is generated from [alloc8or/rdr3-nativedb-data](https://github.com/alloc8or/rdr3-nativedb-data) at a pinned commit:

```sh
python3 tools/gen_natives.py                 # uses the commit pinned in the script
python3 tools/gen_natives.py --commit <sha>  # bump the pin
```

Commit the generator change and the regenerated header together. Do not add the Script Hook RDR2 SDK to the repo.

## Workflow

- `main` is protected: no direct pushes, no force pushes. Work on a branch, open a pull request, wait for CI.
- One topic per PR. Update `CHANGELOG.md` under *Unreleased* for anything a player would notice.
- Every native you start using gets a row in [docs/NATIVES.md](docs/NATIVES.md) with the result of testing it in game.
- Releases: bump the version in `CMakeLists.txt` and `CHANGELOG.md`, then push a tag `v<version>`. CI attaches `Hitchrail-<version>.zip` to a GitHub release.

## Style

C++20, built with `-Wall -Wextra` and no warnings. No exceptions across the Script Hook boundary, never crash the game: log and carry on.
