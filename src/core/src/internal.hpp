#pragma once
#include <nxbxml/nxbxml.hpp>
#include <algorithm>
#include <cstring>
#include <limits>
#include <unordered_set>

namespace nxbxml::detail {
inline void require(bool condition, std::string_view message) {
    if (!condition) throw Error(std::string(message));
}
inline std::uint64_t integer(std::span<const std::uint8_t> data) {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < data.size(); ++i) value |= std::uint64_t(data[i]) << (i * 8);
    return value;
}
inline Bytes little_endian(std::uint64_t value, std::size_t count) {
    Bytes result(count);
    for (std::size_t i = 0; i < count; ++i) result[i] = static_cast<std::uint8_t>(value >> (8 * i));
    return result;
}
inline bool has_nul(std::string_view value) { return value.find('\0') != value.npos; }
void validate_value(const Value& value);
std::vector<std::size_t> validate_document(const Document& document, const Limits& limits);
std::string hex(std::span<const std::uint8_t> bytes);
Bytes unhex(std::string_view text);
bool xml_text(std::string_view text);
bool xml_name(std::string_view text);
std::string display(const Value& value);
Value parse_value(Type type, std::string_view text, bool hexadecimal = false);
inline std::string bytes_string(std::span<const std::uint8_t> bytes) {
    return bytes.empty() ? std::string{} : std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}
inline std::span<const std::uint8_t> as_bytes(std::string_view text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}
} // namespace nxbxml::detail
