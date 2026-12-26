#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
BIN_OUT="/tmp/aiot_test_phase1"

cd "${REPO_ROOT}"

gcc -Wall -Wextra -Werror -std=c11 -O2 \
    -Ifirmware/components/aiot_safety/include \
    -Ifirmware/components/aiot_profile/include \
    -Ifirmware/components/aiot_manifest/include \
    -Ifirmware/components/aiot_cmd_router/include \
    -Ifirmware/components/aiot_lifecycle/include \
    firmware/components/aiot_safety/src/aiot_safety.c \
    firmware/components/aiot_profile/src/aiot_json.c \
    firmware/components/aiot_profile/src/aiot_ed25519.c \
    firmware/components/aiot_profile/src/aiot_profile.c \
    firmware/components/aiot_manifest/src/aiot_manifest.c \
    firmware/components/aiot_cmd_router/src/aiot_cmd_router.c \
    firmware/components/aiot_lifecycle/src/aiot_lifecycle.c \
    firmware/tests/test_phase1.c \
    -o "${BIN_OUT}"

"${BIN_OUT}"
