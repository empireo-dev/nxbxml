#include <nxbxml/nxbxml.hpp>
#include <algorithm>
#include <bit>
#include <functional>
#include <iostream>
#include <limits>
#include <random>

using namespace nxbxml;
namespace {
int checks = 0;
void check(bool result, const char* message) {
    ++checks;
    if (!result) throw std::runtime_error(message);
}
void rejects(const std::function<void()>& f, const char* label) {
    try { f(); } catch (const Error&) { ++checks; return; }
    throw std::runtime_error(std::string("Accepted invalid input: ") + label);
}
Value string(std::string value) { return {Type::string, Bytes(value.begin(), value.end())}; }
Value numeric(Type type, std::uint64_t bits, unsigned count) {
    Bytes data; for (unsigned i=0;i<count;++i) data.push_back(static_cast<std::uint8_t>(bits >> (8*i)));
    return {type, data};
}
Document fixture() {
    Node root{"NeoX", {}, string("parent value\r\n"), 2};
    root.attributes = {
        {"null", {Type::null,{}}}, {"name", string("wizard & <owl> \"\t\n\r")},
        {"i32",numeric(Type::int32,0x80000000,4)}, {"byte",numeric(Type::byte,255,1)},
        {"i32alt",numeric(Type::int32_alt,2147483647,4)},
        {"negative_zero",numeric(Type::float32,0x80000000,4)},
        {"nan",numeric(Type::float32,0x7fa12345,4)},
        {"vector",{Type::float32_array,{0,0,0x80,0x3f,0,0,0x80,0xbf}}},
        {"i64",numeric(Type::int64,0x8000000000000000ull,8)},
        {"i64alt",numeric(Type::int64_alt,0x7fffffffffffffffull,8)},
        {"raw",{Type::string,{0x81,0xff,1}}}, {"bad name",string("escaped")},
        {"_nxb_existing",string("literal")}, {"xmlns",string("native attribute")}
    };
    return {{root, {"child",{},string(" \t\r\n"),1}, {"9 invalid",{}, {Type::null,{}},0}, {"leaf",{},string(""),0}}};
}
void tests() {
    // Independently specified root-only wire fixture: magic, total size 32,
    // tag pool, empty attribute pool, payload offset 15, node table, string.
    Bytes golden{0xc1,0x59,0x41,0x0d,32,0,0,0,0,0,0,0,1,'R',0,0,
        15,0,0,0,0,0,0,0,1,0,0,0,1,'x','y',0};
    auto decoded = read_bxml(golden);
    check(decoded.nodes.size()==1 && decoded.nodes[0].name=="R" && decoded.nodes[0].value==string("xy"), "golden decode");
    check(write_bxml(decoded)==golden,"golden encode");
    auto doc=fixture(); auto binary=write_bxml(doc);
    check(read_bxml(binary)==doc,"typed binary round trip");
    auto xml=write_xml(doc);
    check(read_xml(xml)==doc,"typed XML round trip");
    check(read_bxml(pack(unpack(binary)))==doc,"memory pack/unpack");
    check(read_xml("<R a=\"007\">  text  </R>").nodes[0].attributes[0].value==string("007"),"plain attribute stays string");
    check(read_xml("<R>&amp;&#x41;<![CDATA[<x>]]></R>").nodes[0].value==string("&A<x>"),"entities and CDATA");
    check(read_xml("<R>text<C/></R>").nodes[0].value==string("text"),"value before children");
    auto plain=unpack(golden,{true});
    check(plain.find("nxb:")==plain.npos && read_xml(plain)==decoded,"plain XML");
    auto edit=write_xml(Document{{{"R",{{"v",numeric(Type::int32,4,4)}},string(""),0}}});
    auto at=edit.find("v=\"4\""); edit.replace(at,5,"v=\"42\"");
    check(read_bxml(pack(edit)).nodes[0].attributes[0].value==numeric(Type::int32,42,4),"edit typed attribute");
    // Exercise exact float32 round trips across finite, subnormal and NaN bits.
    std::mt19937 rng(82341);
    for (int i=0;i<2000;++i) {
        Document d{{{"F",{},numeric(Type::float32,rng(),4),0}}};
        check(read_xml(write_xml(d))==d,"float32 bit round trip");
    }
    for (std::size_t i=0;i<binary.size();++i) rejects([&]{read_bxml(std::span(binary).first(i));},"truncation");
    auto bad=golden; bad[0]=0; rejects([&]{read_bxml(bad);},"magic");
    bad=golden;bad[16]=0;rejects([&]{read_bxml(bad);},"offset");
    bad=golden;bad[25]=1;rejects([&]{read_bxml(bad);},"tag index");
    bad=golden;bad[26]=1;rejects([&]{read_bxml(bad);},"child count");
    bad=golden;bad[28]=9;rejects([&]{read_bxml(bad);},"value tag");
    bad=golden;bad.push_back(0);bad[4]=33;rejects([&]{read_bxml(bad);},"trailing data");
    bad=golden;bad[12]=0xff;bad[13]=0xff;bad[14]=0xff;bad[15]=0xff;bad[16]=0xff;
    rejects([&]{read_bxml(bad);},"overflowing varint");
    Document cyclic{{{"R",{},string(""),0},{"C",{},string(""),1}}};
    rejects([&]{write_bxml(cyclic);},"disconnected cycle");
    auto duplicate=doc;duplicate.nodes[0].attributes.push_back(duplicate.nodes[0].attributes[0]);
    rejects([&]{write_bxml(duplicate);},"duplicate attribute");
    rejects([&]{write_xml(doc,{true});},"plain XML cannot preserve raw bytes");
    rejects([]{pack("<R><C/></R><second/>");},"multiple roots");
    rejects([]{pack("<R>&unknown;</R>");},"unknown entity");
    rejects([]{pack("<R>&#0;</R>");},"NUL entity");
    rejects([]{pack("<!DOCTYPE R SYSTEM 'file:///x'><R/>");},"DTD");
    rejects([]{pack("<R><C/>tail</R>");},"mixed content");
    rejects([]{pack("<R a='x' a='y'/>");},"duplicate XML attribute");
    rejects([]{pack("<R xmlns:nxb='urn:nxbxml:1' nxb:version='2'/>");},"metadata version");
    rejects([]{pack("<R xmlns:nxb='urn:nxbxml:1' nxb:version='1' nxb:types='absent=2'/>");},"stale metadata");
    Limits tight; tight.max_depth=1;rejects([&]{read_bxml(binary,tight);},"binary depth limit");
    rejects([&]{read_xml("<R><C/></R>",tight);},"XML depth limit");
    tight=Limits{};tight.max_input_bytes=1;rejects([&]{read_bxml(golden,tight);},"input limit");
    tight=Limits{};tight.max_output_bytes=1;rejects([&]{write_bxml(doc,tight);},"binary output limit");
    rejects([&]{write_xml(doc,{},tight);},"XML output limit");
}
}
int main() {
    try {tests(); std::cout<<checks<<" checks passed\n";return 0;}
    catch(const std::exception& e){std::cerr<<"FAILED after "<<checks<<" checks: "<<e.what()<<'\n';return 1;}
}
