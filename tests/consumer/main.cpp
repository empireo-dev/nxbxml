#include <nxbxml/nxbxml.hpp>
#include <iostream>
int main() {
    const auto bytes = nxbxml::pack("<NeoX A='text'><Child/></NeoX>");
    const auto xml = nxbxml::unpack(bytes);
    if (bytes != nxbxml::pack(xml)) return 1;
    auto tree = nxbxml::read_bxml(bytes);
    tree.nodes[1].name = "Edited";
    if (nxbxml::read_bxml(nxbxml::write_bxml(tree)) != tree) return 2;
    try { nxbxml::pack("<bad>"); return 3; }
    catch (const nxbxml::Error&) { /* Verify the public C++ error boundary. */ }
    std::cout << "Consumer passed\n";
}
