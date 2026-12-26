# AGENTS.md — AIoT Agent Platform Engineering & Collaboration Guidelines

This file is the **single auto-loaded source of truth (SSOT)** for technical conventions, hardware safety guardrails, and AI collaboration rules in this repository. For the full Korean playbook and templates, see [AI_협업_표준_규칙_및_초기화_가이드.md](./AI_협업_표준_규칙_및_초기화_가이드.md).

## 📋 문서 개정/수정 이력 (Revision History)

| 버전 (Rev) | 개정/수정 일자 | 작성자 / 부서 | 주요 변경 내역 (Change Description) |
| :---: | :---: | :---: | :--- |
| **Rev 1.2** | 2026-12-26 | AIoT Agent Platform Contributors | • 이력 관리 역순(최신 항목 최상단 배치) 원칙을 Rule 01(세션 이력) 및 Rule 04(개정이력 표)에 명문화 |
| **Rev 1.1** | 2026-12-26 | AIoT Agent Platform Contributors | • 3-Tier AI 협업 표준 규칙(Rule 01~12) 통합 반영 (세션 연속성, 선제시 후착수, 상대경로/Mermaid, `YYMMDD-NN`·개정이력, 바이너리 5단계, `scratch/` 격리, 데이터시트 검증, SSOT 동기화, QCD/정량 마진, RFQ BOM, Git 위생) 및 Captive Portal 폴백·HAL Dry-Run 원칙 보강 |
| **Rev 1.0** | 2026-12-25 | AIoT Agent Platform Contributors | • 공개 오픈소스 코어 범위, 아키텍처 원칙 7대 항목, 보안 기본선 최초 제정 |

---

## Scope
This is the **public open-source core** repository for a hubless AIoT firmware framework and Remote MCP bridge designed to connect physical devices safely to personal AI agents (**BYOA — Bring Your Own Agent**).

> **Keep this repository strictly technical and public-safe.** Never commit secrets, credentials, Wi-Fi passwords, `sdkconfig`, `.env` files, API tokens, or private business/internal documents (store private business context outside this repository).

---

## Core Architectural & Safety Rules (AIoT Domain — Tier 3)
1. **Hubless connectivity:** Devices connect directly to standard Wi-Fi routers using outbound TLS (MQTT / WSS) with zero requirement for a dedicated local smart-home hub.
2. **Standard provisioning:** Use open **Improv Wi-Fi (BLE / Serial)** for zero-touch onboarding, complemented by a **SoftAP Captive Portal fallback** (`WIFI_MODE_APSTA` + DNS redirect + NVS persistence) for universal compatibility across iOS Safari, Android, Windows, and macOS.
3. **BYOA via Remote MCP:** Expose device capabilities through **Model Context Protocol (MCP)** secured with **OAuth 2.1 + PKCE**, separating `read_only` telemetry tools from `actuate` control tools. Prefer Cloud-Terminated Remote MCP Gateway for multi-device aggregation, Device Shadow availability, and reduced MCU footprint.
4. **Permissive licensing:** Keep core firmware and protocol components **Apache-2.0 / MIT** (`ESP-IDF`, `espressif/mcp-c-sdk`, `Improv Wi-Fi`). Do **not** merge GPLv3 code (such as ESPHome's C++ device runtime) into the core firmware; place any ESPHome compatibility adapters in a separate package/repo.
5. **Low-voltage DC hardware scope:** Reference hardware designs target **DC 5V / 12V / 24V** using external certified power adapters. Do not add direct AC 110/220V mains switching schematics to the core reference hardware.
6. **Hardware Safety Guardrails (mandatory):**
   - Every actuator channel must enforce firmware-side hard limits regardless of AI/cloud commands: `max_duration_sec`, `min_cooldown_sec`, `daily_max_count`, and sensor-linked cutoff conditions (e.g., dry-run / water-level / over-temperature).
   - Default all actuator outputs to safe **OFF** states during boot/reset via hardware pull-down resistors and enable the hardware watchdog timer (`TWDT`).
7. **Configuration-driven firmware & HAL Dry-Run:**
   - Favor a single generic base firmware image configured via signed JSON capability/pinmap/safety profiles over per-device C++ forks.
   - Isolate safety engines and device logic into hardware-independent C modules (HAL) so host unit tests (e.g., `gcc`) run cleanly without physical hardware attached.
8. **IEC electrical documentation conventions (`hardware/`):** Follow **IEC 60617** (symbols), **IEC 81346** (`=위치+기능-기기` structured tags), and **IEC 61082** (documentation). Route power top-to-bottom, signals left-to-right, and avoid 4-way wire crosses (use 3-way T-junctions).

## Security Basics
- Unique per-device identity/credentials (X.509 client cert or device token); never hardcode shared secrets.
- Signed OTA firmware updates with A/B partition rollback.

---

## AI Collaboration Protocol (Tier 1 & Tier 2 — Rules 01~12)

### Rule 01. Session Context Continuity
- **On session start:** Read [docs/session_history.md](./docs/session_history.md) and [docs/project_status.md](./docs/project_status.md) first to recover prior decisions, specs, and `Next Action Items`.
- **On task/session completion:** Prepend (newest entry at the top) date, time, work summary, changed files, verification results, and `Next Action Items` to `docs/session_history.md`, and keep `docs/project_status.md` current.

### Rule 02. Plan-Confirm-Execute
- Before creating/editing files, modifying firmware/hardware specs, or committing/pushing, present the analysis and concrete plan to the user first and proceed upon confirmation.

### Rule 03. Language, Relative Links & Diagram Split
- **Language:** Write collaboration responses, planning notes, and status/history docs in **Korean** by default (keep code, identifiers, API fields, and conventional commit messages concise and standard).
- **Links inside `.md` docs:** Use clean **relative paths** (`./`, `../`) to prevent broken links across GitHub and Markdown viewers.
- **Diagrams:** Use **ASCII/Unicode diagrams or tables** in chat replies; use fenced **`mermaid`** code blocks inside `.md` documentation.

### Rule 04. Document Naming & Revision History
- Canonical specs/guides/tracking docs keep clear names (`spec-*.md`, `guide-*.md`, `project_status.md`, `session_history.md`).
- Dated technical reviews, reports, and design records under `docs/` follow **`YYMMDD-NN_문서제목.md`** (e.g., `261226-01_전원부_설계_검토서.md`).
- Every major Markdown document must include a **Revision History** table near the top (`Rev` | `Date` | `Author` | `Change Description`), ordered **newest-first** (latest `Rev` row at the top).

### Rule 05. Binary File 5-Step Workflow (Excel / PPTX / PDF / KiCad)
1. Parse and inspect the binary via Python script in `scratch/`.
2. Export a 100% text specification into `docs/` for diffing and review.
3. Propose concrete revisions as Markdown/tables.
4. Obtain explicit user confirmation.
5. Generate a non-destructive version-bumped file (`v1.0` → `v1.1`) and verify formulas/data integrity.

### Rule 06. Local `scratch/` Isolation & Non-Destructive Versioning
- Store one-off parsing, generation, and verification scripts only under repo-local `scratch/` (excluded via `.gitignore`).
- Do not overwrite milestone hardware/BOM/report artifacts; bump version tags instead.

### Rule 07. Fact-First Datasheet Verification (Anti-Hallucination)
- Never guess part numbers, pinouts, strapping pins, voltage/current limits, connector footprints, or dimensions. Cross-check against official datasheets, reference schematics, or component specs and cite the source.

### Rule 08. Single Source of Truth (SSOT) Cascade Sync
- When core specs change (pinmap, safety limits, protocol, parts), list impacted artifacts and sync `docs/spec-*` ↔ JSON device profiles ↔ `firmware/`/`cloud/` ↔ `hardware/` BOM & schematics ↔ `docs/project_status.md` together.

### Rule 09. Technical Decision QCD Matrix
- Compare multiple alternatives (`Option A / B / C`) across **Q (Quality/Safety/Performance)**, **C (Cost)**, and **D (Delivery/Lead Time/Maintainability)** before locking major architectural or component choices.

### Rule 10. Quantitative Engineering Margins
- Replace vague qualifiers with numbers and formulas: load ratios (%), safety factors, power/current budgets, Flash/RAM usage and free headroom (%), and timeout/cooldown margins.

### Rule 11. Procurement-Ready (RFQ) BOM Completeness
- Map every BOM entry in `hardware/` 1:1 with: item name, manufacturer, full part number, rating/spec, quantity, reference unit cost, and supplier/ordering link.

### Rule 12. Git Hygiene, Large-File Protection & Public-Safety Audit
- Maintain `git config core.quotepath false` so Korean filenames render cleanly.
- Before staging or pushing: scan for files **>= 50MB**, temporary/lock files (`~$*`, `*.bak`, `*.tmp`), `sdkconfig`, `build/`, `scratch/`, secrets/tokens, and private business content.

---

## Repository Layout
- `AGENTS.md` — Single auto-loaded engineering & AI collaboration guidelines (SSOT)
- `AI_협업_표준_규칙_및_초기화_가이드.md` — Full Korean 3-Tier AI collaboration playbook & bootstrapper
- `docs/` — Public technical specs (`spec-*.md`), guides (`guide-*.md`), dated reviews (`YYMMDD-NN_*.md`), `project_status.md`, `session_history.md`, and `images/`
- `firmware/` — Apache-2.0 ESP-IDF base firmware core and hardware verification examples
- `cloud/` — Lightweight MQTT / Remote MCP gateway reference
- `hardware/` — Low-voltage DC reference board specs, schematics, and JSON device profiles
- `scratch/` — Local one-off scripts (ignored by Git)
