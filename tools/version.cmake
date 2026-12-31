# Validate both at configure time (include) and when invoked directly with -P.
if(DEFINED MN9_BUILD_ID AND NOT MN9_BUILD_ID STREQUAL "" AND
    NOT MN9_BUILD_ID MATCHES "^v[0-9][0-9][0-9][0-9][0-9][0-9][0-9][0-9]-[0-9][0-9][0-9][0-9]$")
  message(FATAL_ERROR "MN9_BUILD_ID must be empty or have the format vYYYYMMDD-HHMM")
endif()

# cmake -DOUT=<file> [-DMN9_BUILD_ID=vYYYYMMDD-HHMM] -P version.cmake
if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
  if(DEFINED MN9_BUILD_ID AND NOT MN9_BUILD_ID STREQUAL "")
    set(MN9_VERSION "${MN9_BUILD_ID}")
  else()
    string(TIMESTAMP MN9_VERSION "v%Y%m%d-%H%M")
  endif()
  file(WRITE "${OUT}" "const char mn9_version[] = \"${MN9_VERSION}\";\n")
endif()
