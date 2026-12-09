include(GNUInstallDirs)
set(_sources src/binary.cpp src/value.cpp src/xml.cpp src/c_api.cpp)
foreach(_kind IN ITEMS STATIC SHARED)
    if(NXBXML_BUILD_${_kind})
        string(TOLOWER "${_kind}" _suffix)
        set(_target nxbxml_${_suffix})
        add_library(${_target} ${_kind} ${_sources} $<TARGET_OBJECTS:nxbxml_xml>)
        add_library(nxbxml::${_suffix} ALIAS ${_target})
        target_compile_features(${_target} PUBLIC cxx_std_20)
        target_include_directories(${_target} PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
            PRIVATE "${PROJECT_SOURCE_DIR}/lib/tinyxml2")
        target_compile_definitions(${_target} PRIVATE NXBXML_BUILDING)
        if(_kind STREQUAL "STATIC")
            target_compile_definitions(${_target} PUBLIC NXBXML_STATIC)
        else()
            set_target_properties(${_target} PROPERTIES OUTPUT_NAME nxbxml VERSION ${PROJECT_VERSION} SOVERSION 0)
        endif()
        set_target_properties(${_target} PROPERTIES EXPORT_NAME ${_suffix} POSITION_INDEPENDENT_CODE ON)
        if(MSVC)
            target_compile_options(${_target} PRIVATE /W4 /permissive- /utf-8)
        else()
            target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
        install(TARGETS ${_target} EXPORT nxbxmlTargets
            RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
            LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
            ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
    endif()
endforeach()
