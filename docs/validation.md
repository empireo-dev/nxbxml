# Validation — 8 December 2026

Version 0.1.0 was built with CMake/Ninja and MSVC 19.51.36260.0, x64 Release.
This is a serialization and library-integration check. The game was not run,
and no claim of native loader acceptance for edited files is made.

## Native and integration checks

| Configuration | Result |
| --- | --- |
| CLI + static + shared build | 4/4 CTest tests passed: codec, C static consumer, C shared consumer, CLI |
| Shared-only build, no CLI/static target | 2/2 CTest tests passed: complete codec suite and C shared consumer |
| Installed CMake package | 2/2 external C++ consumers passed, one static and one shared |
| Embedded `add_subdirectory`, static only | External C++ consumer passed |

The codec suite includes an independently specified minimal binary fixture,
all nine supported wire tags, 2,000 deterministic float bit patterns, null and
empty values, non-UTF-8 string bytes, names invalid in ordinary XML, typed XML
edits, malformed headers/offsets/indexes/trees, truncated files, and configured
size/depth limits. C++ consumers check returned-object ownership and catching
the public exception across the DLL boundary. C consumers allocate and release
results through the C ABI. CLI checks cover binary streams, Unicode filenames,
same-file protection, and overwrite behavior.

## Real-resource comparison

`tests/compare_reference.py` selected 500 BXML files deterministically across
the supplied extracted-resource tree. Each was processed in memory through the
shared library:

1. Decode original bytes with the Python reference reader.
2. Convert original BXML to annotated XML using the C++ DLL.
3. Independently parse the XML with Python's XML parser.
4. Pack the XML with the DLL and decode the result with the Python reader.
5. Compare node trees and separately compare exact type tags and payload bytes.
6. Check that unpacking the rebuilt binary produces the same XML.

| Extension | Passed |
| --- | --- |
| `.gim` | 100/100 |
| `.mtg` | 100/100 |
| `.scn` | 100/100 |
| `.scnex` | 100/100 |
| `.sfx` | 100/100 |
| **Total** | **500/500** |

All sampled trees, attribute order, type tags, and value payloads matched.
None of the regenerated files were byte-identical: the writer canonically
rebuilds the name pools. This is expected and is not hidden by the comparison.

The report's ordered source-set fingerprint is
`5cda2c0e5680eaa06a54a5c54b17838f195a1b5166bb8ac00a031d592c45cd11`.
The local machine-readable report is `out/reference-500.json`; build output is
not distributed as source. Original resource bytes are not bundled.

## Limits of this validation

Linux and macOS builds have not been executed in this pass. The build files
support those platforms, but Windows is the tested platform. Coverage of five
resource extensions does not establish support for every NeoX format version.
Unknown typed values, trailing sections, and header variants are rejected.
