#pragma once
#include "export.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif
typedef struct nxbxml_buffer {
    unsigned char* data;
    size_t size;
} nxbxml_buffer;

// Return 0 on success, 1 on failure. output is reset on entry; pass an empty
// buffer, and release previous results before reusing it. error may be NULL;
// otherwise *error is reset and receives an allocated UTF-8 error on failure.
// XML outputs are NUL-terminated, with the terminator excluded from size.
// No exceptions, STL objects, or allocator ownership cross this ABI.
NXBXML_API int nxbxml_unpack(const void* input, size_t size, int plain_xml,
                           nxbxml_buffer* output, char** error);
NXBXML_API int nxbxml_pack(const char* xml, size_t size,
                         nxbxml_buffer* output, char** error);
NXBXML_API void nxbxml_free(void* memory);
NXBXML_API const char* nxbxml_version(void);
#ifdef __cplusplus
}
#endif
