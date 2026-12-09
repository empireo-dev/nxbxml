#include <nxbxml/nxbxml.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    const char* xml = "<NeoX a=\"007\"><Child/></NeoX>";
    nxbxml_buffer binary = {0}, text = {0}, again = {0};
    char* error = NULL;
    if (nxbxml_pack(xml, strlen(xml), &binary, &error)) goto failure;
    if (nxbxml_unpack(binary.data, binary.size, 0, &text, &error)) goto failure;
    if (text.data[text.size] || !strstr((const char*)text.data, "007")) goto failure;
    if (nxbxml_pack((const char*)text.data, text.size, &again, &error)) goto failure;
    if (binary.size != again.size || memcmp(binary.data, again.data, binary.size)) goto failure;
    nxbxml_free(binary.data); nxbxml_free(text.data); nxbxml_free(again.data);
    if (!nxbxml_pack(NULL, 5, &binary, &error) || binary.data || binary.size) goto failure;
    nxbxml_free(error); error = NULL;
    if (!nxbxml_unpack(NULL, 0, 0, &text, &error)) goto failure;
    nxbxml_free(error);
    puts(nxbxml_version());
    return 0;
failure:
    fprintf(stderr,"C API failed: %s\n", error ? error : "result mismatch");
    return 1;
}
