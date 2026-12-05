# GXT Editor

A lightweight C++17 Windows modding utility using Dear ImGui, Win32 and Direct3D 11. The UI is custom-drawn, borderless and does not use native Win32 buttons, tabs or edit controls.

- GXT: browse tables, edit keys/text, add/delete entries and save.
- SCM/CLEO: raw hex editor with offsets; no opcode disassembly.
- IMG: v1 IMG+DIR and v2 archives; browse, import, replace, rename, delete, extract and rebuild.
- Builds x86 and x64 standalone EXEs with the static MSVC runtime.
- Uses the installed Segoe UI and Consolas fonts with built-in fallback. Dear ImGui is fetched at configure time; no FLTK, Qt, WebView or .NET runtime.

IMG entries are sector-sized, so extracted files can include padding. Keep backups before replacing game files.

## Build

Requires Visual Studio 2022 and CMake 3.21+.

    cmake -S . -B build -A x64
    cmake --build build --config Release
