load("//tools/rules:cpp_proto_rules.bzl", "cpp_proto_library")
load("//tools/rules:python_proto_rules.bzl", "py_proto_compile")

package(default_visibility = ["//visibility:public"])

cpp_proto_library(
    name = "stats_config_alarm_proto",
    protos = [
        "stats_config_alarm.proto",
    ],
    with_grpc = False,
    deps = [
        ":common_status_proto",
        "//interface/tmac:alarm",
        "//third_party/openconfig/gnmi:gnmi_proto",
    ],
)

cpp_proto_library(
    name = "tnmi_central_proto",
    protos = [
        "tnmi_central.proto",
    ],
    with_grpc = True,
)

cpp_proto_library(
    name = "tnmi_dialout_proto",
    protos = [
        "tnmi_dialout.proto",
    ],
    with_grpc = True,
    deps = [
        ":common_status_proto",
        "//third_party/openconfig/gnoi:gnoi_file_proto",
        "//third_party/openconfig/gnoi:gnoi_system_proto",
    ],
)

cpp_proto_library(
    name = "devmgr_proto",
    protos = [
        "devmgr.proto",
    ],
    with_grpc = False,
    deps = [
        ":stats_config_alarm_proto",
        ":tnmi_dialout_proto",
    ],
)

cpp_proto_library(
    name = "sysmgr_proto",
    protos = [
        "sysmgr.proto",
    ],
    with_grpc = False,
    deps = [
        ":common_status_proto",
    ],
)

cpp_proto_library(
    name = "cli_proto",
    protos = [
        "cli.proto",
    ],
    with_grpc = True,
)

py_proto_compile(
    name = "cli_proto_py",
    protos = [
        "cli.proto",
    ],
    with_grpc = True,
)

cpp_proto_library(
    name = "common_status_proto",
    protos = [
        "common.proto",
    ],
    with_grpc = False,
)

cpp_proto_library(
    name = "tnoi_diag_proto",
    proto_compile_args = {"protoc_flags": ["--experimental_allow_proto3_optional"]},
    protos = [
        "tnoi_diag.proto",
    ],
    with_grpc = True,
    deps = [
        "//third_party/openconfig/gnoi:gnoi_system_proto",
        "//third_party/proto/grpc:status_proto",
    ],
)

py_proto_compile(
    name = "tnoi_diag_py",
    protoc_flags = ["--experimental_allow_proto3_optional"],
    protos = [
        "tnoi_diag.proto",
    ],
    with_grpc = True,
    deps = [
        "//third_party/openconfig/gnoi:gnoi_system_proto_py",
        "//third_party/proto/grpc:status_proto_py",
    ],
)

py_proto_compile(
    name = "common_status_py",
    protos = [
        "common.proto",
    ],
    with_grpc = False,
)

cpp_proto_library(
    name = "tnoi_cert_proto",
    protos = [
        "tnoi_cert.proto",
    ],
    with_grpc = True,
    deps = [
        "//third_party/openconfig/gnoi:gnoi_cert_proto",
        "//third_party/proto/grpc:status_proto",
    ],
)

cpp_proto_library(
    name = "tnoi_security_proto",
    protos = [
        "tnoi_security.proto",
    ],
    with_grpc = True,
)

cpp_proto_library(
    name = "tnoi_interface_proto",
    protos = [
        "tnoi_interface.proto",
    ],
    with_grpc = True,
    deps = [
        "//third_party/openconfig/gnoi:gnoi_types_proto",
    ],
)

cpp_proto_library(
    name = "tnoi_telemetry_proto",
    proto_compile_args = {"protoc_flags": ["--experimental_allow_proto3_optional"]},
    protos = [
        "tnoi_telemetry.proto",
    ],
    with_grpc = True,
    deps = [],
)

py_proto_compile(
    name = "tnoi_interface_py",
    protos = [
        "tnoi_interface.proto",
    ],
    with_grpc = True,
    deps = [
        "//third_party/openconfig/gnoi:gnoi_types_proto_py",
    ],
)

py_proto_compile(
    name = "tnoi_telemetry_py",
    protos = [
        "tnoi_telemetry.proto",
    ],
    with_grpc = True,
    deps = [
        "//third_party/openconfig/gnoi:gnoi_types_proto_py",
    ],
)
