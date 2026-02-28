#!/usr/bin/env bash
set -euo pipefail
PROTO_ROOT="$(cd "$(dirname "$0")" && pwd)"
NEW_ARGS=()
for arg in "$@"; do
  if [[ "$arg" == *.proto && "$arg" == "$PROTO_ROOT"/* ]]; then
    rel="${arg#${PROTO_ROOT}/}"
    NEW_ARGS+=("$rel")
  else
    NEW_ARGS+=("$arg")
  fi
done
exec protoc -I "${PROTO_ROOT}" --experimental_allow_proto3_optional "${NEW_ARGS[@]}"

