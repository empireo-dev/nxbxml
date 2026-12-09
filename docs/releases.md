# Releases

GitHub version tags such as `v0.1` build and publish a Windows x64 SDK using
CMake, Ninja, and MSVC on Windows Server 2022. The workflow follows the sibling
projects' tag-triggered build/test/package/publish convention. A manual Actions
run validates a development package without publishing a release.

## Download and use

Each release has one SDK ZIP, `nxbxml-win-x64-<version>.zip`, plus
`SHA256SUMS.txt`. Extract the ZIP, keeping its directories together:

| Path in the extracted SDK | Contents |
| --- | --- |
| `bin/nxbxml.exe` | Standalone codec CLI |
| `bin/nxbxml.dll` | Shared codec |
| `lib/nxbxml_static.lib` | Static codec and bundled XML parser |
| `lib/nxbxml.lib` | Import library for the DLL |
| `include/nxbxml/` | Public C and C++ headers |
| `lib/cmake/nxbxml/` | Relocatable CMake package and both imported targets |
| `README.md`, `BUILDING.md`, `USAGE.md`, `docs/` | User and integration documentation |
| `LICENSE` | Project license |
| `share/nxbxml/TinyXML2-LICENSE.txt` | Bundled dependency license |
| `lib/README.md`, `lib/SHA256SUMS` | Dependency provenance and source hashes |

Run `bin/nxbxml.exe --help` or add `bin` to PATH. The app links the codec
statically and does not need `nxbxml.dll`. Release binaries use the dynamic
MSVC runtime (`/MD`); the Microsoft Visual C++ x64 runtime is required.
The SDK is for Release-mode x64 consumers with a compatible MSVC toolchain
and runtime. The C++ API requires C++20. Use the C ABI across other toolchains.

For a CMake consumer, set `CMAKE_PREFIX_PATH` to the extracted SDK root, call
`find_package(nxbxml CONFIG REQUIRED)`, and link `nxbxml::static` or
`nxbxml::shared`. Programs using the shared target must deploy `bin/nxbxml.dll`.
[Library integration and ownership](library.md) describes both interfaces.
The complete source, including the vendored dependency, is available from
the release tag's GitHub source archives.

## Build and verify locally

Use an x64 Visual Studio developer shell with CMake 3.25+, Ninja, and Python 3:

```text
cmake --preset release-win
cmake --build --preset release-win --parallel 4
ctest --preset release-win
python tools/package_release.py v0.1
```

The release preset uses `out/release-win`, separate from ordinary development
builds, and enables the CLI, both libraries, and tests. The tag's numeric
version must match `project(... VERSION ...)`; `v0.1` matches `0.1.0`.
Omit the script's tag for a `<project-version>-dev` package.

Packaging runs `cmake --install` into a fresh directory, checks the required
files and x64 PE headers, and creates the ZIP. It then extracts that ZIP to a
new path containing spaces, runs the CLI tests, and builds/runs the existing
external C++ consumers against both installed CMake targets. Only after those
checks pass are the ZIP and its SHA-256 checksum placed in
`out/release-win/release-assets/`. Test executables, build trees, and game
resources are not included.

## Publish a version

Commit and push the release setup, then push an annotated version tag. The tag
message supplies release notes. The workflow publishes only after all build,
CTest, and extracted-package checks pass, and checks the archive checksum
again before uploading. Publication can be retried by rerunning the workflow;
it replaces the same release assets. Tags containing a hyphen are prereleases.
