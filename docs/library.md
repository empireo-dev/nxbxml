# Library integration

## CMake

As a subproject:

```cmake
set(NXBXML_BUILD_APP OFF CACHE BOOL "" FORCE)
set(NXBXML_BUILD_SHARED OFF CACHE BOOL "" FORCE) # optional
add_subdirectory(path/to/nxbxml)
target_link_libraries(my_tool PRIVATE nxbxml::static)
```

Or consume an installed package:

```cmake
find_package(nxbxml CONFIG REQUIRED)
target_link_libraries(my_tool PRIVATE nxbxml::shared)
```

Both targets carry their public include directories and required compile
definitions. A shared-library consumer on Windows links the import library
and deploys the DLL. A static consumer compiling without CMake must define
`NXBXML_STATIC` before including the public headers.

## C++ memory interface

```cpp
#include <nxbxml/nxbxml.hpp>

std::string inspect(std::span<const std::uint8_t> source) {
    return nxbxml::unpack(source);
}

nxbxml::Bytes rebuild(std::string_view xml) {
    return nxbxml::pack(xml);
}
```

Inputs are borrowed only for the duration of the call. Outputs own their
memory. No API in the core performs file I/O or retains pointers to caller
buffers. Calls are independent and can run concurrently.

For direct editing, `read_bxml` returns a `Document` with typed nodes;
`write_bxml` accepts that document. `read_xml` and `write_xml` expose the same
model on the text side. Nodes are stored in breadth-first order, with each
node's child count identifying its contiguous children in that order.

`Value::data` contains the raw little-endian wire payload. Strings omit the
terminating NUL; float arrays omit the uint32 element count. Keeping payloads
as bytes preserves NaN payloads and string encodings without reinterpretation.
Every writer validates names, value sizes, duplicate attributes, and tree
structure before serialization. Pool order is rebuilt from first occurrence.

`Limits` controls input/output bytes, node count, and tree depth. Defaults are
256 MiB input, 512 MiB output, one million nodes, and depth 256. TinyXML2 also
has its own compiled XML depth ceiling (500). These are format/resource bounds,
not a promise that peak process memory equals the input limit; parsed trees,
name pools, and output coexist during conversion.

Malformed input raises `nxbxml::Error`. Allocation failures can raise
`std::bad_alloc`. A C++ shared-library consumer must use an ABI-compatible
compiler, standard library, and runtime. Use the C ABI across other boundaries.

## C ABI

```c
#include <nxbxml/nxbxml.h>

int convert(const char* xml, size_t length) {
    nxbxml_buffer binary = {0};
    char* error = NULL;
    int status = nxbxml_pack(xml, length, &binary, &error);
    if (status == 0) {
        /* Consume binary.data[0 .. binary.size) here, entirely in memory. */
    }
    nxbxml_free(binary.data);
    nxbxml_free(error);
    return status;
}
```

`nxbxml_unpack(data, size, plain_xml, &output, &error)` produces XML;
`nxbxml_pack(xml, size, &output, &error)` produces BXML. `plain_xml=0` retains
type metadata; nonzero requests plain XML. These functions use default limits.

They return `0` on success and `1` on failure. Pass an empty output structure;
the function resets it before conversion. Release previous output before
reusing the structure. On failure no result buffer is returned. The optional
error pointer receives a NUL-terminated diagnostic; it can remain null if
allocation itself fails. XML output has an extra NUL terminator excluded from
`size`. Always use `size` for binary output.

Free both output and error allocations with **`nxbxml_free` from the same
library**. Never use the caller's `free`, `delete`, or another DLL's allocator.
`nxbxml_free(NULL)` is valid. `nxbxml_version()` returns a borrowed static string.
Exceptions are caught inside the C ABI. No STL objects or allocator ownership
cross that boundary.
