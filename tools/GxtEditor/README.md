# GXT Editor Native

Compact C++17 Windows desktop utility using FLTK.

- Vice City GXT: read and rebuild TABL/TKEY/TDAT tables, edit keys and text, add and delete entries.
- SCM/CLEO: raw hex editor with offsets and save-as. Opcode disassembly and recompilation are not included.
- IMG: GTA III/Vice City v1 paired IMG+DIR archives and San Andreas v2 archives; browse, import, replace, rename, delete, extract, rebuild.

IMG stores sector-sized entries, so extracted data can include padding. Keep backups before replacing game files.

## Build

Requires Visual Studio 2022, CMake 3.21+, and vcpkg.

    vcpkg install fltk:x64-windows-static
    cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static
    cmake --build build --config Release

FLTK and the MSVC runtime are statically linked. The release deliverable is one GxtEditor.exe without .NET or FLTK DLL dependencies.
