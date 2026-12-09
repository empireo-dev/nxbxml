#include <nxbxml/nxbxml.h>
#include <nxbxml/nxbxml.hpp>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {
void error_message(char** error, const char* message) noexcept {
    if (!error) return;
    const auto size = std::strlen(message) + 1;
    *error = static_cast<char*>(std::malloc(size));
    if (*error) std::memcpy(*error, message, size);
}
template<class F> int convert(const void* input, size_t size, nxbxml_buffer* output, char** error, F operation) noexcept {
    if (error) *error = nullptr;
    if (output) *output = {nullptr, 0};
    try {
        if (!output || (!input && size)) throw nxbxml::Error("Invalid input or output pointer");
        auto converted = operation();
        auto* memory = static_cast<unsigned char*>(std::malloc(converted.size() + 1));
        if (!memory) throw std::bad_alloc();
        if (!converted.empty()) std::memcpy(memory, converted.data(), converted.size());
        memory[converted.size()] = 0;
        *output = {memory, converted.size()}; return 0;
    } catch (const std::exception& e) { error_message(error, e.what()); }
    catch (...) { error_message(error, "Unexpected conversion failure"); }
    return 1;
}
}
extern "C" {
int nxbxml_unpack(const void* input, size_t size, int plain, nxbxml_buffer* output, char** error) {
    return convert(input, size, output, error, [&] {
        return nxbxml::unpack({static_cast<const std::uint8_t*>(input), size}, {plain != 0});
    });
}
int nxbxml_pack(const char* input, size_t size, nxbxml_buffer* output, char** error) {
    return convert(input, size, output, error, [&] {
        return nxbxml::pack(std::string_view(input ? input : "", size));
    });
}
void nxbxml_free(void* memory) { std::free(memory); }
const char* nxbxml_version(void) { return "0.1.0"; }
}
