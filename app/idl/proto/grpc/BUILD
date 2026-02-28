load("//tools/rules:cpp_proto_rules.bzl", "cpp_proto_library")
load("//tools/rules:python_proto_rules.bzl", "py_proto_compile")

package(
    default_visibility = ["//visibility:public"],
    licenses = ["permissive"],
)

cpp_proto_library(
    name = "status_proto",
    protos = [
        "status.proto",
    ],
)

py_proto_compile(
    name = "status_proto_py",
    protos = [
        "status.proto",
    ],
)
