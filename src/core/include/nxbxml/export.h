#pragma once
#if defined(_WIN32) && !defined(NXBXML_STATIC)
#  if defined(NXBXML_BUILDING)
#    define NXBXML_API __declspec(dllexport)
#  else
#    define NXBXML_API __declspec(dllimport)
#  endif
#else
#  define NXBXML_API
#endif
