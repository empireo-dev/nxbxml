# Using nxbxml

```text
nxbxml unpack INPUT OUTPUT [--plain] [--force]
nxbxml pack INPUT OUTPUT [--force]
nxbxml --help
nxbxml --version
```

`unpack` reads NeoX BXML and writes UTF-8 XML. `pack` reads UTF-8 XML and writes
NeoX BXML. Extensions are arbitrary; a rebuilt model can still be called
`model.gim`. This tool does not open archives or resolve resource dependencies.

Existing output files are refused unless `--force` is supplied. Input and
output must be different files, even with `--force`. Conversion finishes in
memory before an output file is opened, so invalid input cannot truncate an
existing output. An I/O failure during writing can leave a partial output file.
Output directories must already exist.

`-` selects stdin or stdout. Streams are binary-safe, including on Windows.
Use a shell that preserves binary pipelines when connecting stdout to another
program; direct filename conversion avoids shell-specific transformations.
Diagnostics go to stderr. The CLI reads at most 256 MiB and produces at most
512 MiB; the C++ API lets callers configure limits.

## Editing and preserving types

Ordinary XML carries text. BXML distinguishes strings, nulls, bytes, integer
tags, float32 values, and float arrays. Default output includes an `nxb`
namespace containing conversion metadata:

```xml
<Model xmlns:nxb="urn:nxbxml:1" nxb:version="1"
       Name="wizard" Scale="1 1 1"
       nxb:types="Name=1 Scale=6" nxb:value="1" />
```

Edit `Name` or the three values in `Scale` normally. Keep `nxb:types` so the
packer knows that `Name` is a string and `Scale` is a float array. Type entries
are matched by attribute name, not attribute order. Update the entry when
renaming an attribute; remove it when deleting the attribute. Newly added
attributes without an entry are stored as strings. To create a numeric
attribute, add the corresponding type entry explicitly.

`nxb:value` is the element's own value type. Leaf values normally appear as
element text. `nxb:text` carries a value when the element also has children or
the value is whitespace-only, keeping it independent of pretty-printing.

Plain XML input is accepted without annotations. Attribute and element values
become BXML strings, including numeric-looking strings such as `001`. No types
are guessed. Empty elements have empty string values. Prefix text before
children is representable; meaningful text after a child is rejected because
BXML has a single node value rather than arbitrary mixed content.

## Plain output

```text
nxbxml unpack model.gim readable.xml --plain
```

This produces the resource tree without type metadata. Use it for inspection
or tools that require ordinary resource XML. It cannot retain the original
binary types when repacked. Plain output rejects names and string bytes that
cannot be represented faithfully in XML; annotated output can preserve them.

## Special values

- Float arrays use whitespace-separated float values.
- Finite float32 values use sufficient decimal precision to recover every bit,
  including negative zero. Nonfinite floats use `bits:` followed by eight hex
  digits representing their four little-endian bytes.
- Type `1h` stores a string as hexadecimal bytes when it contains invalid UTF-8
  or XML-forbidden characters. No character encoding is guessed.
- Names invalid in XML, namespace-like names, and names starting with `_nxb_`
  are escaped as `_nxb_` plus the original name bytes in hexadecimal.
- XML escaping handles quotes, ampersands, angle brackets, and control
  whitespace. DTDs and external/custom entities are unsupported. Comments and
  processing instructions are not represented in BXML.

[Full type table and wire layout](docs/format.md)

Exit status is `0` for success, `1` for conversion or I/O errors, and `2` for
invalid command-line arguments.
