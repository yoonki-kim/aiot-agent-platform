# AIoT Agent Platform

Open-source, **hubless AIoT firmware core & Remote MCP bridge** with built-in **hardware safety guardrails** — built for connecting low-voltage DC devices directly to personal AI agents (Gemini, Claude, ChatGPT, Antigravity, local agents).

## Key Goals

- **Zero-touch provisioning:** Configure Wi-Fi via **Improv Wi-Fi (BLE / Serial)** with a **SoftAP Captive Portal fallback** for universal compatibility across iOS Safari, Android, Windows, and macOS, and auto-register device capability manifests.
- **Hubless cloud connectivity:** Outbound TLS (`MQTT` / `WSS`) straight from the ESP32 to the cloud bridge — no dedicated home hub required.
- **BYOA (Bring Your Own Agent) via MCP:** Expose device sensors and actuators as standard **Model Context Protocol (MCP)** tools secured by OAuth 2.1 + PKCE.
- **Hardware Safety Guardrails:** Enforce firmware-level hard caps (`max_duration_sec`, `min_cooldown_sec`, `daily_max_count`, dry-run/thermal cutoffs) so AI hallucinations can never cause physical damage.
- **Generic base firmware + JSON profiles:** Reuse one Apache-2.0 firmware image across multiple devices (plant watering, terrarium/vivarium control, DC grow lighting, pet waterers, retrofit modules) by swapping signed JSON pinmap & safety profiles.

## Repository Structure

```text
aiot-agent-platform/
├── AGENTS.md                           # Single auto-loaded engineering & AI collaboration guidelines (SSOT)
├── AI_협업_표준_규칙_및_초기화_가이드.md  # Full Korean 3-Tier AI collaboration playbook & bootstrapper
├── docs/
│   ├── spec-architecture.md            # 3-tier hubless AIoT + Remote MCP architecture spec
│   ├── guide-esp32c6-led-gemini-flow.md # ESP32-C6 GPIO15 LED -> Gemini control guide
│   ├── 261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md # Phase 0 (WO-000) hardware verification as-built baseline
│   ├── 261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md # End-to-end ESP32-C6 factory-to-Gemini firmware plan
│   ├── project_status.md               # Project status summary & quantitative margins
│   ├── session_history.md              # Session work log (newest-first)
│   └── images/                         # Diagrams & demo media
├── firmware/                           # Standard ESP-IDF v5.5 project root (single generic base firmware)
│   ├── CMakeLists.txt
│   ├── partitions.csv                  # 4 MB custom A/B OTA partition table
│   ├── sdkconfig.defaults              # Chip-agnostic defaults
│   ├── sdkconfig.defaults.esp32c6      # ESP32-C6 target defaults
│   ├── main/                           # app_main.c (safe OFF boot, fallback profile, TWDT)
│   ├── components/                     # Auto-discovered components (aiot_safety/profile/manifest/cmd_router/lifecycle/hal/onboarding)
│   ├── tests/                          # Host pure C11 unit tests (no hardware required)
│   ├── tools/                          # Profile Ed25519 signing & mfg_nvs generation helpers
│   └── examples/
│       └── esp32c6_led_dashboard/      # ESP-IDF v5.5 LED dashboard, safety engine & Captive Portal example (Phase 0 ref)
├── cloud/                              # Remote MCP gateway & MQTT bridge reference
└── hardware/
    └── profiles/                       # Signed JSON device profiles (esp32c6_supermini_v1.json)
```

## License

Core framework, firmware, and reference specifications are intended under permissive licensing (**Apache-2.0 / MIT**). See [AGENTS.md](./AGENTS.md) for licensing boundaries regarding external GPLv3 ecosystems.

## Status

🚧 **Early architecture & prototype stage.** Contributions, issues, and hardware profile discussions will open as the Phase 1 reference firmware lands.
