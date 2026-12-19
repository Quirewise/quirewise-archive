# Quirewise Archive

Archive container provider for Quirewise: ZIP, TAR, 7z and RAR readers.

CMake target: `Quirewise::Archive`
Public provider header: `quirewise/archive/archive.h`
Public ZIP/TAR reader API: `quirewise/archive/archive_reader.h`
Public RAR/7z reader APIs: `quirewise/archive/rar.h`, `quirewise/archive/seven_zip.h`

## Build

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DQUIREWISE_CORE_SOURCE_DIR=../quirewise-core `
  -DQUIREWISE_BASE_SOURCE_DIR=../quirewise-base
cmake --build build
ctest --test-dir build --output-on-failure
```

Part of the Quirewise 15-package source tree. See the workspace README for the full build and release instructions.
