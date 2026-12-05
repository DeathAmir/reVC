# GXT Editor

A standalone Windows desktop utility with one interface for three GTA file types.

- GXT: Vice City / GTA III table browsing, search, text editing, adding and deleting keys, and save-as.
- SCM / CS: paged 16-byte raw hex editor, ASCII preview, byte editing, hex sequence search, and save-as.
- IMG: GTA III / Vice City v1 (.img + .dir) and San Andreas v2 archives; browse, import, replace, rename, delete, extract, and rebuild.

SCM editing in this release is a raw binary/hex editor. It does not yet disassemble or compile opcodes or provide a Sanny Builder-style source editor. Back up scripts before editing.

IMG rebuild writes a new archive. For v1, the matching .dir is generated beside the output .img. IMG entry names are limited to 23 characters.

## Build

Requires Windows and the .NET 10 SDK.

Restore: dotnet restore tools/GxtEditor/GxtEditor.csproj

Publish: dotnet publish tools/GxtEditor/GxtEditor.csproj -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true

GXT and IMG parsing use the MIT-licensed Gexter and GtaImg libraries. See THIRD_PARTY_NOTICES.md.
