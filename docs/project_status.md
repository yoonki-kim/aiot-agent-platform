# AIoT Agent Platform 프로젝트 현황 요약

* **최종 업데이트 일자:** 2026-12-26
* **저장소:** `yoonki-kim/aiot-agent-platform` (Apache-2.0 / MIT 공개 오픈소스 코어)
* **협업 규칙 SSOT:** [AGENTS.md](../AGENTS.md)

---

## 📋 문서 개정/수정 이력 (Revision History)

| 버전 (Rev) | 개정/수정 일자 | 작성자 / 부서 | 주요 변경 내역 (Change Description) |
| :---: | :---: | :---: | :--- |
| **Rev 1.9** | 2026-12-26 | AIoT Agent Platform Contributors | • **Phase 2A 실물 검증 100% PASS** (`AIoT-C6-E420` Captive Portal + Claim Code/QR + 15s 종료 후 `free_heap = 297,216~298,160 B` / `largest_block = 262,144~270,336 B`, 10s 자동 소등, 999s 차단, `BOOT` 짧게/3s/10s 리셋 `mfg_nvs` 보존, `TWDT` 0건) 및 Phase 2B 인계 상태 동기화 |
| **Rev 1.8** | 2026-12-26 | AIoT Agent Platform Contributors | • **Phase 1 커밋·푸시(`69d8fe3`) 완료** 및 **Phase 2A 구현·빌드 완료**(실물 검증 대기): `aiot_lifecycle`, `aiot_hal`, `aiot_onboarding`(Captive Portal `AIoT-C6-<MAC4>` + Claim Code/QR + 15s 종료), 호스트 **7/7 PASS**, `aiot_base_firmware.bin` = **`0xd7750` B (여유 `55.1%`)** |
| **Rev 1.7** | 2026-12-26 | AIoT Agent Platform Contributors | • Phase 1 실물 스모크 테스트 최종 PASS(`ESP32-C6FH4 rev v0.2`, 9개 파티션 부팅, `device_id=esp32c6-mini-9888e072e420`, `Free heap: 452,772 B`, LED 안전 `OFF` 유지) 및 ESP32-C6 8바이트 EUI-64 스택 오버플로 수정(`esp_read_mac(..., ESP_MAC_EFUSE_FACTORY)`, `0x2a140` B / 여유 `91.2%`) |
| **Rev 1.6** | 2026-12-26 | AIoT Agent Platform Contributors | • **Option B(100% 단일 공용 공장 이미지 + eFuse MAC 자동 `device_id` + 최초 접속 시 CSR 동적 인증서 발급 → `mfg_nvs` 자가 저장)** 확정 반영 (`app_main.c`·`261226-01 Rev 1.4`·`firmware/tools/README.md`), `gen_mfg_nvs.sh` 드라이런 PASS 및 재빌드 실측(`0x29bf0` B / 여유 `91.3%`) |
| **Rev 1.5** | 2026-12-26 | AIoT Agent Platform Contributors | • `firmware/base/`를 **ESP-IDF 공식 표준 루트(`firmware/`)**로 승격(`EXTRA_COMPONENT_DIRS` 제거, `components/` 자동 인식, `sdkconfig.defaults.esp32c6` 분리) 및 재빌드 실측 확인 |
| **Rev 1.4** | 2026-12-26 | AIoT Agent Platform Contributors | • **Phase 1 완료:** 순수 C11 공용 컴포넌트 4종(`aiot_safety`, `aiot_profile`, `aiot_manifest`, `aiot_cmd_router`), 4 MB A/B OTA `firmware/base/`(`aiot_base_firmware.bin` `0x27990` B / 여유 `91.8%`), `hardware/profiles/esp32c6_supermini_v1.json`, `firmware/tools/` 구현 및 검증 완료<br/>• 회로도 교차 검증으로 `GPIO15` **`active_low: false` (Active HIGH)** 확정 |
| **Rev 1.3** | 2026-12-26 | AIoT Agent Platform Contributors | • Phase 0(`WO-000`) 하드웨어 기본 검증 완료 기준서([261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md](./261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md)) 소급 추가 및 원격 기획 ↔ IDE 구현 2-Track 기준선 동기화 |
| **Rev 1.2** | 2026-12-26 | AIoT Agent Platform Contributors | • 실물 ESP32-C6 Super Mini `GPIO15` LED 정상 동작 확인 완료 반영<br/>• 공장출하 → Gemini 무선 연결·기능 탐색·제어·모니터링 전체 펌웨어 개발 계획서([261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md)) 추가 및 Phase 1~5 로드맵 동기화 |
| **Rev 1.1** | 2026-12-26 | AIoT Agent Platform Contributors | • 로컬 네이티브 ESP-IDF v5.5.1 빌드 실측 마진(`0xe4590` B / 여유 `10.8%`) 반영<br/>• 최신순 이력 관리 규칙(Rule 01/04), `spec-architecture.md`·`README.md` SSOT 동기화 및 로컬 환경(`scratch/`, `core.quotepath`) 초기화 완료 |
| **Rev 1.0** | 2026-12-26 | AIoT Agent Platform Contributors | • 프로젝트 현황 SSOT 초기화<br/>• ESP32-C6 Super Mini LED 대시보드 검증 펌웨어(빌드/단위테스트 통과) 및 Gemini 제어 가이드 반영<br/>• AI 협업 3-Tier 표준 규칙 적용 기록 |

---

## 1. 프로젝트 개요

* **프로젝트명:** AIoT Agent Platform
* **핵심 목표:** 별도 스마트홈 허브 없이 저전압 DC IoT 기기를 개인 AI 에이전트(Gemini, Claude, ChatGPT, Antigravity, 로컬 에이전트)에 표준 **Model Context Protocol (MCP)**로 안전하게 연결하는 **오픈소스 허브리스 펌웨어 코어 & Remote MCP 브리지** 구축.
* **핵심 설계 원칙:**
  1. **Hubless:** 공유기 직결 Outbound TLS (`MQTT` / `WSS`).
  2. **Zero-Touch Onboarding:** **Improv Wi-Fi (BLE / Serial)** 표준 + iOS/범용 환경 대응 **SoftAP Captive Portal** 폴백.
  3. **BYOA + OAuth 2.1 + PKCE:** `read_only`(조회) / `actuate`(물리 제어) 스코프 분리.
  4. **3중 하드웨어 안전 가드레일:** 우회 불가 펌웨어 하드캡(`max_duration_sec`, `min_cooldown_sec`, `daily_max_count`, 센서 인터록), 부팅/리셋 기본 **`OFF`** + 하드웨어 풀다운 + `TWDT`, 클라우드 승인 엔진.
  5. **Apache-2.0 / MIT 단일 베이스 펌웨어:** JSON 디바이스 프로파일 기반 구성, GPLv3 코드 격리.

---

## 2. 주요 시스템 사양 요약

### (1) Device Layer (`firmware/`)
* **타깃 MCU / SDK:** ESP32-C3 / C6 / S3, **ESP-IDF `release-v5.5`** (Apache-2.0).
* **공용 베이스 펌웨어 (Phase 1 푸시 `69d8fe3` · Phase 2A 실물 PASS, ESP-IDF 공식 표준 루트):** `firmware/` + `firmware/components/` (`aiot_safety`, `aiot_profile`, `aiot_manifest`, `aiot_cmd_router`, `aiot_lifecycle`, `aiot_hal`, `aiot_onboarding`)
  * **양산 신원 전략 (Option B):** 100% 단일 공용 공장 이미지 출하(`mfg_nvs` 공란) → `esp_read_mac(mac, ESP_MAC_EFUSE_FACTORY)` 기반 6바이트 MAC-48 `device_id` 자동 생성 → 최초 온라인 시 칩 내부 ECDSA P-256 키쌍 생성·CSR 동적 발급(`mfg_nvs` 영속 저장, Phase 3 구현 예정).
  * **호스트 테스트 & 도구 검증:** `firmware/tests/run_host_tests.sh` (`gcc -Wall -Wextra -Werror -std=c11 -O2`, **7/7 PASS**, RFC 8032 Ed25519 + FSM/Claim 포함), `gen_mfg_nvs.sh` 드라이런(`24,576 B` + 경로 차단 가드 PASS).
  * **Phase 2A 실물 검증 (`ESP32-C6FH4 rev v0.2`, 100% PASS):** `AIoT-C6-E420` Captive Portal → 2.4 GHz 공유기 STA 전환, Claim Code + 무CDN SVG QR 표시, 정확히 **15초 후** SoftAP/DNS 자동 종료(`free_heap = 297,216 ~ 298,160 B`, `largest_block = 262,144 ~ 270,336 B`), `10.000s` 자동 소등, `999s` 차단(`ERR_MAX_DURATION_EXCEEDED`), 내장 온도센서(`37.5 ~ 55.5 °C`), `BOOT` 짧게/3s(Wi-Fi 리셋)/10s(공장 초기화, `mfg_nvs` 보존) 및 `TWDT` 리셋 `0`건.
  * **Phase 2A 빌드 결과 (정량 마진, 로컬 네이티브 `ESP-IDF v5.5.1`):** `aiot_base_firmware.bin` = **`0xd7750` bytes (882,512 B)** / `ota_0` 파티션 `0x1e0000` bytes (1,966,080 B) → **사용률 44.9%, 여유 `0x1088b0` bytes (1,083,568 B, 55.1% free / `idf.py` 표시 55%)**. 부트로더 `0x57e0` B (여유 `31%`), DIRAM `147,118 / 452,112 B (32.54%)`.
* **Phase 0 검증 예제 (원형 보존):** `firmware/examples/esp32c6_led_dashboard/`
  * **안전 엔진:** `safety_engine.c` (순수 C11, 호스트 `gcc -Wall -Wextra -Werror` 단위 테스트 **6/6 통과**).
  * **온보딩:** SoftAP Captive Portal (`AIoT-C6-Setup`, `192.168.4.1`, UDP/53 DNS 리다이렉트, OS 프로브 302 리다이렉트, NVS 저장, 연결 15초 후 AP 자동 종료).
  * **빌드 결과 (정량 마진, 로컬 네이티브 ESP-IDF `v5.5.1`):** `esp32c6_led_dashboard.bin` = **`0xe4590` bytes (935,312 B)** / 기본 `factory` 파티션 `0x100000` bytes (1,048,576 B) → **사용률 89.2%, 여유 공간 `0x1ba70` bytes (113,264 B, 10.8% free / `idf.py` 표시 11%)**. *(초기 Docker `release-v5.5` 빌드 `0xebf60` bytes 대비 31,184 B 절감)*

### (2) Hardware Layer (`hardware/`)
* **전압 범위:** **DC 5V / 12V / 24V** 외부 인증 어댑터 전용 (AC 110/220V 직결 배제).
* **현재 검증 보드:** `ESP32-C6 Super Mini (MakerGO)` (`ESP32-C6FH4`, 4MB 내장 Flash, 3.3V 전용 GPIO)
  * `GPIO15`: 온보드 파란색 LED (Strapping Pin — 부팅 직후 안전 `OFF` 강제, 회로도 `PD2/PR9 1kΩ` 기준 **`active_low: false` / Active HIGH 확정**)
  * `GPIO9`: `BOOT` 버튼 (외부 `R5 10 kΩ` 풀업, Active LOW — 3초 길게 누름 → Wi-Fi 초기화 및 Captive Portal 재진입)
  * `GPIO12 / GPIO13`: USB-C 내장 USB Serial/JTAG (`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`)
* **예정 레퍼런스 하드웨어:** DC 12V/24V 4채널 MOSFET + 센서 포트 3개 공용 제어 보드 (`JSON` 프로파일 교체 방식).

### (3) Cloud Bridge & Client Layer (`cloud/`)
* **권장 구조:** Cloud-Terminated Remote MCP Gateway (Streamable HTTP + OAuth 2.1 + PKCE) ↔ Outbound TLS MQTT Broker (mTLS) + Device Shadow + Policy & Approval Engine.
* **현재 상태:** 아키텍처 명세 및 ESP32-C6 → Gemini 제어 흐름 가이드 작성 완료, PoC 서버 구현 예정.

---

## 3. 관련 기술 및 설계 산출물 목록

| 구분 | 파일 경로 | 설명 |
| :--- | :--- | :--- |
| **협업 규칙 (SSOT)** | [AGENTS.md](../AGENTS.md) | Antigravity 자동 로드 통합 규칙 |
| **협업 플레이북** | [AI_협업_표준_규칙_및_초기화_가이드.md](../AI_협업_표준_규칙_및_초기화_가이드.md) | AIoT 최적화 3-Tier 표준 가이드 |
| **아키텍처 명세** | [docs/spec-architecture.md](./spec-architecture.md) | 3계층 허브리스 AIoT + Remote MCP 아키텍처 |
| **기술 가이드** | [docs/guide-esp32c6-led-gemini-flow.md](./guide-esp32c6-led-gemini-flow.md) | ESP32-C6 Super Mini `GPIO15` LED → Gemini 제어 흐름 |
| **Phase 0 완료 기준서 (WO-000)** | [docs/261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md](./261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md) | 하드웨어 기본 검증 완료 기준선(As-Built), IDE 후속 실기 체크 및 Phase 1 인계 불변 조건 |
| **개발 계획서 (마스터)** | [docs/261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) | 공장출하 → 무선 온보딩 → Gemini 기능 탐색·제어·모니터링·OTA 계획 (Phase 1~5) |
| **Phase 1 베이스 펌웨어** | [firmware/README.md](../firmware/README.md) | ESP-IDF 공식 표준 루트, 4 MB A/B OTA `partitions.csv`, `sdkconfig.defaults(.esp32c6)`, `main/app_main.c` 및 공용 컴포넌트 4종 |
| **프로파일 & 도구** | [hardware/profiles/esp32c6_supermini_v1.json](../hardware/profiles/esp32c6_supermini_v1.json) · [firmware/tools/README.md](../firmware/tools/README.md) | 기본 보드 프로파일(`active_low: false`), Ed25519 서명·`mfg_nvs` 생성 도구 |
| **검증 펌웨어 (Phase 0)** | [firmware/examples/esp32c6_led_dashboard/README.md](../firmware/examples/esp32c6_led_dashboard/README.md) | LED On/Off·극성·안전 차단·Captive Portal ESP-IDF 예제 (원형 보존) |
| **세션 이력** | [docs/session_history.md](./session_history.md) | 날짜/시간별 작업 히스토리 및 다음 과제 |

---

## 4. 핵심 검토 및 다음 과제 (Action Items)

1. [x] **실물 보드 LED 동작 및 회로도 확인:** ESP32-C6 Super Mini `GPIO15` LED 실물 정상 동작 및 회로도 기준 **`active_low: false` (Active HIGH)** 확정 완료 *(잔여 Captive Portal/타이머/차단/`BOOT` 실기 회귀는 Phase 2A 통합)*
2. [x] **Phase 1 완료 (베이스 골격 & 서명 프로파일):** `firmware/`(ESP-IDF 공식 표준 루트) + `components/`(`aiot_safety`·`aiot_profile`·`aiot_manifest`·`aiot_cmd_router`), 4 MB A/B OTA `partitions.csv`, `hardware/profiles/esp32c6_supermini_v1.json`, `firmware/tools/` 구현 및 호스트/빌드 검증 완료 ([마스터 계획서](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md))
3. [x] **Phase 2A 완료 (FSM & SoftAP Captive Portal):** `aiot_lifecycle`, `aiot_hal`, `aiot_onboarding` 구현 및 실물 전 항목(Captive Portal + Claim Code/QR, 15s 종료, 힙 마진, 10s/999s 차단, `BOOT` 짧게/3s/10s 리셋) **100% PASS**
4. [ ] **Phase 2B 착수 (다음 세션):** `aiot_onboarding` 내 **NimBLE Improv Wi-Fi via BLE** (공식 GATT UUID, `BOOT` 1회 클릭 60s 물리 인가, `Identify` 3회 점멸, 완료 후 `esp_bt_mem_release(ESP_BT_MODE_BLE)`) 구현 및 여유 힙(`>= 120 KB`) 실측
5. [ ] **Phase 3 (Outbound TLS mTLS MQTT & Option B CSR):** 칩 내부 ECDSA P-256 키 생성·`provision/csr` 동적 발급, mTLS MQTT + Manifest + 내장 온도센서 텔레메트리 구현
6. [ ] **Phase 4~5 (Cloud Remote MCP Gateway & 서명 OTA):** OAuth 2.1(PKCE) Streamable HTTP `/mcp` 10개 Tool 및 Gemini E2E 4종 검증, 서명 A/B OTA(60s 롤백) + 24h Soak Test
7. [ ] **공용 레퍼런스 하드웨어 스펙:** DC 12V/24V 4채널 MOSFET + 센서 포트 3개 회로/BOM 초안 작성 (`hardware/`, Rule 07/10/11 적용)
