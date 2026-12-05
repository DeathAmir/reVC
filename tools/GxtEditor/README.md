# GXT Editor Native

Lightweight C++17 Windows desktop utility built directly on the Win32 API and Windows common controls. No FLTK, Qt, WebView, .NET, vcpkg, or third-party runtime DLLs.

- Vice City GXT: read and rebuild TABL/TKEY/TDAT tables, edit keys and text, add and delete entries.
- SCM/CLEO: raw hex editor with offsets and save-as. Opcode disassembly and recompilation are not included.
- IMG: GTA III/Vice City v1 paired IMG+DIR archives and San Andreas v2 archives; browse, import, replace, delete, extract, rebuild.
- Builds x86 and x64 standalone EXEs using the Windows SDK and Visual Studio.

IMG entries are sector-sized, so extracted files can include padding. Keep backups before replacing game files.

## Build

Requires Visual Studio 2022 and CMake 3.21+.

    cmake -S . -B build -A x64
    cmake --build build --config Release
