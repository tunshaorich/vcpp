# Copyright 2025 Tencent. All rights reserved.

include_guard(GLOBAL)

function(cmake_output_variables)
  foreach(_arg IN LISTS ARGN)
    message("${_arg} = ${${_arg}}")
  endforeach()
endfunction()

function(print_config_variables)
  message("===============  Host  ===============")
  cmake_output_variables(
    CMAKE_HOST_SYSTEM CMAKE_HOST_SYSTEM_PROCESSOR CMAKE_HOST_UNIX CMAKE_HOST_LINUX CMAKE_HOST_APPLE CMAKE_HOST_WIN32
  )
  message("=============== Target ===============")
  cmake_output_variables(CMAKE_SYSTEM CMAKE_SYSTEM_PROCESSOR)
  message("=============== Config ===============")
  cmake_output_variables(
    CMAKE_CONFIGURATION_TYPES
    CMAKE_CROSSCOMPILING
    CMAKE_GENERATOR
    CMAKE_BUILD_TYPE
    CMAKE_SOURCE_DIR
    CMAKE_CURRENT_LIST_DIR
    CMAKE_BINARY_DIR
    CMAKE_C_FLAGS
    CMAKE_CXX_FLAGS
    VCPKG_MANIFEST_FEATURES
    VCPP_ENABLE_BENCHMARK
    VCPP_ENABLE_TESTING
  )
  message("------------------------------")
endfunction()

function(print_global_variables)
  message("===========================================")
  message("========== ALL GLOBAL VARIABLES ==========")

  get_cmake_property(variables VARIABLES)
  list(REMOVE_DUPLICATES variables)
  # list(FILTER variables INCLUDE REGEX "^CMAKE_.*")
  list(FILTER variables EXCLUDE REGEX "LOGTEXT$")
  foreach(variable ${variables})
    if(${variable})
      message("| ${variable} = ${${variable}}")
    endif()
  endforeach()

  message("===========================================")
endfunction()

function(dump_global_variables fn)
  get_cmake_property(variables VARIABLES)
  list(REMOVE_DUPLICATES variables)
  # list(FILTER variables INCLUDE REGEX "^CMAKE_.*")
  list(FILTER variables EXCLUDE REGEX "^ARG")
  list(FILTER variables EXCLUDE REGEX "^_?CPACK")
  list(FILTER variables EXCLUDE REGEX "LOGTEXT$")
  file(WRITE ${fn} "")
  foreach(variable ${variables})
    if(${variable})
      file(APPEND ${fn} "${variable} = ${${variable}}\n")
    endif()
  endforeach()
endfunction()

function(print_target_properties target)
  if(NOT TARGET ${target})
    message(STATUS "There is no target named '${target}'")
    return()
  endif()
  message("==================================================")
  message("========== PROPERTIES FOR [${target}] ==========")

  foreach(property ${CMAKE_PROPERTY_LIST})
    string(REPLACE "<CONFIG>" "${CMAKE_BUILD_TYPE}" property ${property})

    # Fix https://stackoverflow.com/questions/32197663/how-can-i-remove-the-the-location-property-may-not-be-read-from-target-error-i
    if(property STREQUAL "LOCATION"
       OR property MATCHES "^LOCATION_"
       OR property MATCHES "_LOCATION$"
    )
      continue()
    endif()

    get_property(
      was_set
      TARGET ${target}
      PROPERTY ${property}
      SET
    )
    if(was_set)
      get_target_property(value ${target} ${property})
      message("| ${property} = ${value}")
    endif()
  endforeach()

  message("==================================================")
endfunction()
