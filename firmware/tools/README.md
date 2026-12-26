# Firmware Provisioning & Signing Tools

> **Security Warning:** Never commit real private keys (`*.pem`, `*.key`), filled CSV files with secrets, or generated `mfg_nvs.bin` images to this public repository. Keep production credentials outside the repo or under ignored `scratch/` for local testing only.

## 1. Device Profile Signing (`sign_profile.py`)

Canonicalizes a JSON device profile (omitting the top-level `"signature"` field and stripping JSON whitespace outside string literals) and signs/verifies using **Ed25519**. Uses Python `cryptography` if installed, or falls back to `openssl` CLI.

```bash
# Generate an Ed25519 keypair outside the repository
./sign_profile.py keygen --out-priv /tmp/aiot_prof_priv.pem --out-pub-hex /tmp/aiot_prof_pub.hex

# Sign hardware/profiles/esp32c6_supermini_v1.json
./sign_profile.py sign \
  --key /tmp/aiot_prof_priv.pem \
  --key-id aiot-profile-root-v1 \
  --in ../../hardware/profiles/esp32c6_supermini_v1.json \
  --out /tmp/esp32c6_supermini_v1.signed.json

# Verify signature
./sign_profile.py verify --pub-hex /tmp/aiot_prof_pub.hex /tmp/esp32c6_supermini_v1.signed.json
```

## 2. Optional `mfg_nvs` Partition Pre-Provisioning (`gen_mfg_nvs.sh`)

> **Production Default (Option B):** The platform ships a **100% identical single generic firmware image** to all boards (`mfg_nvs` empty). Devices auto-derive `device_id` from their factory eFuse Base MAC and self-provision unique ECDSA P-256 mTLS certificates on first online connection via CSR into `mfg_nvs`. Use `gen_mfg_nvs.sh` **only optionally** for local manual mTLS testing or enterprise pre-provisioning (Option A).

Wraps ESP-IDF's `nvs_partition_gen.py` to generate a **24 KB (`0x6000`)** `mfg_nvs` binary matching offset **`0x011000`** in `firmware/partitions.csv`.

1. Copy `mfg_nvs_template.csv` to a secure path outside the repository (or `scratch/`).
2. Fill in X.509 client cert/key, platform Root CA, `claim_secret`, and `profile_pubkey` (`device_id` is optional — omit it to auto-derive from eFuse Base MAC).
3. Run:

```bash
./gen_mfg_nvs.sh /path/to/secure_mfg.csv /path/to/output_mfg_nvs.bin
```

4. Flash manually at `0x11000`:

```bash
esptool.py --chip esp32c6 write_flash 0x11000 /path/to/output_mfg_nvs.bin
```
