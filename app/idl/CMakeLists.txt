cmake_minimum_required(VERSION 3.10)
project(app LANGUAGES C CXX)

find_package(Protobuf REQUIRED)

message (STATUS " Binary DIR: ${CMAKE_CURRENT_BINARY_DIR}")
# Set where to find your .proto files
set(PROTO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/proto")

message (STATUS "${PROTO_DIR}")

# Optional external proto root (e.g., third_party deps). Can be provided via:
# - CMake argument: -DEXTERNAL_PROTO_DIR=/path/to/proto
# - Environment variable: EXTERNAL_PROTO_DIR
if(NOT DEFINED EXTERNAL_PROTO_DIR AND DEFINED ENV{EXTERNAL_PROTO_DIR})
  set(EXTERNAL_PROTO_DIR "$ENV{EXTERNAL_PROTO_DIR}")
endif()
if(DEFINED EXTERNAL_PROTO_DIR)
  message(STATUS "Using external proto dir: ${EXTERNAL_PROTO_DIR}")
endif()

# Discover proto files
file(GLOB PROTO_TW_FILES
  "${PROTO_DIR}/tw/*.proto"
)
list(FILTER PROTO_TW_FILES EXCLUDE REGEX ".*/tw/cli\\.proto$")
file(GLOB PROTO_CORE_FILES
  "${PROTO_DIR}/gnmi/*.proto"
  "${PROTO_DIR}/gnmi_ext/*.proto"
  "${PROTO_DIR}/collector/*.proto"
  "${PROTO_DIR}/system/*.proto"
  "${PROTO_DIR}/cert/*.proto"
  "${PROTO_DIR}/interface/tmac/*.proto"
  "${PROTO_DIR}/file/*.proto"
  "${PROTO_DIR}/common/*.proto"
  "${PROTO_DIR}/types/*.proto"
  "${PROTO_DIR}/grpc/*.proto"
  "${PROTO_DIR}/target/*.proto"
)

set(PROTO_FILES
  ${PROTO_TW_FILES}
  ${PROTO_CORE_FILES}
)

message(STATUS "Proto files: ${PROTO_FILES}")
message (STATUS "SRC_DIR: ${CMAKE_CURRENT_SOURCE_DIR}")

# Make generated headers visible to parents (e.g., middleware, app)
set(PROTO_INCLUDE_DIRS ${CMAKE_CURRENT_BINARY_DIR} ${PROTO_DIR} PARENT_SCOPE)

# Ensure protoc can resolve imports from our repo and optional external tree
set(PROTOBUF_IMPORT_DIRS ${PROTO_DIR})
if(DEFINED EXTERNAL_PROTO_DIR AND EXISTS "${EXTERNAL_PROTO_DIR}")
  list(APPEND PROTOBUF_IMPORT_DIRS "${EXTERNAL_PROTO_DIR}")
endif()

# Generate outputs using import-relative paths (avoid per-file dir append)
set(PROTOBUF_GENERATE_CPP_APPEND_PATH FALSE)
#
# Ensure proto3 optional support by forcing a protoc wrapper that injects the flag.
set(PROTOC_WRAPPER "${PROTO_DIR}/protoc_wrapper.sh")
if(EXISTS "${PROTOC_WRAPPER}")
  set(Protobuf_PROTOC_EXECUTABLE "${PROTOC_WRAPPER}")
  set(PROTOBUF_PROTOC_EXECUTABLE "${PROTOC_WRAPPER}")
endif()
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_FILES})

message(STATUS " SRCS: ${PROTO_SRCS}")
message(STATUS " HDRS: ${PROTO_HDRS}")
# this will generate libgnmi.a file 
add_library(gnmi STATIC ${PROTO_SRCS} ${PROTO_HDRS})
target_link_libraries(gnmi ${PROTOBUF_LIBRARIES})
message (STATUS " " ${CMAKE_CURRENT_BINARY_DIR}) 
target_include_directories(gnmi PUBLIC
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CMAKE_CURRENT_BINARY_DIR}/proto
)

