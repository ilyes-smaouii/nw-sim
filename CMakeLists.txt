cmake_minimum_required(VERSION 3.16)
project(network-simulator LANGUAGES CXX)

# Use C++20
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Put executables in bin/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

set(LIB_DIR lib)
set(CPP_COMMON_SRC_DIR ${LIB_DIR}/cpp-common)
set(SOURCE_DIR src)

# The older layer-based code (src/L2_datalink, src/L3_network, src/L4_transport,
# src/common) and tests/test-notepad.cpp are not part of the default build :
# they are not maintained anymore and don't compile as is. v0.1 doesn't depend
# on them.
option(NW_SIM_BUILD_LEGACY "Also build the older layer-based code" OFF)

# --- v0.1 ---
file(GLOB NW_SIM_V0_1_SOURCES CONFIGURE_DEPENDS
  "${SOURCE_DIR}/v0.1/*.cpp"
  "${SOURCE_DIR}/v0.1/*.hpp"
)

add_library(nw-sim-v0.1 STATIC ${NW_SIM_V0_1_SOURCES})

target_include_directories(nw-sim-v0.1 PUBLIC
  ${SOURCE_DIR}
)

# --- v0.1 demo ---
add_executable(v0.1-demo
  "examples/v0.1_demo.cpp"
)

target_link_libraries(v0.1-demo PRIVATE nw-sim-v0.1)

# --- Legacy code (optional) ---
if(NW_SIM_BUILD_LEGACY)
  # Library: cpp_common (git submodule, see README)
  file(GLOB CPP_COMMON_SOURCES
    ${CPP_COMMON_SRC_DIR}/*.cpp
    ${CPP_COMMON_SRC_DIR}/*.hpp
  )

  add_library(cpp-common ${CPP_COMMON_SOURCES})

  target_include_directories(cpp-common PUBLIC
    ${LIB_DIR}
  )

  file(GLOB_RECURSE NW_SIM_LEGACY_SOURCES CONFIGURE_DEPENDS
    "${SOURCE_DIR}/common/*.cpp"
    "${SOURCE_DIR}/common/*.hpp"
    "${SOURCE_DIR}/L2_datalink/*.cpp"
    "${SOURCE_DIR}/L2_datalink/*.hpp"
    "${SOURCE_DIR}/L3_network/*.cpp"
    "${SOURCE_DIR}/L3_network/*.hpp"
    "${SOURCE_DIR}/L4_transport/*.cpp"
    "${SOURCE_DIR}/L4_transport/*.hpp"
  )

  add_library(network-simulator-lib SHARED ${NW_SIM_LEGACY_SOURCES})

  target_link_libraries(network-simulator-lib PUBLIC cpp-common)

  target_include_directories(network-simulator-lib PUBLIC
    ${SOURCE_DIR}
  )

  add_executable(test-notepad
    "tests/test-notepad.cpp"
  )

  target_link_libraries(test-notepad PUBLIC network-simulator-lib)
endif()
