cmake_minimum_required(VERSION 3.16)
project(rosbag2_storage_pb LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
endif()

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(pluginlib REQUIRED)
find_package(rcutils REQUIRED)
find_package(rosbag2_storage REQUIRED)

# Detect rosbag2_storage version across Humble (0.15.x), Jazzy (0.26.x), and Lyrical (0.33.x).
if(DEFINED rosbag2_storage_VERSION_MAJOR)
  set(PB_ROSBAG2_MAJOR "${rosbag2_storage_VERSION_MAJOR}")
else()
  set(PB_ROSBAG2_MAJOR 0)
endif()
if(DEFINED rosbag2_storage_VERSION_MINOR)
  set(PB_ROSBAG2_MINOR "${rosbag2_storage_VERSION_MINOR}")
else()
  set(PB_ROSBAG2_MINOR 0)
endif()
if(DEFINED rosbag2_storage_VERSION_PATCH)
  set(PB_ROSBAG2_PATCH "${rosbag2_storage_VERSION_PATCH}")
else()
  set(PB_ROSBAG2_PATCH 0)
endif()
message(STATUS "Detected rosbag2_storage version: ${PB_ROSBAG2_MAJOR}.${PB_ROSBAG2_MINOR}.${PB_ROSBAG2_PATCH}")

# Locate public C header (pb_fleet.h) and precompiled shared library (libpb_core.so).
set(PB_CORE_INCLUDE_DIR "" CACHE PATH "Directory containing pb_fleet.h")
set(PB_CORE_LIB_DIR "" CACHE PATH "Directory containing libpb_core.so")

find_path(PB_FLEET_HEADER_DIR
  NAMES pb_fleet.h
  HINTS
    "${PB_CORE_INCLUDE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../include"
    "/usr/local/include"
    "/usr/include"
  REQUIRED
)

find_library(PB_CORE_LIBRARY
  NAMES pb_core libpb_core.so
  HINTS
    "${PB_CORE_LIB_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/lib"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../public_release"
    "/usr/local/lib"
    "/usr/lib"
  REQUIRED
)

message(STATUS "Using pb_fleet.h from: ${PB_FLEET_HEADER_DIR}")
message(STATUS "Using libpb_core from: ${PB_CORE_LIBRARY}")

add_library(pb_core SHARED IMPORTED)
set_target_properties(pb_core PROPERTIES
  IMPORTED_LOCATION "${PB_CORE_LIBRARY}"
  IMPORTED_SONAME "libpb_core.so"
)

add_library(pb_storage_plugin SHARED
  src/pb_storage_plugin.cpp
)

target_include_directories(pb_storage_plugin PRIVATE
  "${PB_FLEET_HEADER_DIR}"
)

target_compile_definitions(pb_storage_plugin PRIVATE
  PB_ROSBAG2_MAJOR=${PB_ROSBAG2_MAJOR}
  PB_ROSBAG2_MINOR=${PB_ROSBAG2_MINOR}
  PB_ROSBAG2_PATCH=${PB_ROSBAG2_PATCH}
)

if(rosbag2_storage_VERSION VERSION_GREATER_EQUAL 0.26.0)
  target_link_libraries(pb_storage_plugin PRIVATE
    pb_core
    pluginlib::pluginlib
    rcutils::rcutils
    rosbag2_storage::rosbag2_storage
  )
else()
  target_link_libraries(pb_storage_plugin PRIVATE pb_core)
  ament_target_dependencies(pb_storage_plugin
    pluginlib
    rcutils
    rosbag2_storage
  )
endif()

# Embed $ORIGIN RPATH so ros2 bag loads sibling libpb_core.so with zero LD_LIBRARY_PATH hacks.
get_filename_component(PB_CORE_LIB_REAL_DIR "${PB_CORE_LIBRARY}" DIRECTORY)
set_target_properties(pb_storage_plugin PROPERTIES
  BUILD_RPATH "${PB_CORE_LIB_REAL_DIR}"
  INSTALL_RPATH "$ORIGIN"
  INSTALL_RPATH_USE_LINK_PATH FALSE
)

pluginlib_export_plugin_description_file(rosbag2_storage plugin_description.xml)

install(TARGETS pb_storage_plugin
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install(FILES "${PB_CORE_LIBRARY}"
  DESTINATION lib
  RENAME "libpb_core.so"
  PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE
)

install(FILES "${PB_FLEET_HEADER_DIR}/pb_fleet.h"
  DESTINATION include
)

ament_export_libraries(pb_storage_plugin)
ament_package()
