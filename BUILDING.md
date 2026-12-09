# Building nxbxml

Use CMake 3.25 or newer, Ninja, and a C++20 compiler with floating-point
`std::from_chars`/`std::to_chars` support. The local Windows build uses MSVC.
GCC 13+ or Clang 17+ with a suitable standard library are reasonable Unix
toolchains; platform validation is recorded separately from build support.
Python 3 is optional and only used for CLI/reference tests. It is not needed
by the app or either library.

All dependencies are vendored under `lib/`. No configure-time network access
is required.

## Windows

Install Visual Studio or Build Tools with **Desktop development with C++**,
the Windows SDK, CMake, and Ninja. Open an **x64 Native Tools** shell, or start
the developer environment from PowerShell. For example:

```powershell
& 'C:/Program Files/Microsoft Visual Studio/18/Community/Common7/Tools/Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
cmake --preset build-win
cmake --build --preset build-win --parallel 4
```

Adjust the Visual Studio path to your installed version. Build presets expect
`cl` to be available in that shell. The default compiler runtime is retained
so library consumers can use the same toolchain settings.

## Linux and macOS

With a suitable compiler, CMake, and Ninja on PATH:

```sh
cmake --preset build
cmake --build --preset build --parallel 4
```

The shared-library output uses the platform extension (`.so` or `.dylib`);
the static library is `libnxbxml_static.a`.

## Presets and options

| Preset | Configuration | Build directory | Output directory |
| --- | --- | --- | --- |
| `build` | Release, Unix | `out/build` | `out/bin` |
| `build-debug` | Debug, Unix | `out/build-debug` | `out/bin-debug` |
| `build-win` | Release, Windows | `out/build-win` | `out/bin-win` |
| `build-win-debug` | Debug, Windows | `out/build-win-debug` | `out/bin-win-debug` |
| `release-win` | Release, Windows, all targets and tests | `out/release-win` | `out/release-win/bin` |

| CMake option | Default | Purpose |
| --- | --- | --- |
| `NXBXML_BUILD_APP` | ON standalone; OFF as a subproject | Build CLI; requires static library |
| `NXBXML_BUILD_STATIC` | ON | Build `nxbxml::static` |
| `NXBXML_BUILD_SHARED` | ON | Build `nxbxml::shared` |
| `NXBXML_BUILD_TESTS` | OFF | Build and register tests |
| `NXBXML_BIN_DIR` | Derived from build directory | Standalone output location |

At least one library must be enabled. The parent project controls output and
runtime settings when using `add_subdirectory`. For a shared-only build:

```text
cmake --preset build-win -DNXBXML_BUILD_APP=OFF -DNXBXML_BUILD_STATIC=OFF
cmake --build --preset build-win
```

Use a separate build directory or re-enable these options to restore the CLI.

## Tests

```text
cmake --preset build-win -DNXBXML_BUILD_TESTS=ON
cmake --build --preset build-win
ctest --preset build-win
```

The native suite covers every supported value tag, exact float bits, raw string
bytes, escaped names, malformed inputs, limits, and XML edits. Separate C
programs consume the static and shared libraries. When Python is available,
CTest also checks CLI streams, Unicode filenames, and output protection.

The optional reference comparison uses extracted resources supplied separately.
All conversions happen through the shared library in memory. The input tree is
read only; the report must be a new file:

```text
python tests/compare_reference.py --library out/bin-win/nxbxml.dll --reference PATH/bxml_reference_reader.py --resources PATH/res --samples 500 --report out/reference.json
```

It compares rebuilt trees with the Python reader, separately checks exact wire
tags and payload bytes, and parses the generated XML with Python's XML parser.
The source files remain outside the repository.

## Install for other projects

```text
cmake --install out/build-win --prefix out/install
```

This installs public headers, enabled libraries, the CLI if enabled, a CMake
package, documentation, the project license, and the dependency license. Consumers use
`find_package(nxbxml CONFIG REQUIRED)` and link `nxbxml::static` or
`nxbxml::shared`. Add the install prefix to `CMAKE_PREFIX_PATH`.

On Windows, deploy `nxbxml.dll` with programs that use the shared target.
Use compatible architectures, compiler runtimes, and build configurations.
For a boundary between different languages or toolchains use the C ABI.

## Release package

See [release packaging and publication](docs/releases.md) for the Windows x64
ZIP workflow and local archive validation commands.
