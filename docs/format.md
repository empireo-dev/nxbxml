# Supported NeoX BXML layout

This documents the codec's observed wire layout. It is not a definition of
resource-specific semantics such as scene transforms or material parameters.
Values use little-endian encoding; counts and pool indexes marked `varuint`
are unsigned LEB128, bounded to uint32.

| Field | Encoding |
| --- | --- |
| Magic | `c1 59 41 0d` |
| Total file size | uint64, including the 12-byte header |
| Element-name pool | varuint count, then NUL-terminated byte strings |
| Attribute-name pool | varuint count, then NUL-terminated byte strings |
| Attribute-data offset | uint64, relative to byte 12 |
| Node count | varuint |
| Node metadata | For each node: varuint element-name index, varuint child count |
| Node payloads | For each node: attributes, then its own typed value |

Each attribute section starts with a varuint count. Each attribute contains a
varuint name-pool index followed by a typed value. The element's own value
immediately follows the attributes. Typed values begin with a one-byte tag:

| Tag | Payload | XML notation |
| --- | --- | --- |
| 0 | No payload | Empty value |
| 1 | NUL-terminated byte string | Text, or hexadecimal with type `1h` |
| 2 | int32 | Signed decimal |
| 3 | One byte | Decimal 0–255 |
| 4 | int32 | Signed decimal; distinct tag retained |
| 5 | IEEE-754 float32 | Round-trip decimal or `bits:HEX` |
| 6 | uint32 count, then float32 values | Whitespace-separated values |
| 7 | int64 | Signed decimal |
| 8 | int64 | Signed decimal; distinct tag retained |

The separate meanings of tags 2/4 and 7/8 are not assumed. Their width and
wire tag are preserved. Float formatting uses `max_digits10`; nonfinite values
use raw little-endian bits so NaN payloads are not normalized.

## Tree ordering

Node zero is the root. Start a child cursor at one. For each node in table
order, assign its `child_count` consecutive nodes at that cursor, then advance
the cursor. This is breadth-first ordering. A valid tree must assign every
non-root node exactly once, never assign a node to itself or an earlier node,
and stay within the node table. Duplicate attributes are rejected because XML
cannot represent them without changing the structure.

The writer creates deduplicated name pools in first-use order, writes the
breadth-first node metadata, and patches the relative payload offset and total
size after serialization. This can change binary bytes while preserving the
resource tree, types, and value payloads. No in-game loader acceptance or
visual equivalence is implied by a structural round trip.

## XML representation

The root declares `xmlns:nxb="urn:nxbxml:1"` and `nxb:version="1"`.
Reserved metadata attributes are:

| Attribute | Meaning |
| --- | --- |
| `nxb:types` | Space-separated `attribute-name=type` entries |
| `nxb:value` | Type of this element's own value |
| `nxb:text` | Explicit element value, separated from child indentation |

Names in `nxb:types` are the displayed XML names. Original names requiring
escaping become `_nxb_` followed by their raw hexadecimal bytes. Original names
already beginning with that prefix are also escaped, making the mapping
unambiguous. Unicode names allowed by XML 1.0 remain readable. Colons and
`xmlns` are escaped to avoid unintended namespace semantics.

String values containing invalid UTF-8 or XML-forbidden code points are emitted
as hex with type `1h`. This preserves legacy-encoded bytes without guessing a
locale. XML-special characters are escaped, and control whitespace uses numeric
character references. Elements with children or whitespace-only values use
`nxb:text`. No raw original binary blob is hidden in the XML; edits are packed
from the visible values and explicit types.

Plain XML has no format metadata. Its values are stored as strings, with no
numeric guessing. Whitespace-only indentation around children is ignored.
Comments/processing instructions are omitted. DTDs, custom entities, meaningful
text after children, and unsupported metadata are rejected.

## Evidence and boundaries

The reference is the existing Python `bxml_reference_reader.py` in the
preservation research tools. It supplies the name pools, node ordering, and
value-tag logic. Its earlier source attribution identifies NeoXtractor's BXML
decoder. The C++ implementation retains raw values rather than rounding floats
or decoding legacy strings heuristically.

The total-size and relative-offset interpretations were checked against 300
extracted model/material resources before implementing the writer. Strict
header checks, tree validation, and bounded reads extend the permissive parts
of the Python reader. Unknown trailing sections and other BXML variants are
not interpreted. Real-resource comparison results belong to explicit validation
reports, not assumptions about every game build or every resource extension.
