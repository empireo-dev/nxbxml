#pragma once
#include "export.h"
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace nxbxml {
using Bytes = std::vector<std::uint8_t>;

// Preserve the wire tags: the distinct integer tags are not interchangeable.
enum class Type : std::uint8_t {
    null = 0, string = 1, int32 = 2, byte = 3, int32_alt = 4,
    float32 = 5, float32_array = 6, int64 = 7, int64_alt = 8
};

// Raw little-endian payload, excluding the string NUL or array length prefix.
// This keeps all float bits and non-UTF-8 strings intact.
struct Value {
    Type type = Type::string;
    Bytes data;
    bool operator==(const Value&) const = default;
};
struct Attribute {
    std::string name;
    Value value;
    bool operator==(const Attribute&) const = default;
};
struct Node {
    std::string name;
    std::vector<Attribute> attributes;
    Value value;
    std::uint32_t child_count = 0;
    bool operator==(const Node&) const = default;
};
// Breadth-first node order. Each node owns the next unassigned child range.
struct Document {
    std::vector<Node> nodes;
    bool operator==(const Document&) const = default;
};
struct Limits {
    std::size_t max_input_bytes = 256u * 1024u * 1024u;
    std::size_t max_output_bytes = 512u * 1024u * 1024u;
    std::size_t max_nodes = 1'000'000;
    std::size_t max_depth = 256;
};
struct XmlOptions {
    // Plain XML omits wire types. Repacking plain XML stores strings.
    bool plain = false;
};
class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// All operations are synchronous, reentrant and memory-only. Inputs are borrowed
// for the duration of the call; returned objects own their storage. Errors throw.
NXBXML_API Document read_bxml(std::span<const std::uint8_t> input, const Limits& limits = {});
NXBXML_API Bytes write_bxml(const Document& document, const Limits& limits = {});
NXBXML_API Document read_xml(std::string_view input, const Limits& limits = {});
NXBXML_API std::string write_xml(const Document& document, const XmlOptions& options = {}, const Limits& limits = {});
NXBXML_API std::string unpack(std::span<const std::uint8_t> input, const XmlOptions& options = {}, const Limits& limits = {});
NXBXML_API Bytes pack(std::string_view input, const Limits& limits = {});
} // namespace nxbxml
