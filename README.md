# AIoT Agent Platform

Open-source, **hubless AIoT firmware core & Remote MCP bridge** with built-in **hardware safety guardrails** — built for connecting low-voltage DC devices directly to personal AI agents (Gemini, Claude, ChatGPT, Antigravity, local agents).

## Key Goals

- **Zero-touch provisioning:** Configure Wi-Fi via **Improv Wi-Fi (BLE / Serial)** and auto-register device capability manifests.
- **Hubless cloud connectivity:** Outbound TLS (`MQTT` / `WSS`) straight from the ESP32 to the cloud bridge — no dedicated home hub required.
- **BYOA (Bring Your Own Agent) via MCP:** Expose device sensors and actuators as standard **Model Context Protocol (MCP)** tools secured by OAuth 2.1 + PKCE.
- **Hardware Safety Guardrails:** Enforce firmware-level hard caps (`max_duration_sec`, `min_cooldown_sec`, `daily_max_count`, dry-run/thermal cutoffs) so AI hallucinations can never cause physical damage.
- **Generic base firmware + JSON profiles:** Reuse one Apache-2.0 firmware image across multiple devices (plant watering, terrarium/vivarium control, DC grow lighting, pet waterers, retrofit modules) by swapping signed JSON pinmap & safety profiles.

## Repository Structure

```text
aiot-agent-platform/
├── AGENTS.md                   # Engineering conventions & safety rules
├── docs/
│   └── spec-architecture.md    # 3-tier hubless AIoT + Remote MCP architecture spec
├── firmware/                   # Apache-2.0 ESP-IDF + mcp-c-sdk + Improv BLE core
├── cloud/                      # Remote MCP gateway & MQTT bridge reference
└── hardware/                   # Low-voltage DC reference board specs & JSON profiles
```

## License

Core framework, firmware, and reference specifications are intended under permissive licensing (**Apache-2.0 / MIT**). See [AGENTS.md](AGENTS.md) for licensing boundaries regarding external GPLv3 ecosystems.

## Status

🚧 **Early architecture & prototype stage.** Contributions, issues, and hardware profile discussions will open as the Phase 1 reference firmware lands.
