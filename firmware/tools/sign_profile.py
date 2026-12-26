#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AIoT Agent Platform Contributors
# SPDX-License-Identifier: Apache-2.0
"""Canonicalize, sign, and verify Ed25519 JSON device profiles.

Canonical form matches firmware/components/aiot_profile/src/aiot_profile.c:
  json.dumps(obj_without_top_level_signature, separators=(",", ":"), ensure_ascii=False)
"""

from __future__ import annotations

import argparse
import base64
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any


def canonicalize_profile(data: dict[str, Any]) -> bytes:
    payload = {k: v for k, v in data.items() if k != "signature"}
    text = json.dumps(payload, separators=(",", ":"), ensure_ascii=False)
    return text.encode("utf-8")


def _has_cryptography() -> bool:
    try:
        from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey  # noqa: F401
        return True
    except ImportError:
        return False


def _ensure_openssl() -> str:
    exe = shutil.which("openssl")
    if not exe:
        raise RuntimeError("Neither Python 'cryptography' nor 'openssl' CLI is available.")
    return exe


def cmd_keygen(out_priv: Path, out_pub_hex: Path) -> None:
    if _has_cryptography():
        from cryptography.hazmat.primitives import serialization
        from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

        priv = Ed25519PrivateKey.generate()
        pub = priv.public_key()
        priv_pem = priv.private_bytes(
            encoding=serialization.Encoding.PEM,
            format=serialization.PrivateFormat.PKCS8,
            encryption_algorithm=serialization.NoEncryption(),
        )
        pub_raw = pub.public_bytes(
            encoding=serialization.Encoding.Raw,
            format=serialization.PublicFormat.Raw,
        )
        out_priv.write_bytes(priv_pem)
        os.chmod(out_priv, 0o600)
        out_pub_hex.write_text(pub_raw.hex() + "\n", encoding="utf-8")
        return

    openssl = _ensure_openssl()
    subprocess.run([openssl, "genpkey", "-algorithm", "ED25519", "-out", str(out_priv)], check=True)
    os.chmod(out_priv, 0o600)
    res = subprocess.run(
        [openssl, "pkey", "-in", str(out_priv), "-pubout", "-outform", "DER"],
        check=True,
        capture_output=True,
    )
    # Ed25519 SubjectPublicKeyInfo DER is 44 bytes; last 32 bytes are the raw public key.
    if len(res.stdout) != 44:
        raise RuntimeError(f"Unexpected Ed25519 SPKI DER length: {len(res.stdout)}")
    out_pub_hex.write_text(res.stdout[-32:].hex() + "\n", encoding="utf-8")


def sign_bytes(priv_path: Path, message: bytes) -> bytes:
    if _has_cryptography():
        from cryptography.hazmat.primitives import serialization

        priv = serialization.load_pem_private_key(priv_path.read_bytes(), password=None)
        return priv.sign(message)

    openssl = _ensure_openssl()
    with tempfile.TemporaryDirectory() as td:
        msg_file = Path(td) / "msg.bin"
        sig_file = Path(td) / "sig.bin"
        msg_file.write_bytes(message)
        subprocess.run(
            [
                openssl,
                "pkeyutl",
                "-sign",
                "-inkey",
                str(priv_path),
                "-rawin",
                "-in",
                str(msg_file),
                "-out",
                str(sig_file),
            ],
            check=True,
        )
        return sig_file.read_bytes()


def verify_bytes(pub_raw: bytes, message: bytes, sig: bytes) -> bool:
    if len(pub_raw) != 32 or len(sig) != 64:
        return False

    if _has_cryptography():
        from cryptography.exceptions import InvalidSignature
        from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey

        pub = Ed25519PublicKey.from_public_bytes(pub_raw)
        try:
            pub.verify(sig, message)
            return True
        except InvalidSignature:
            return False

    openssl = _ensure_openssl()
    # RFC 8410 Ed25519 SubjectPublicKeyInfo DER prefix (12 bytes) + 32-byte raw key.
    spki_prefix = bytes.fromhex("302a300506032b6570032100")
    with tempfile.TemporaryDirectory() as td:
        pub_der = Path(td) / "pub.der"
        msg_file = Path(td) / "msg.bin"
        sig_file = Path(td) / "sig.bin"
        pub_der.write_bytes(spki_prefix + pub_raw)
        msg_file.write_bytes(message)
        sig_file.write_bytes(sig)
        res = subprocess.run(
            [
                openssl,
                "pkeyutl",
                "-verify",
                "-pubin",
                "-keyform",
                "DER",
                "-inkey",
                str(pub_der),
                "-rawin",
                "-in",
                str(msg_file),
                "-sigfile",
                str(sig_file),
            ],
            capture_output=True,
        )
        return res.returncode == 0


def main() -> int:
    parser = argparse.ArgumentParser(description="AIoT Ed25519 device profile signer/verifier")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_kg = sub.add_parser("keygen", help="Generate Ed25519 keypair (store outside git!)")
    p_kg.add_argument("--out-priv", required=True, type=Path)
    p_kg.add_argument("--out-pub-hex", required=True, type=Path)

    p_can = sub.add_parser("canonicalize", help="Print canonical JSON bytes")
    p_can.add_argument("profile", type=Path)

    p_sig = sub.add_parser("sign", help="Sign a JSON profile and write signed output")
    p_sig.add_argument("--key", required=True, type=Path)
    p_sig.add_argument("--key-id", default="aiot-profile-root-v1")
    p_sig.add_argument("--in", dest="inp", required=True, type=Path)
    p_sig.add_argument("--out", required=True, type=Path)

    p_ver = sub.add_parser("verify", help="Verify a signed JSON profile")
    p_ver.add_argument("--pub-hex", required=True, help="32-byte Ed25519 public key (hex or path)")
    p_ver.add_argument("profile", type=Path)

    args = parser.parse_args()

    if args.cmd == "keygen":
        cmd_keygen(args.out_priv, args.out_pub_hex)
        print(f"Generated private key: {args.out_priv}")
        print(f"Generated public key (hex): {args.out_pub_hex}")
        return 0

    if args.cmd == "canonicalize":
        data = json.loads(args.profile.read_text(encoding="utf-8"))
        sys.stdout.buffer.write(canonicalize_profile(data))
        return 0

    if args.cmd == "sign":
        data = json.loads(args.inp.read_text(encoding="utf-8"))
        canon = canonicalize_profile(data)
        sig = sign_bytes(args.key, canon)
        if len(sig) != 64:
            print(f"Error: unexpected signature length {len(sig)}", file=sys.stderr)
            return 1
        data["signature"] = {
            "alg": "Ed25519",
            "key_id": args.key_id,
            "value": base64.b64encode(sig).decode("ascii"),
        }
        args.out.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"Signed profile written to: {args.out} ({len(canon)} canonical bytes)")
        return 0

    if args.cmd == "verify":
        pub_arg = args.pub_hex
        pub_path = Path(pub_arg)
        hex_str = pub_path.read_text(encoding="utf-8").strip() if pub_path.is_file() else pub_arg.strip()
        pub_raw = bytes.fromhex(hex_str)
        data = json.loads(args.profile.read_text(encoding="utf-8"))
        sig_obj = data.get("signature", {})
        if sig_obj.get("alg") != "Ed25519":
            print("FAIL: unsupported or missing signature algorithm", file=sys.stderr)
            return 1
        sig = base64.b64decode(sig_obj["value"], validate=True)
        canon = canonicalize_profile(data)
        if verify_bytes(pub_raw, canon, sig):
            print(f"OK: Ed25519 signature valid (key_id={sig_obj.get('key_id')})")
            return 0
        print("FAIL: Ed25519 signature verification failed", file=sys.stderr)
        return 1

    return 1


if __name__ == "__main__":
    raise SystemExit(main())
