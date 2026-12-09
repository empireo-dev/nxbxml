#include "internal.hpp"
#include <bit>
#include <charconv>
#include <cmath>
#include <sstream>

namespace nxbxml::detail {
void validate_value(const Value& value) {
    const auto size = value.data.size();
    switch (value.type) {
    case Type::null: require(size == 0, "Null value has a payload"); break;
    case Type::string:
        require(std::find(value.data.begin(), value.data.end(), 0) == value.data.end(), "BXML string contains NUL"); break;
    case Type::byte: require(size == 1, "Byte value must have one byte"); break;
    case Type::int32: case Type::int32_alt: case Type::float32:
        require(size == 4, "32-bit value must have four bytes"); break;
    case Type::int64: case Type::int64_alt:
        require(size == 8, "64-bit value must have eight bytes"); break;
    case Type::float32_array:
        require(size % 4 == 0 && size / 4 <= UINT32_MAX, "Invalid float array payload"); break;
    default: throw Error("Unsupported value type");
    }
}

std::vector<std::size_t> validate_document(const Document& document, const Limits& limits) {
    const auto count = document.nodes.size();
    require(count && count <= limits.max_nodes && count <= UINT32_MAX, "Document node count exceeds limits or is empty");
    std::vector<std::size_t> starts(count), depths(count, 1);
    std::size_t cursor = 1;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& node = document.nodes[i];
        require(cursor > i, "Disconnected or cyclic BXML tree");
        require(depths[i] <= limits.max_depth, "Tree depth exceeds limit");
        require(!node.name.empty() && !has_nul(node.name), "Empty node name or embedded NUL");
        require(node.child_count <= count - cursor, "BXML child range exceeds node table");
        starts[i] = cursor;
        for (std::size_t child = cursor; child < cursor + node.child_count; ++child) depths[child] = depths[i] + 1;
        cursor += node.child_count;
        std::unordered_set<std::string_view> names;
        for (const auto& attr : node.attributes) {
            require(!attr.name.empty() && !has_nul(attr.name), "Empty attribute name or embedded NUL");
            require(names.insert(attr.name).second, "Duplicate attribute name");
            validate_value(attr.value);
        }
        validate_value(node.value);
    }
    require(cursor == count, "Disconnected BXML node table");
    return starts;
}

std::string hex(std::span<const std::uint8_t> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result; result.reserve(bytes.size() * 2);
    for (auto byte : bytes) { result += digits[byte >> 4]; result += digits[byte & 15]; }
    return result;
}
Bytes unhex(std::string_view text) {
    require(text.size() % 2 == 0, "Odd-length hexadecimal payload");
    auto digit = [](char c) -> unsigned {
        if (c >= '0' && c <= '9') return static_cast<unsigned>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<unsigned>(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return static_cast<unsigned>(c - 'A' + 10);
        throw Error("Invalid hexadecimal payload");
    };
    Bytes result; result.reserve(text.size() / 2);
    for (std::size_t i = 0; i < text.size(); i += 2) result.push_back(static_cast<std::uint8_t>((digit(text[i]) << 4) | digit(text[i+1])));
    return result;
}

namespace {
bool next_codepoint(std::string_view text, std::size_t& pos, std::uint32_t& cp) {
    auto first = static_cast<unsigned char>(text[pos++]);
    if (first < 128) { cp = first; return true; }
    unsigned count; std::uint32_t minimum;
    if (first >= 0xc2 && first <= 0xdf) { count = 1; minimum = 0x80; cp = first & 31; }
    else if (first >= 0xe0 && first <= 0xef) { count = 2; minimum = 0x800; cp = first & 15; }
    else if (first >= 0xf0 && first <= 0xf4) { count = 3; minimum = 0x10000; cp = first & 7; }
    else return false;
    if (count > text.size() - pos) return false;
    while (count--) {
        auto c = static_cast<unsigned char>(text[pos++]);
        if ((c & 0xc0) != 0x80) return false;
        cp = (cp << 6) | (c & 63);
    }
    return cp >= minimum && cp <= 0x10ffff && !(cp >= 0xd800 && cp <= 0xdfff);
}
bool name_start(std::uint32_t c) {
    return c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= 0xc0 && c <= 0xd6) || (c >= 0xd8 && c <= 0xf6) ||
        (c >= 0xf8 && c <= 0x2ff) || (c >= 0x370 && c <= 0x37d) ||
        (c >= 0x37f && c <= 0x1fff) || (c >= 0x200c && c <= 0x200d) ||
        (c >= 0x2070 && c <= 0x218f) || (c >= 0x2c00 && c <= 0x2fef) ||
        (c >= 0x3001 && c <= 0xd7ff) || (c >= 0xf900 && c <= 0xfdcf) ||
        (c >= 0xfdf0 && c <= 0xfffd) || (c >= 0x10000 && c <= 0xeffff);
}
template<class T> T parse_number(std::string_view text) {
    T value{};
    auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    require(result.ec == std::errc{} && result.ptr == text.data() + text.size(), "Invalid or out-of-range numeric value: " + std::string(text));
    return value;
}
std::string float_text(std::span<const std::uint8_t> data) {
    auto bits = static_cast<std::uint32_t>(integer(data));
    auto value = std::bit_cast<float>(bits);
    if (!std::isfinite(value)) return "bits:" + hex(data);
    char buffer[64];
    auto result = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::general, std::numeric_limits<float>::max_digits10);
    require(result.ec == std::errc{}, "Cannot format float");
    return {buffer, result.ptr};
}
Bytes parse_float(std::string_view text) {
    if (text.starts_with("bits:")) {
        auto result = unhex(text.substr(5)); require(result.size() == 4, "Float bits require four little-endian bytes"); return result;
    }
    auto value = parse_number<float>(text);
    return little_endian(std::bit_cast<std::uint32_t>(value), 4);
}
}

bool xml_text(std::string_view text) {
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::uint32_t c;
        if (!next_codepoint(text, pos, c)) return false;
        if (!(c == 9 || c == 10 || c == 13 || (c >= 0x20 && c <= 0xd7ff) ||
              (c >= 0xe000 && c <= 0xfffd) || (c >= 0x10000 && c <= 0x10ffff))) return false;
    }
    return true;
}
bool xml_name(std::string_view text) {
    if (text.empty()) return false;
    std::size_t pos = 0; std::uint32_t cp;
    if (!next_codepoint(text, pos, cp) || !name_start(cp)) return false;
    while (pos < text.size()) {
        if (!next_codepoint(text, pos, cp)) return false;
        if (!name_start(cp) && cp != '-' && cp != '.' && !(cp >= '0' && cp <= '9') &&
            cp != 0xb7 && !(cp >= 0x300 && cp <= 0x36f) && !(cp >= 0x203f && cp <= 0x2040)) return false;
    }
    return true;
}

std::string display(const Value& value) {
    validate_value(value);
    switch (value.type) {
    case Type::null: return {};
    case Type::string: return bytes_string(value.data);
    case Type::byte: return std::to_string(value.data[0]);
    case Type::int32: case Type::int32_alt:
        return std::to_string(std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(integer(value.data))));
    case Type::int64: case Type::int64_alt: return std::to_string(std::bit_cast<std::int64_t>(integer(value.data)));
    case Type::float32: return float_text(value.data);
    case Type::float32_array: {
        std::string result;
        for (std::size_t i = 0; i < value.data.size(); i += 4) {
            if (i) result += ' ';
            result += float_text(std::span(value.data).subspan(i, 4));
        }
        return result;
    }
    }
    throw Error("Unsupported value type");
}

Value parse_value(Type type, std::string_view text, bool hexadecimal) {
    Value result{type, {}};
    if (hexadecimal) {
        require(type == Type::string, "Hex string marker requires type 1");
        result.data = unhex(text);
    } else switch (type) {
    case Type::null: require(text.empty(), "Null value must be empty"); break;
    case Type::string: result.data.assign(text.begin(), text.end()); break;
    case Type::byte: {
        auto v = parse_number<unsigned>(text); require(v <= 255, "Byte exceeds 255"); result.data = little_endian(v, 1); break;
    }
    case Type::int32: case Type::int32_alt:
        result.data = little_endian(static_cast<std::uint32_t>(parse_number<std::int32_t>(text)), 4); break;
    case Type::int64: case Type::int64_alt:
        result.data = little_endian(static_cast<std::uint64_t>(parse_number<std::int64_t>(text)), 8); break;
    case Type::float32: result.data = parse_float(text); break;
    case Type::float32_array: {
        std::istringstream stream{std::string(text)}; stream.imbue(std::locale::classic()); std::string token;
        while (stream >> token) {
            auto bytes = parse_float(token); result.data.insert(result.data.end(), bytes.begin(), bytes.end());
        }
        break;
    }
    default: throw Error("Unsupported value type");
    }
    validate_value(result);
    return result;
}
} // namespace nxbxml::detail
