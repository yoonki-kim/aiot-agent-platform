# Architecture Specification — Hubless AIoT + Remote MCP

## Overview

This specification defines the 3-tier architecture connecting low-voltage DC IoT hardware to personal AI agents over **Model Context Protocol (MCP)** without requiring a dedicated local hub.

```mermaid
flowchart LR
    subgraph Device["1. Device Layer (ESP32-C3 / C6 / S3, Apache-2.0)"]
        direction TB
        PROV["Improv Wi-Fi (BLE / Serial)<br/>Zero-Touch Provisioning"]
        CORE["ESP-IDF + mcp-c-sdk<br/>JSON Capability Manifest"]
        SAFE["Hardware Safety Guardrails<br/>(Max-On-Time, Cooldown, Cutoffs)"]
        IO["DC 5-24V I/O<br/>(MOSFET / Relay / UART Retrofit)"]
        PROV --> CORE --> SAFE --> IO
    end

    subgraph Cloud["2. Cloud Bridge Layer"]
        direction TB
        BROKER["MQTT / WSS Broker (mTLS)<br/>Device Shadow & Telemetry"]
        POLICY["Policy & Approval Engine<br/>(Scope Separation & Human Approval)"]
        MCPGW["Remote MCP Gateway<br/>(OAuth 2.1 + PKCE)"]
        BROKER <--> POLICY <--> MCPGW
    end

    subgraph Client["3. Client Layer (BYOA)"]
        direction TB
        AGENT["Personal AI Agent<br/>(Gemini / Claude / ChatGPT / Local)"]
        PWA["Lightweight Onboarding Web/PWA<br/>(Web Bluetooth + Manual Emergency Stop)"]
        AGENT <-->|"Remote MCP (HTTPS)"| MCPGW
        PWA <-->|"BLE Setup"| PROV
        PWA <-->|"Status / Override"| Cloud
    end

    Device <-->|"Outbound TLS"| BROKER
```

## Hardware Safety Guardrails (3-Layer Defense)

1. **Firmware hard caps (non-bypassable):**
   - `max_duration_sec`: maximum continuous activation time per command.
   - `min_cooldown_sec`: minimum wait interval between activations.
   - `daily_max_count` / `daily_max_duration_sec`: daily actuation budget.
   - Sensor interlock cutoffs (e.g., water-level empty cutoff, thermal over-limit cutoff).
2. **Hardware failsafes:**
   - Pull-down resistors on all MOSFET/relay gate drivers so outputs default **OFF** during reset/boot.
   - Hardware watchdog timer to recover safely from hung tasks.
3. **Cloud scope & approval:**
   - Separate MCP tools into `read_only` (telemetry/status) and `actuate` (physical control).
   - High-risk threshold overrides require explicit user confirmation before dispatch.

## Security Baseline

- Unique per-device identity (no hardcoded shared secrets across devices).
- OAuth 2.1 + PKCE on Remote MCP endpoints with revocable per-device/per-group scopes.
- Cryptographically signed OTA firmware images with A/B partition rollback.
