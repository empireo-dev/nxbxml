# Compiled into each codec. No third-party runtime DLL or public dependency.
add_library(nxbxml_xml OBJECT tinyxml2/tinyxml2.cpp)
set_target_properties(nxbxml_xml PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(nxbxml_xml PRIVATE cxx_std_11)
