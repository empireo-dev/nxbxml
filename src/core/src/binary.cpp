#include "internal.hpp"
#include <unordered_map>

namespace nxbxml {
namespace {
constexpr std::uint32_t magic = 0x0d4159c1;
class Reader {
public:
    std::span<const std::uint8_t> bytes;
    std::size_t pos = 0;
    explicit Reader(std::span<const std::uint8_t> input) : bytes(input) {}
    std::span<const std::uint8_t> take(std::size_t count) {
        detail::require(count <= bytes.size() - pos, "Truncated BXML at byte " + std::to_string(pos));
        auto result = bytes.subspan(pos, count); pos += count; return result;
    }
    std::uint64_t number(std::size_t count) { return detail::integer(take(count)); }
    std::uint32_t varint() {
        std::uint32_t value = 0;
        for (unsigned shift = 0; shift < 35; shift += 7) {
            auto byte = number(1);
            detail::require(shift < 28 || byte <= 15, "BXML varint exceeds uint32");
            value |= static_cast<std::uint32_t>(byte & 127) << shift;
            if (!(byte & 128)) return value;
        }
        throw Error("Overlong BXML varint");
    }
    std::string string() {
        auto start = pos;
        while (pos < bytes.size() && bytes[pos]) ++pos;
        detail::require(pos < bytes.size(), "Unterminated BXML string");
        auto result = detail::bytes_string(bytes.subspan(start, pos - start)); ++pos; return result;
    }
    std::vector<std::string> pool(const Limits& limits) {
        auto count = varint();
        detail::require(count <= limits.max_nodes && count <= bytes.size() - pos, "BXML name pool exceeds limit");
        std::vector<std::string> result; result.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) result.push_back(string());
        return result;
    }
    Value value() {
        Value result; result.type = static_cast<Type>(number(1));
        std::size_t count = 0;
        switch (result.type) {
        case Type::null: break;
        case Type::string: {
            auto text = string(); result.data.assign(text.begin(), text.end()); return result;
        }
        case Type::byte: count = 1; break;
        case Type::int32: case Type::int32_alt: case Type::float32: count = 4; break;
        case Type::int64: case Type::int64_alt: count = 8; break;
        case Type::float32_array: {
            auto length = number(4);
            detail::require(length <= (bytes.size() - pos) / 4, "Truncated BXML float array");
            count = static_cast<std::size_t>(length) * 4; break;
        }
        default: throw Error("Unsupported BXML value tag at byte " + std::to_string(pos - 1));
        }
        auto data = take(count); result.data.assign(data.begin(), data.end()); return result;
    }
};
class Writer {
public:
    Bytes bytes;
    const Limits& limits;
    explicit Writer(const Limits& bounds) : limits(bounds) {}
    void append(std::span<const std::uint8_t> data) {
        detail::require(data.size() <= limits.max_output_bytes - bytes.size(), "BXML output exceeds byte limit");
        bytes.insert(bytes.end(), data.begin(), data.end());
    }
    void number(std::uint64_t value, std::size_t width) { append(detail::little_endian(value, width)); }
    void varint(std::size_t value) {
        detail::require(value <= UINT32_MAX, "BXML count exceeds uint32");
        do {
            auto byte = static_cast<std::uint8_t>(value & 127); value >>= 7;
            number(byte | (value ? 128u : 0u), 1);
        } while (value);
    }
    void string(std::string_view text) { append(detail::as_bytes(text)); number(0, 1); }
    void patch(std::size_t offset, std::uint64_t value) {
        auto data = detail::little_endian(value, 8); std::copy(data.begin(), data.end(), bytes.begin() + offset);
    }
    void value(const Value& v) {
        number(static_cast<std::uint8_t>(v.type), 1);
        if (v.type == Type::float32_array) number(v.data.size() / 4, 4);
        append(v.data);
        if (v.type == Type::string) number(0, 1);
    }
};
struct Pool {
    std::vector<std::string> names;
    std::unordered_map<std::string, std::size_t> indices;
    void add(const std::string& name) {
        if (indices.emplace(name, names.size()).second) names.push_back(name);
    }
    void write(Writer& writer) const {
        writer.varint(names.size()); for (const auto& name : names) writer.string(name);
    }
};
}

Document read_bxml(std::span<const std::uint8_t> input, const Limits& limits) {
    detail::require(input.size() <= limits.max_input_bytes, "BXML input exceeds byte limit");
    Reader reader(input);
    detail::require(reader.number(4) == magic, "Not NeoX BXML (wrong magic)");
    detail::require(reader.number(8) == input.size(), "BXML header size does not match input length");
    auto tags = reader.pool(limits); auto attributes = reader.pool(limits);
    auto offset = reader.number(8); auto count = reader.varint();
    detail::require(count && count <= limits.max_nodes && count <= (input.size() - reader.pos) / 2,
                    "Invalid BXML node count or node limit exceeded");
    Document result; result.nodes.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        auto tag = reader.varint(); auto children = reader.varint();
        detail::require(tag < tags.size(), "BXML tag pool index out of bounds");
        result.nodes.push_back({tags[tag], {}, {}, children});
    }
    detail::require(offset == reader.pos - 12, "BXML attribute-data offset does not match metadata boundary");
    for (auto& node : result.nodes) {
        auto attr_count = reader.varint();
        detail::require(attr_count <= attributes.size() && attr_count <= (input.size() - reader.pos) / 2,
                        "Invalid BXML attribute count");
        node.attributes.reserve(attr_count);
        for (std::uint32_t i = 0; i < attr_count; ++i) {
            auto key = reader.varint();
            detail::require(key < attributes.size(), "BXML attribute pool index out of bounds");
            node.attributes.push_back({attributes[key], reader.value()});
        }
        node.value = reader.value();
    }
    detail::require(reader.pos == input.size(), "Unsupported trailing data after BXML tree");
    detail::validate_document(result, limits);
    return result;
}

Bytes write_bxml(const Document& document, const Limits& limits) {
    detail::validate_document(document, limits);
    Pool tags, attributes;
    for (const auto& node : document.nodes) {
        tags.add(node.name);
        for (const auto& attr : node.attributes) attributes.add(attr.name);
    }
    Writer writer(limits);
    writer.number(magic, 4); writer.number(0, 8);
    tags.write(writer); attributes.write(writer);
    auto offset_position = writer.bytes.size(); writer.number(0, 8);
    writer.varint(document.nodes.size());
    for (const auto& node : document.nodes) {
        writer.varint(tags.indices.at(node.name)); writer.varint(node.child_count);
    }
    writer.patch(offset_position, writer.bytes.size() - 12);
    for (const auto& node : document.nodes) {
        writer.varint(node.attributes.size());
        for (const auto& attr : node.attributes) {
            writer.varint(attributes.indices.at(attr.name)); writer.value(attr.value);
        }
        writer.value(node.value);
    }
    writer.patch(4, writer.bytes.size());
    return std::move(writer.bytes);
}

std::string unpack(std::span<const std::uint8_t> input, const XmlOptions& options, const Limits& limits) {
    return write_xml(read_bxml(input, limits), options, limits);
}
Bytes pack(std::string_view input, const Limits& limits) {
    return write_bxml(read_xml(input, limits), limits);
}
} // namespace nxbxml
