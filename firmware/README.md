# AIoT Base Firmware (`firmware/`)

Standard ESP-IDF v5.5 project root for the single generic **ESP32-C6 Super Mini (4 MB Flash)** base firmware image with custom A/B OTA partition table, auto-discovered `components/`, and safe fallback boot.

## Components (`components/`)

- `aiot_safety` — multi-channel pure C11 safety engine & rejection counters
- `aiot_profile` — zero-`malloc` JSON parser, RFC 8032 Ed25519 verifier, profile canonicalizer & safe fallback
- `aiot_manifest` — Capability Manifest / State / ACK / Telemetry JSON serializers
- `aiot_cmd_router` — command parser, `expires_at` replay guard, 16-entry LRU idempotency cache

## Configuration Files

- `sdkconfig.defaults` — chip-agnostic base settings (custom partition table, TWDT 10s, `-Os`, app rollback)
- `sdkconfig.defaults.esp32c6` — ESP32-C6 target defaults (4 MB Flash, USB Serial/JTAG console), auto-loaded by `idf.py set-target esp32c6`

## Factory Identity Model (Option B — Single Generic Image)

- All boards are flashed with the **exact same single firmware image** (`mfg_nvs` ships empty).
- `device_id` is automatically derived from the 6-byte factory eFuse MAC-48 via `esp_read_mac(mac, ESP_MAC_EFUSE_FACTORY)` (`esp32c6-mini-<mac12>`), unless overridden in `mfg_nvs`.
- On first online connection (Phase 3), the device generates its own ECDSA P-256 keypair on-chip, sends a CSR via a restricted Bootstrap Claim Cert, and saves the issued unique X.509 mTLS certificate into `mfg_nvs` (`0x011000`, preserved across 10s factory reset and A/B OTA).

## Partition Table (`partitions.csv`, 4 MB)

- `0x009000` `nvs` (24 KB)
- `0x00F000` `otadata` (8 KB)
- `0x011000` `mfg_nvs` (24 KB)
- `0x017000` `nvs_keys` (4 KB, `encrypted` flag reserved)
- `0x018000` `profile` (32 KB)
- `0x020000` `ota_0` (1,920 KB, 64 KB aligned)
- `0x200000` `ota_1` (1,920 KB, 64 KB aligned)
- `0x3E0000` `storage` (64 KB)
- `0x3F0000` `coredump` (64 KB)

## Build & Verify

```bash
# Host pure C11 unit tests (no hardware required)
./tests/run_host_tests.sh

# Validate partition table
python3 "$IDF_PATH/components/partition_table/gen_esp32part.py" partitions.csv /tmp/partitions.bin

# Cross-compile for ESP32-C6
idf.py set-target esp32c6
idf.py build
idf.py size
```
