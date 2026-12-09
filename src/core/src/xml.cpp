#include "internal.hpp"
#include "tinyxml2.h"
#include <functional>
#include <sstream>
#include <unordered_map>

namespace nxbxml {
namespace {
constexpr std::string_view prefix = "_nxb_";
constexpr std::string_view xml_namespace = "urn:nxbxml:1";
bool whitespace(std::string_view text) { return text.find_first_not_of(" \t\r\n") == text.npos; }

std::string safe_name(std::string_view name, bool plain) {
    bool valid = detail::xml_name(name) && name != "xmlns";
    if (plain) { detail::require(valid, "Name cannot be represented in plain XML; use annotated XML"); return std::string(name); }
    if (valid && !name.starts_with(prefix)) return std::string(name);
    return std::string(prefix) + detail::hex(detail::as_bytes(name));
}
std::string native_name(std::string_view name, bool annotated) {
    detail::require(detail::xml_name(name), "Invalid or namespace-qualified resource name");
    if (annotated && name.starts_with(prefix)) return detail::bytes_string(detail::unhex(name.substr(prefix.size())));
    return std::string(name);
}
std::string type_code(const Value& value) {
    auto result = std::to_string(static_cast<unsigned>(value.type));
    if (value.type == Type::string && !detail::xml_text(detail::bytes_string(value.data))) result += 'h';
    return result;
}
Value typed_value(std::string_view code, std::string_view text) {
    detail::require(!code.empty() && code[0] >= '0' && code[0] <= '8' &&
        (code.size() == 1 || code == "1h"), "Invalid nxbxml value type");
    return detail::parse_value(static_cast<Type>(code[0] - '0'), text, code.size() == 2);
}
std::string value_text(const Value& value, bool plain) {
    if (value.type == Type::string && !detail::xml_text(detail::bytes_string(value.data))) {
        detail::require(!plain, "String contains non-XML bytes; use annotated XML");
        return detail::hex(value.data);
    }
    return detail::display(value);
}
class XmlWriter {
public:
    std::string text;
    const Limits& limits;
    explicit XmlWriter(const Limits& bounds) : limits(bounds) {}
    void put(std::string_view value) {
        detail::require(value.size() <= limits.max_output_bytes - text.size(), "XML output exceeds byte limit");
        text.append(value);
    }
    void escaped(std::string_view value) {
        for (char c : value) {
            switch (c) {
            case '&': put("&amp;"); break; case '<': put("&lt;"); break;
            case '>': put("&gt;"); break; case '"': put("&quot;"); break;
            case '\r': put("&#13;"); break; case '\n': put("&#10;"); break; case '\t': put("&#9;"); break;
            default: put(std::string_view(&c, 1));
            }
        }
    }
    void attribute(std::string_view name, std::string_view value) {
        put(" "); put(name); put("=\""); escaped(value); put("\"");
    }
};

// TinyXML2 does not resolve external entities. Reject DTD/unknown nodes and
// validate entity references as well (it deliberately tolerates unknown names).
void validate_entities(std::string_view text) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text.substr(i).starts_with("<!--")) {
            auto end = text.find("-->", i + 4); detail::require(end != text.npos, "Unclosed XML comment"); i = end + 2; continue;
        }
        if (text.substr(i).starts_with("<![CDATA[")) {
            auto end = text.find("]]>", i + 9); detail::require(end != text.npos, "Unclosed CDATA"); i = end + 2; continue;
        }
        if (text[i] != '&') continue;
        auto end = text.find(';', i + 1); detail::require(end != text.npos, "Unclosed XML entity reference");
        auto entity = text.substr(i + 1, end - i - 1);
        bool known = entity == "amp" || entity == "lt" || entity == "gt" || entity == "apos" || entity == "quot";
        if (!entity.empty() && entity[0] == '#') {
            unsigned base = 10; auto digits = entity.substr(1);
            if (digits.starts_with("x")) { base = 16; digits.remove_prefix(1); }
            detail::require(!digits.empty(), "Empty XML character reference");
            std::uint32_t cp = 0;
            for (char c : digits) {
                unsigned v = 99;
                if (c >= '0' && c <= '9') v = static_cast<unsigned>(c - '0');
                else if (c >= 'a' && c <= 'f') v = static_cast<unsigned>(c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') v = static_cast<unsigned>(c - 'A' + 10);
                detail::require(v < base && cp <= (0x10ffff - v) / base, "Invalid XML character reference");
                cp = cp * base + v;
            }
            known = cp == 9 || cp == 10 || cp == 13 || (cp >= 32 && cp <= 0xd7ff) ||
                (cp >= 0xe000 && cp <= 0xfffd) || (cp >= 0x10000 && cp <= 0x10ffff);
        }
        detail::require(known, "Unknown entity or forbidden XML character reference"); i = end;
    }
}
}

std::string write_xml(const Document& document, const XmlOptions& options, const Limits& limits) {
    auto starts = detail::validate_document(document, limits);
    XmlWriter out(limits); out.put("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    std::function<void(std::size_t, std::size_t)> emit = [&](std::size_t index, std::size_t depth) {
        const auto& node = document.nodes[index];
        auto name = safe_name(node.name, options.plain);
        out.put(std::string(depth * 2, ' ')); out.put("<"); out.put(name);
        if (index == 0 && !options.plain) {
            out.attribute("xmlns:nxb", xml_namespace); out.attribute("nxb:version", "1");
        }
        std::string types;
        for (const auto& attr : node.attributes) {
            auto attr_name = safe_name(attr.name, options.plain);
            out.attribute(attr_name, value_text(attr.value, options.plain));
            if (!types.empty()) types += ' ';
            types += attr_name + "=" + type_code(attr.value);
        }
        auto text = value_text(node.value, options.plain);
        // Keep text outside indentation when a node also has children or contains
        // only whitespace. Standard XML parsers otherwise normalize/drop it.
        const bool metadata_text = !options.plain && (node.child_count || (!text.empty() && whitespace(text)));
        if (!options.plain) {
            if (!types.empty()) out.attribute("nxb:types", types);
            out.attribute("nxb:value", type_code(node.value));
            if (metadata_text) out.attribute("nxb:text", text);
        }
        if (!node.child_count && (text.empty() || metadata_text)) { out.put(" />\n"); return; }
        out.put(">");
        if (!metadata_text) out.escaped(text);
        if (node.child_count) {
            out.put("\n");
            for (std::size_t child = starts[index]; child < starts[index] + node.child_count; ++child) emit(child, depth + 1);
            out.put(std::string(depth * 2, ' '));
        }
        out.put("</"); out.put(name); out.put(">\n");
    };
    emit(0, 0); return std::move(out.text);
}

Document read_xml(std::string_view input, const Limits& limits) {
    detail::require(input.size() <= limits.max_input_bytes, "XML input exceeds byte limit");
    detail::require(detail::xml_text(input), "Input must be valid UTF-8 XML 1.0 text");
    validate_entities(input);
    tinyxml2::XMLDocument xml;
    auto status = xml.Parse(input.data(), input.size());
    detail::require(status == tinyxml2::XML_SUCCESS, std::string("Invalid XML: ") + (xml.ErrorStr() ? xml.ErrorStr() : "parse failed"));
    auto* root = xml.RootElement(); detail::require(root != nullptr, "XML has no root element");
    for (auto* child = xml.FirstChild(); child; child = child->NextSibling()) {
        detail::require(!child->ToUnknown(), "DTD and unknown XML declarations are unsupported");
        if (child->ToElement()) detail::require(child == root, "XML must have exactly one root");
        if (child->ToText()) detail::require(whitespace(child->Value()), "Text outside XML root");
    }
    auto* declaration = root->Attribute("xmlns:nxb");
    bool annotated = declaration && std::string_view(declaration) == xml_namespace;
    detail::require(!declaration || annotated, "Reserved nxb namespace has another URI");
    if (annotated) detail::require(root->Attribute("nxb:version") && std::string_view(root->Attribute("nxb:version")) == "1", "Unsupported nxbxml XML version");
    struct Pending { tinyxml2::XMLElement* element; std::size_t depth; };
    std::vector<Pending> queue{{root, 1}};
    Document result;
    for (std::size_t i = 0; i < queue.size(); ++i) {
        auto [element, depth] = queue[i];
        detail::require(depth <= limits.max_depth, "XML tree depth exceeds limit");
        detail::require(queue.size() <= limits.max_nodes, "XML node count exceeds limit");
        Node node; node.name = native_name(element->Name(), annotated);
        std::unordered_map<std::string, std::string> types;
        if (annotated && element->Attribute("nxb:types")) {
            std::istringstream stream(element->Attribute("nxb:types")); stream.imbue(std::locale::classic()); std::string pair;
            while (stream >> pair) {
                auto sep = pair.find('=');
                detail::require(sep != pair.npos && sep != 0 && sep + 1 < pair.size(), "Malformed nxb:types entry");
                detail::require(types.emplace(pair.substr(0, sep), pair.substr(sep + 1)).second, "Duplicate nxb:types entry");
            }
        }
        for (auto* attr = element->FirstAttribute(); attr; attr = attr->Next()) {
            std::string_view name = attr->Name();
            if (annotated && (name == "xmlns:nxb" || name.starts_with("nxb:"))) {
                detail::require(name == "xmlns:nxb" || name == "nxb:version" || name == "nxb:types" || name == "nxb:value" || name == "nxb:text", "Unknown nxbxml metadata attribute");
                detail::require(i == 0 || (name != "xmlns:nxb" && name != "nxb:version"), "nxbxml namespace/version belongs on root only");
                continue;
            }
            auto found = types.find(std::string(name));
            auto code = found == types.end() ? "1" : found->second;
            node.attributes.push_back({native_name(name, annotated), typed_value(code, attr->Value())});
            if (found != types.end()) types.erase(found);
        }
        detail::require(types.empty(), "nxb:types names an absent attribute");
        std::string text; bool has_element = false;
        for (auto* child = element->FirstChild(); child; child = child->NextSibling()) {
            detail::require(!child->ToUnknown(), "Unknown XML node is unsupported");
            if (auto* nested = child->ToElement()) {
                has_element = true;
                detail::require(queue.size() < limits.max_nodes, "XML node count exceeds limit");
                queue.push_back({nested, depth + 1}); ++node.child_count;
            } else if (child->ToText()) {
                // BXML has one value before its children, not mixed-content tails.
                detail::require(!has_element || whitespace(child->Value()), "Mixed XML text after a child cannot be represented in BXML");
                if (!has_element) text += child->Value();
            }
        }
        auto* explicit_text = annotated ? element->Attribute("nxb:text") : nullptr;
        if (explicit_text) {
            detail::require(whitespace(text), "Both nxb:text and element text supplied"); text = explicit_text;
        } else if (has_element && whitespace(text)) {
            text.clear();
        }
        auto* code = annotated ? element->Attribute("nxb:value") : nullptr;
        node.value = typed_value(code ? code : "1", text);
        result.nodes.push_back(std::move(node));
    }
    detail::validate_document(result, limits); return result;
}
} // namespace nxbxml
