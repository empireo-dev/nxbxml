# nxbxml

C++ codec for NeoX binary XML (BXML). Converts resource descriptions such as
`.scn`, `.gim`, and `.mtg` between their binary representation and editable XML.
Input extensions do not determine the format; BXML is identified by its header.

Build it as a standalone command-line app, a static library, a shared library,
or any supported combination. Both library interfaces convert entirely in
memory: no temporary files, filesystem access, or game runtime are required.

```text
nxbxml unpack model.gim model.xml
nxbxml pack model.xml rebuilt.gim
nxbxml unpack model.gim view.xml --plain
```

Default XML output includes annotations that preserve BXML's value types,
float32 bits, and strings that cannot be represented directly in XML. Values
and resource references remain readable and editable. `--plain` omits these
annotations for inspection; packing plain XML stores values as strings.
[Conversion options and XML editing](USAGE.md)

Packing rebuilds the name pools and offsets. The tree, attribute order, wire
types, and value payloads survive an unedited annotated-XML round trip; source
pool order and byte-for-byte binary identity are not promised. Unknown value
tags, inconsistent headers, trailing data, and malformed trees are rejected.
The tool handles binary XML serialization, not meshes, texture decoding,
archive extraction, encryption, or resource-specific interpretation.

## Downloads

[GitHub releases](https://github.com/empireo-dev/nxbxml/releases) provide a
Windows x64 ZIP with the CLI, static/shared libraries, public headers, CMake
package, documentation, and licenses. See [release contents and use](docs/releases.md)
for the package layout and runtime requirements.

## Build

Requires a C++20 compiler, CMake 3.25+, and Ninja. The XML parser is bundled;
configuration and compilation require no downloads.

```text
cmake --preset build-win
cmake --build --preset build-win
```

On Windows, run these in an x64 Visual Studio developer shell. On Linux or
macOS use the `build` preset. Windows outputs:

| Output | Purpose |
| --- | --- |
| `out/bin-win/nxbxml.exe` | CLI; links the codec and XML parser statically |
| `out/bin-win/nxbxml_static.lib` | Static library |
| `out/bin-win/nxbxml.dll` | Shared library |
| `out/bin-win/nxbxml.lib` | Import library for the DLL |

The app does not need `nxbxml.dll` beside it. Compiler runtime requirements
follow the selected toolchain, including the Visual C++ runtime for the default
MSVC build. [Build options, installation, and tests](BUILDING.md)

## In-memory C++ API

```cpp
#include <nxbxml/nxbxml.hpp>

// source_bytes is a std::vector<std::uint8_t> or compatible contiguous buffer.
std::string xml = nxbxml::unpack(source_bytes);
nxbxml::Bytes rebuilt = nxbxml::pack(xml);
```

The structured API also exposes `read_bxml`, `write_bxml`, `read_xml`, and
`write_xml` for working directly with typed nodes. A C ABI provides buffer
conversion and library-owned memory release for DLL consumers and other
languages. [Library integration and ownership](docs/library.md)

## Project layout

| Path | Responsibility |
| --- | --- |
| `src/core/include/nxbxml/` | Public C++ model/API and C ABI |
| `src/core/src/binary.cpp` | BXML reader and writer |
| `src/core/src/xml.cpp` | XML conversion and type annotations |
| `src/core/src/value.cpp` | Value conversion, validation, and text encoding |
| `src/core/src/c_api.cpp` | C ABI and allocation ownership |
| `src/nxbxml/` | CLI arguments, files, and standard streams |
| `lib/` | Bundled TinyXML2 sources and license |
| `tests/` | Native tests, C consumers, CLI and reference comparisons |
| `cmake/` | Installed CMake package configuration |
| `out/` | Build trees, binaries, and local validation output; ignored by Git |

## Format and provenance

The binary reader follows the existing preservation project's Python
`bxml_reference_reader.py`, whose provenance refers to NeoXtractor's BXML
decoder. The writer uses the same node/value layout and reconstructs size and
offset fields checked against extracted resources. No game resources are
bundled in this project.

[Binary layout and XML representation](docs/format.md) describes the supported
format and its evidence limits. [Validation results](docs/validation.md) record
the Windows builds, library integration checks, and 500-resource comparison.
The third-party XML parser is
[TinyXML2 11.0.0](https://github.com/leethomason/tinyxml2/tree/11.0.0), under its
included zlib license; [dependency provenance](lib/README.md) records hashes.
