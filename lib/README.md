# Bundled dependency

In a source checkout, `tinyxml2/` contains the unmodified `tinyxml2.cpp`, `tinyxml2.h`, and
`LICENSE.txt` from [TinyXML2 tag 11.0.0](https://github.com/leethomason/tinyxml2/tree/11.0.0).
It is licensed under the zlib license reproduced in that directory. The sources
are compiled into the codec libraries, so consumers need no separate XML DLL
and the build requires no downloads.

SHA-256 values are recorded in `SHA256SUMS`. The dependency is private to the
implementation; no TinyXML2 type appears in a public nxbxml header.

The binary SDK includes the dependency license at
`share/nxbxml/TinyXML2-LICENSE.txt` relative to its root. Dependency sources
are included in the GitHub source archive for the same release tag.
