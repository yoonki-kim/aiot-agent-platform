# AGENTS.md — AIoT Agent Platform Engineering Guidelines

This file defines technical conventions and safety guardrails for agents and contributors working in this repository.

## Scope
This is the **public open-source core** repository for a hubless AIoT firmware framework and Remote MCP bridge designed to connect physical devices safely to personal AI agents (**BYOA — Bring Your Own Agent**).

> **Keep this repository strictly technical and public-safe.** Never commit secrets, credentials, Wi-Fi passwords, `.env` files, API tokens, or private business/internal documents.

## Core Architectural Rules
1. **Hubless connectivity:** Devices connect directly to standard Wi-Fi routers using outbound TLS (MQTT / WSS) with zero requirement for a dedicated local smart-home hub.
2. **Standard provisioning:** Use open **Improv Wi-Fi (BLE / Serial)** for zero-touch onboarding.
3. **BYOA via Remote MCP:** Expose device capabilities through **Model Context Protocol (MCP)** secured with **OAuth 2.1 + PKCE**, separating `read_only` telemetry tools from `actuate` control tools.
4. **Permissive licensing:** Keep core firmware and protocol components **Apache-2.0 / MIT** (`ESP-IDF`, `espressif/mcp-c-sdk`, `Improv Wi-Fi`). Do **not** merge GPLv3 code (such as ESPHome's C++ device runtime) into the core firmware; place any ESPHome compatibility adapters in a separate package/repo.
5. **Low-voltage DC hardware scope:** Reference hardware designs target **DC 5V / 12V / 24V** using external certified power adapters. Do not add direct AC 110/220V mains switching schematics to the core reference hardware.
6. **Hardware Safety Guardrails (mandatory):**
   - Every actuator channel must enforce firmware-side hard limits regardless of AI/cloud commands: `max_duration_sec`, `min_cooldown_sec`, `daily_max_count`, and sensor-linked cutoff conditions (e.g., dry-run / water-level / over-temperature).
   - Default all actuator outputs to safe **OFF** states during boot/reset via hardware pull-down resistors and enable the hardware watchdog timer.
7. **Configuration-driven firmware:** Favor a single generic base firmware image configured via signed JSON capability/pinmap/safety profiles over per-device C++ forks.

## Security Basics
- Unique per-device identity/credentials (X.509 client cert or device token); never hardcode shared secrets.
- Signed OTA firmware updates with A/B partition rollback.

## Repository Layout
- `docs/` — Public technical specifications (`spec-*.md`)
- `firmware/` — Apache-2.0 ESP-IDF base firmware core
- `cloud/` — Lightweight MQTT / Remote MCP gateway reference
- `hardware/` — Low-voltage DC reference board specs, schematics, and JSON device profiles
