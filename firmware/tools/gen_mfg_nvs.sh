#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
# SPDX-License-Identifier: Apache-2.0
#
# Generate a 24 KB (0x6000) mfg_nvs partition binary from a CSV file using ESP-IDF's
# nvs_partition_gen.py. Refuses to write binaries into tracked repository directories.

set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: $0 <input_mfg.csv> <output_mfg_nvs.bin>" >&2
    exit 1
fi

INPUT_CSV="$1"
OUTPUT_BIN="$2"
PARTITION_SIZE="0x6000"

if [[ -z "${IDF_PATH:-}" ]]; then
    echo "Error: IDF_PATH is not set. Source ESP-IDF export.sh first." >&2
    exit 1
fi

if [[ ! -f "${INPUT_CSV}" ]]; then
    echo "Error: Input CSV not found: ${INPUT_CSV}" >&2
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
OUT_DIR="$(cd "$(dirname "${OUTPUT_BIN}")" && pwd)"
OUT_ABS="${OUT_DIR}/$(basename "${OUTPUT_BIN}")"

# Guard against writing identity binaries into tracked repo directories.
case "${OUT_ABS}" in
    "${REPO_ROOT}/scratch/"*)
        ;;
    "${REPO_ROOT}/"*)
        echo "Error: Refusing to write mfg_nvs binary inside tracked repo path: ${OUT_ABS}" >&2
        echo "       Use ${REPO_ROOT}/scratch/, /tmp/, or a directory outside the repo." >&2
        exit 1
        ;;
esac

GEN_PY="${IDF_PATH}/components/nvs_flash/nvs_partition_generator/nvs_partition_gen.py"
if [[ ! -f "${GEN_PY}" ]]; then
    echo "Error: nvs_partition_gen.py not found at ${GEN_PY}" >&2
    exit 1
fi

python3 "${GEN_PY}" generate "${INPUT_CSV}" "${OUT_ABS}" "${PARTITION_SIZE}"
echo "Generated mfg_nvs binary: ${OUT_ABS} (${PARTITION_SIZE} = 24,576 B)"
echo "Flash command (Phase 1+ manual): esptool.py --chip esp32c6 write_flash 0x11000 ${OUT_ABS}"
