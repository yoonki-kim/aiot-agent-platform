# AIoT Agent Platform 프로젝트 현황 요약

* **최종 업데이트 일자:** 2026-12-26
* **저장소:** `yoonki-kim/aiot-agent-platform` (Apache-2.0 / MIT 공개 오픈소스 코어)
* **협업 규칙 SSOT:** [AGENTS.md](../AGENTS.md)

---

## 📋 문서 개정/수정 이력 (Revision History)

| 버전 (Rev) | 개정/수정 일자 | 작성자 / 부서 | 주요 변경 내역 (Change Description) |
| :---: | :---: | :---: | :--- |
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
* **현재 구현 검증 예제:** `firmware/examples/esp32c6_led_dashboard/`
  * **안전 엔진:** `safety_engine.c` (순수 C11, 호스트 `gcc -Wall -Wextra -Werror` 단위 테스트 **6/6 통과**).
  * **온보딩:** SoftAP Captive Portal (`AIoT-C6-Setup`, `192.168.4.1`, UDP/53 DNS 리다이렉트, OS 프로브 302 리다이렉트, NVS 저장, 연결 15초 후 AP 자동 종료).
  * **빌드 결과 (정량 마진, 로컬 네이티브 ESP-IDF `v5.5.1`):** `esp32c6_led_dashboard.bin` = **`0xe4590` bytes (935,312 B)** / 기본 `factory` 파티션 `0x100000` bytes (1,048,576 B) → **사용률 89.2%, 여유 공간 `0x1ba70` bytes (113,264 B, 10.8% free / `idf.py` 표시 11%)**. *(초기 Docker `release-v5.5` 빌드 `0xebf60` bytes 대비 31,184 B 절감; Phase 1 OTA A/B + TLS + Improv BLE 확장 시 커스텀 `partitions.csv`로 앱 파티션 확장 필요)*

### (2) Hardware Layer (`hardware/`)
* **전압 범위:** **DC 5V / 12V / 24V** 외부 인증 어댑터 전용 (AC 110/220V 직결 배제).
* **현재 검증 보드:** `ESP32-C6 Super Mini (MakerGO)` (`ESP32-C6FH4`, 4MB 내장 Flash, 3.3V 전용 GPIO)
  * `GPIO15`: 온보드 파란색 LED (Strapping Pin — 부팅 직후 안전 `OFF` 강제, 실시간 `Active HIGH / LOW` 전환 지원)
  * `GPIO9`: `BOOT` 버튼 (3초 길게 누름 → Wi-Fi 초기화 및 Captive Portal 재진입)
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
| **검증 펌웨어** | [firmware/examples/esp32c6_led_dashboard/README.md](../firmware/examples/esp32c6_led_dashboard/README.md) | LED On/Off·극성·안전 차단·Captive Portal ESP-IDF 예제 |
| **세션 이력** | [docs/session_history.md](./session_history.md) | 날짜/시간별 작업 히스토리 및 다음 과제 |

---

## 4. 핵심 검토 및 다음 과제 (Action Items)

1. [x] **실물 보드 LED 동작 확인:** ESP32-C6 Super Mini `GPIO15` LED 실물 정상 동작 확인 완료 *(Captive Portal/극성/안전 차단 상세 회귀 검증은 Phase 2 실기 테스트와 연계)*
2. [ ] **Phase 1 착수 (베이스 골격 & 서명 프로파일):** `firmware/components/aiot_safety`·`aiot_profile` 승격, 4 MB A/B OTA `partitions.csv`, `hardware/profiles/esp32c6_supermini_v1.json` 작성 및 단위 테스트/빌드 검증 ([마스터 계획서](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md))
3. [ ] **Phase 2~3 (무선 온보딩 & Outbound TLS MQTT):** SoftAP Captive Portal + 6자리 Claim Code(2A), NimBLE Improv BLE(2B), mTLS MQTT + 자가 서술 Manifest + 내장 온도센서 텔레메트리 구현
4. [ ] **Phase 4~5 (Cloud Remote MCP Gateway & 서명 OTA):** OAuth 2.1(PKCE) Streamable HTTP `/mcp` 10개 Tool 및 Gemini E2E 4종 검증, 서명 A/B OTA(60s 롤백) + 24h Soak Test
5. [ ] **공용 레퍼런스 하드웨어 스펙:** DC 12V/24V 4채널 MOSFET + 센서 포트 3개 회로/BOM 초안 작성 (`hardware/`, Rule 07/10/11 적용)
