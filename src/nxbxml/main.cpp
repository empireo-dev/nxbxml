#include <nxbxml/nxbxml.hpp>
#include <nxbxml/nxbxml.h>
#include <array>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <memory>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using Path = std::filesystem::path;
using File = std::unique_ptr<FILE, decltype(&std::fclose)>;
void help() {
    std::cout << "nxbxml " << nxbxml_version() << " - NeoX binary XML converter\n\n"
        "  nxbxml unpack INPUT OUTPUT [--plain] [--force]\n"
        "  nxbxml pack   INPUT OUTPUT [--force]\n\n"
        "Use - for stdin or stdout. Files are read as data; extensions are ignored.\n"
        "unpack preserves wire types in XML annotations by default. --plain omits\n"
        "annotations for viewing; packing plain XML writes all values as strings.\n"
        "Existing output files are refused unless --force is given. Input and output\n"
        "must be different files. Input limit: 256 MiB; output limit: 512 MiB.\n"
        "Exit codes: 0 success, 1 conversion/I/O failure, 2 command-line error.\n";
}
FILE* open_file(const Path& path, bool write, bool overwrite) {
#ifdef _WIN32
    FILE* file = nullptr;
    _wfopen_s(&file, path.c_str(), write ? (overwrite ? L"wb" : L"wbx") : L"rb");
#else
    FILE* file = std::fopen(path.c_str(), write ? (overwrite ? "wb" : "wbx") : "rb");
#endif
    if (!file) throw nxbxml::Error(write ? "Cannot create output (already exists or not writable)" : "Cannot open input");
    return file;
}
void binary_mode(FILE* stream) {
#ifdef _WIN32
    if (_setmode(_fileno(stream), _O_BINARY) == -1) throw nxbxml::Error("Cannot set stream to binary mode");
#else
    (void)stream;
#endif
}
nxbxml::Bytes read(const Path& path) {
    File owned(nullptr, std::fclose);
    FILE* file = stdin;
    if (path != "-") { owned.reset(open_file(path, false, false)); file = owned.get(); }
    else binary_mode(stdin);
    std::array<std::uint8_t, 65536> buffer;
    nxbxml::Bytes input;
    for (;;) {
        auto count = std::fread(buffer.data(), 1, buffer.size(), file);
        if (count > nxbxml::Limits{}.max_input_bytes - input.size()) throw nxbxml::Error("Input exceeds 256 MiB limit");
        input.insert(input.end(), buffer.begin(), buffer.begin() + count);
        if (count != buffer.size()) {
            if (std::ferror(file)) throw nxbxml::Error("Input read failed");
            break;
        }
    }
    return input;
}
void write(const Path& path, std::span<const std::uint8_t> output, bool overwrite) {
    File owned(nullptr, std::fclose);
    FILE* file = stdout;
    if (path != "-") { owned.reset(open_file(path, true, overwrite)); file = owned.get(); }
    else binary_mode(stdout);
    if (std::fwrite(output.data(), 1, output.size(), file) != output.size() || std::fflush(file))
        throw nxbxml::Error("Output write failed");
    if (owned && std::fclose(owned.release())) throw nxbxml::Error("Output close failed");
}
int run(const std::vector<Path>& arguments) {
    if (arguments.empty() || (arguments.size() == 1 && (arguments[0] == "--help" || arguments[0] == "-h"))) { help(); return 0; }
    if (arguments.size() == 1 && arguments[0] == "--version") { std::cout << nxbxml_version() << '\n'; return 0; }
    if (arguments.size() < 3 || (arguments[0] != "pack" && arguments[0] != "unpack")) {
        std::cerr << "Expected pack/unpack INPUT OUTPUT; use --help.\n"; return 2;
    }
    bool plain = false, overwrite = false;
    for (std::size_t i = 3; i < arguments.size(); ++i) {
        if (arguments[i] == "--force" && !overwrite) overwrite = true;
        else if (arguments[i] == "--plain" && !plain && arguments[0] == "unpack") plain = true;
        else { std::cerr << "Unknown, repeated, or inapplicable option; use --help.\n"; return 2; }
    }
    try {
        const auto& input_path = arguments[1]; const auto& output_path = arguments[2];
        if (input_path != "-" && output_path != "-") {
            std::error_code ec;
            const bool same = std::filesystem::equivalent(input_path, output_path, ec);
            if (same || std::filesystem::absolute(input_path).lexically_normal() == std::filesystem::absolute(output_path).lexically_normal())
                throw nxbxml::Error("Input and output are the same file");
        }
        auto input = read(input_path);
        if (arguments[0] == "unpack") {
            auto xml = nxbxml::unpack(input, {plain});
            write(output_path, {reinterpret_cast<const std::uint8_t*>(xml.data()), xml.size()}, overwrite);
        } else {
            std::string_view xml = input.empty() ? std::string_view{} : std::string_view(reinterpret_cast<const char*>(input.data()), input.size());
            auto binary = nxbxml::pack(xml); write(output_path, binary, overwrite);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "nxbxml: " << error.what() << '\n'; return 1;
    }
}
}
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    std::vector<Path> args;
    for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
    return run(args);
}
