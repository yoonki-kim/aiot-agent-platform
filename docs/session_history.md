# 프로젝트 세션 작업 이력 (Session History)

이 문서는 AIoT Agent Platform 프로젝트의 각 세션별 작업 내용, 검증 결과, 산출물 및 다음 착수 과제를 **최신 세션이 문서 최상단에 오도록 역순으로** 기록합니다.  
**새 세션 시작 시 본 문서와 [docs/project_status.md](./project_status.md)를 가장 먼저 확인하여 이전 컨텍스트를 이어갑니다.**

---

## 📅 [2026-12-26] 세션 4 (14:13 ~ 14:20 KST)

### 1. 작업 개요
* **주요 목표:**
  1. 원격 채팅(기획·작업지시서 발행) ↔ 로컬 Antigravity IDE(코딩·실물 검증) 2-Track 협업 흐름 확정
  2. 이전 완료 작업(`Phase 0`: `ESP32-C6 Super Mini` 하드웨어 기본 검증)의 경량 **완료 기준서(`WO-000`, As-Built Baseline)** 소급 작성 및 SSOT 동기화

---

### 2. 세부 작업 및 검증 내역
* **완료 기준서 작성 (Option C 채택, 중복 배제):**
  * [261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md](./261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md) 신설 — 빌드/단위테스트 실측값, IDE 후속 실기 체크리스트(`active_low` 확정, Captive Portal, 10s/999s, `BOOT` 3s), Phase 1 인계 6대 불변 조건, 2-Track 작업지시서 운영 규칙 정리.
  * `esp32c6_led_dashboard/README.md`와 중복되는 핀맵·API·빌드 설명은 상대경로 링크로 위임(Rule 08).
* **SSOT 연쇄 동기화 (Rule 01/04/08):**
  * `261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md` (`Rev 1.1`), `project_status.md` (`Rev 1.3`), `session_history.md` (세션 4 최상단), `README.md` 상호 참조 동기화.

---

### 3. 주요 산출물 목록
| 파일 경로 | 설명 |
| :--- | :--- |
| [docs/261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md](./261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md) | `Rev 1.0` — `WO-000 / Phase 0` 하드웨어 기본 검증 완료 기준서 (As-Built) |
| [docs/261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) | `Rev 1.1` — `261226-00` 상호 참조 추가 |
| [docs/project_status.md](./project_status.md) | `Rev 1.3` — `WO-000` 기준서 반영 및 산출물 목록 동기화 |
| [docs/session_history.md](./session_history.md) | 세션 4 최상단 추가 (역순) |
| [README.md](../README.md) | 저장소 구조 트리에 `261226-00` 경로 추가 |

---

### 4. 다음 세션 시작 시 착수할 작업 (Next Action Items)
- [ ] **1.** [IDE] `git pull origin main` 후 [261226-00](./261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md) 2.2절 실물 보드 체크 완료 및 확정 `active_low` 값 기록
- [ ] **2.** [IDE] [261226-01](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) Phase 1 착수 (`aiot_safety`·`aiot_profile`, 4 MB `partitions.csv`, `esp32c6_supermini_v1.json`)
- [ ] **3.** [원격 기획] Phase 1 완료 리뷰 후 필요 시 Phase 2A/2B 상세 작업지시서 발행

---

## 📅 [2026-12-26] 세션 3 (13:56 ~ 14:10 KST)

### 1. 작업 개요
* **주요 목표:**
  1. 실물 `ESP32-C6 Super Mini` `GPIO15` LED 정상 동작 확인 완료 상태 반영
  2. 공장출하(Factory-Shipped) 펌웨어 → 무선 온보딩(Improv BLE / SoftAP Captive Portal) → Gemini 대화형 Claim 등록·기능 조회·제어·모니터링 → 서명 A/B OTA 전체 개발 마스터 계획서 작성 및 GitHub 원격 저장소 반영

---

### 2. 세부 작업 및 검증 내역
* **데이터시트 및 프로토콜 근거 검증 (Rule 07):**
  * `ESP32-C6FH4` (4 MB Quad SPI Flash, 512 KB HP / 16 KB LP SRAM, 320 KB ROM, `GPIO4/5/8/9/15` Strapping 핀, `GPIO12/13` USB Serial/JTAG), `0x0000` 부트로더 오프셋, `0x10000` 앱 파티션 정렬 확인.
  * 내장 온도센서(`driver/temperature_sensor.h`, `-10 ~ 80 °C`), Open Home Foundation Improv Wi-Fi via BLE GATT UUID(`00467768-...8000`, Service Data `0x4677`, RPC `0x01`~`0x06`), Gemini Streamable HTTP Remote MCP + OAuth 2.1(PKCE) 사양 검증.
* **마스터 개발 계획서 작성 및 정량 마진 설계 (Rule 09/10):**
  * QCD 의사결정 매트릭스(Dual-Path 온보딩 + 6자리 Claim Code, Cloud-Terminated Remote MCP, `mfg_nvs` + 서명 `profile` 분리), 4 MB(`0x400000`) A/B OTA 커스텀 `partitions.csv`, Flash(`1,353~1,543 KB / 1,920 KB`)/RAM(`>= 120 KB` 여유 힙)/타이밍 마진, MQTT/MCP 10개 도구 스키마, Phase 1~5 IDE 실행 체크리스트 및 QC 합격표 정리.
* **SSOT 동기화 및 Git 위생 점검 (Rule 01/08/12):**
  * `project_status.md`(`Rev 1.2`), `session_history.md`(세션 3 최상단), `README.md` 동기화 완료.
  * 상대경로 링크 무결성, 4 MB 파티션 합산 정합성, 민감정보/대용량(>=50MB) 파일 0건 점검 후 `origin/main` 푸시 예정.

---

### 3. 주요 산출물 목록
| 파일 경로 | 설명 |
| :--- | :--- |
| [docs/261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) | `Rev 1.0` — 공장출하 → Gemini 무선 연결·기능 탐색·제어·모니터링 전체 펌웨어 개발 계획서 |
| [docs/project_status.md](./project_status.md) | `Rev 1.2` — `GPIO15` 실물 동작 완료 및 마스터 계획서 SSOT 반영 |
| [docs/session_history.md](./session_history.md) | 세션 3 작업 이력 최상단 추가 (역순) |
| [README.md](../README.md) | 저장소 구조 트리에 마스터 개발 계획서 경로 추가 |

---

### 4. 다음 세션 시작 시 착수할 작업 (Next Action Items)
- [ ] **1.** Phase 1 착수: `firmware/components/aiot_safety`·`aiot_profile` 생성, 4 MB `partitions.csv` 적용, `hardware/profiles/esp32c6_supermini_v1.json` 작성 및 호스트 `gcc` 단위 테스트/ESP-IDF 빌드 검증
- [ ] **2.** Phase 2A 착수: `firmware/base/` 라이프사이클 FSM + SoftAP Captive Portal 6자리 Claim Code 표시 + `BOOT(GPIO9)` 3초/10초 리셋 구현
- [ ] **3.** Phase 3~4 준비: MQTT 토픽/Manifest 스키마 확정 및 `cloud/` Remote MCP Gateway(OAuth 2.1 + PKCE) PoC 착수

---

## 📅 [2026-12-26] 세션 2 (13:13 ~ 13:36 KST)

### 1. 작업 개요
* **주요 목표:**
  1. 로컬 네이티브 **ESP-IDF `v5.5.1`** (`$IDF_PATH`) 환경에서 `esp32c6_led_dashboard` 빌드 및 호스트 단위 테스트 검증
  2. [AI_협업_표준_규칙_및_초기화_가이드.md](../AI_협업_표준_규칙_및_초기화_가이드.md) 기준 워크스페이스 환경 최적화 적용 및 **이력 관리 역순(최신 항목 최상단) 원칙** 명문화

---

### 2. 세부 작업 및 검증 내역
* **호스트 단위 테스트 및 네이티브 ESP-IDF 빌드 검증:**
  * **호스트 단위 테스트:** `gcc -Wall -Wextra -Werror -std=c11` 경고 0건, **6/6 PASS**.
  * **ESP32-C6 크로스 컴파일 (`ESP-IDF v5.5.1`, `riscv32-esp-elf-gcc 14.2.0`):** 종료 코드 `0`, `esp32c6_led_dashboard.bin` = **`0xe4590` bytes (935,312 B)** / 기본 `factory` 파티션 `0x100000` bytes (1,048,576 B) → **사용률 89.2%, 여유 공간 `0x1ba70` bytes (113,264 B, 10.8% free / `idf.py` 표시 11%)**. *(초기 Docker `release-v5.5` 빌드 `0xebf60` bytes 대비 31,184 B 절감)*
* **로컬 워크스페이스 & Git 환경 초기화:**
  * 루트 `scratch/` 디렉토리 생성 (`.gitignore` 격리 유지).
  * `git config core.quotepath false` 설정 적용 (한글 파일명 이스케이프 방지).
* **최신순 이력 관리 원칙 명문화 및 문서 SSOT 동기화:**
  * [AGENTS.md](../AGENTS.md) (`Rev 1.2`): 개정이력 표 역순 정렬, Rule 01(세션 이력 최상단 추가)·Rule 04(개정이력 표 역순) 명문화.
  * [AI_협업_표준_규칙_및_초기화_가이드.md](../AI_협업_표준_규칙_및_초기화_가이드.md) (`Rev 1.1`): 문서 버전 상향, 개정이력 표·Step 3·Rule 01/04·부록 C 템플릿 최신순 반영.
  * [docs/spec-architecture.md](./spec-architecture.md) (`Rev 1.1`): 상단 개정이력 표(최신순) 신설 및 Mermaid 다이어그램에 SoftAP Captive Portal 폴백 반영.
  * [README.md](../README.md): 저장소 구조 트리(`AI_협업_표준_규칙_및_초기화_가이드.md`, 최신 문서, `esp32c6_led_dashboard`) 및 상대경로 링크(`./`) 동기화.
  * [docs/project_status.md](./project_status.md) (`Rev 1.1`): 네이티브 ESP-IDF v5.5.1 빌드 실측 마진 및 최신순 개정이력 반영.
  * [docs/session_history.md](./session_history.md): 최신순(역순) 기록 안내 및 세션 2 최상단 추가.

---

### 3. 주요 산출물 목록
| 파일 경로 | 설명 |
| :--- | :--- |
| [AGENTS.md](../AGENTS.md) | `Rev 1.2` — 최신순 이력 관리 원칙(Rule 01/04) 명문화 |
| [AI_협업_표준_규칙_및_초기화_가이드.md](../AI_협업_표준_규칙_및_초기화_가이드.md) | `Rev 1.1` — 역순 이력 규칙 및 부록 C 템플릿 업데이트 |
| [docs/spec-architecture.md](./spec-architecture.md) | `Rev 1.1` — 개정이력 표 추가 및 Captive Portal 폴백 반영 |
| [README.md](../README.md) | 저장소 구조 트리, Captive Portal 설명 및 상대경로 동기화 |
| [docs/project_status.md](./project_status.md) | `Rev 1.1` — 네이티브 ESP-IDF v5.5.1 정량 마진 반영 |
| [docs/session_history.md](./session_history.md) | 세션 2 추가 및 최신순(역순) 정렬 전환 |

---

### 4. 다음 세션 시작 시 착수할 작업 (Next Action Items)
- [ ] **1.** 실물 ESP32-C6 Super Mini 보드에 `esp32c6_led_dashboard` 플래싱 및 Captive Portal·`GPIO15` 점등/극성/안전 차단 테스트 결과 확인
- [ ] **2.** Phase 1 커스텀 `partitions.csv` (4MB Flash A/B OTA + 프로파일 영역) 및 JSON 디바이스 프로파일 스키마 설계
- [ ] **3.** `cloud/` 경량 MQTT 브리지 + Cloud-Terminated Remote MCP Gateway(OAuth 2.1 + PKCE) MVP 설계 및 PoC 구현

---

## 📅 [2026-12-26] 세션 1 (KST 기준)

### 1. 작업 개요
* **프로젝트명:** AIoT Agent Platform (`yoonki-kim/aiot-agent-platform`)
* **주요 목표:**
  1. `ESP32-C6 Super Mini (GPIO15 LED)` → Gemini 제어 기술 흐름 가이드 문서화
  2. 실물 LED 점등·극성·안전 가드레일·공유기 접속 검증용 **Apache-2.0 ESP-IDF v5.5** 웹대시보드 + Captive Portal 펌웨어 구현 및 빌드/단위테스트 검증
  3. 3-Tier AI 협업 표준 규칙을 공개 오픈소스 구조에 맞게 최적화하여 프로젝트 루트 및 `docs/`에 반영

---

### 2. 세부 작업 및 검증 내역
* **기술 가이드 및 보안 설정:**
  * [docs/guide-esp32c6-led-gemini-flow.md](./guide-esp32c6-led-gemini-flow.md) 작성 (시퀀스 다이어그램, `GPIO15` Strapping Pin/극성 유의사항, JSON 프로파일, OAuth 2.1 Remote MCP, 6단계 실행 패킷, 로컬 `mcp-c-sdk` 대비 Cloud-Terminated MCP 비교, 상단 개정이력 표 추가).
  * [.gitignore](../.gitignore)에 `sdkconfig`, `scratch/`, MS Office 임시 파일, `*.bak`/`*.tmp`, `env/`, `Desktop.ini` 등 격리 규칙 보강.
* **ESP32-C6 Super Mini 검증 펌웨어 구현 (`firmware/examples/esp32c6_led_dashboard/`):**
  * 하드웨어 독립 순수 C11 안전 엔진(`safety_engine.h/.c`): 부팅 기본 `OFF`, `duration_sec == 0` 안전 클램핑, `max_duration_sec` 초과 거부, 쿨다운, 일일 횟수 상한 및 24h 롤오버, 센서 인터록 즉시 차단.
  * `led_controller.c`: 글리치 최소화 부팅 `OFF` 초기화, `esp_timer` 단발 자동 소등, Mutex 동기화, 실시간 `Active HIGH/LOW` 극성 전환, `GPIO9` 리셋 블링크.
  * `dns_server.c` & `wifi_portal.c`: `WIFI_MODE_APSTA` 오픈 SoftAP(`AIoT-C6-Setup`, `192.168.4.1`) + UDP/53 DNS 하이재킹 + 2.4GHz 스캔/중복 제거/RSSI 정렬 + NVS 저장/자동 재연결 + 연결 성공 15초 후 SoftAP 자동 종료.
  * `web_server.c` & `web/index.html`: 외부 CDN 0% 단일 내장 한국어 웹 UI, OS Captive Portal 프로브 302 리다이렉트, REST API(`/api/status`, `/api/led`, `/api/config`, `/api/wifi/scan`, `/api/wifi/connect`, `/api/wifi/reset`).
  * `main.c`: NVS 초기화 → 안전 LED 초기화 → Wi-Fi Captive Portal/STA → HTTP 서버 → `TWDT` 구독 및 3초 `BOOT(GPIO9)` Wi-Fi 초기화 루프.
* **검증 결과:**
  * **호스트 단위 테스트:** `gcc -Wall -Wextra -Werror -std=c11` 컴파일 경고 0건, **6/6 PASS**.
  * **ESP32-C6 크로스 컴파일 (`espressif/idf:release-v5.5` Docker, `-e IDF_COMPONENT_MANAGER=0`):** 종료 코드 `0`, 바이너리 생성 확인 (`esp32c6_led_dashboard.bin` = `0xebf60` bytes / 앱 파티션 `0x100000` bytes, `8%` free). *(향후 반복 빌드/테스트 시에는 Docker 외에 로컬 환경에 ESP-IDF 툴체인을 직접 설치해 검증해도 무방함)*
* **AI 협업 표준 규칙 최적화 반영:**
  * [AI_협업_표준_규칙_및_초기화_가이드.md](../AI_협업_표준_규칙_및_초기화_가이드.md) 생성 (공개 저장소 안전 기준 반영, 3-Tier 규칙 + AIoT 도메인 특화).
  * [AGENTS.md](../AGENTS.md)를 `Rev 1.1`로 통합 업그레이드하여 단일 자동 로드 SSOT로 확정.
  * [docs/project_status.md](./project_status.md), `docs/images/.gitkeep`, 로컬 `scratch/` 초기화 및 `git config core.quotepath false` 적용.
  * [firmware/examples/esp32c6_led_dashboard/README.md](../firmware/examples/esp32c6_led_dashboard/README.md) Docker 빌드 가이드에 비루트 실행용 `-e IDF_COMPONENT_MANAGER=0` 옵션 반영.

---

### 3. 주요 산출물 목록
| 파일 경로 | 설명 |
| :--- | :--- |
| [AGENTS.md](../AGENTS.md) | 통합 AI 협업 및 엔지니어링 가이드라인 (SSOT) |
| [AI_협업_표준_규칙_및_초기화_가이드.md](../AI_협업_표준_규칙_및_초기화_가이드.md) | AIoT 최적화 3-Tier 표준 가이드 |
| [docs/project_status.md](./project_status.md) | 프로젝트 현황 및 시스템 사양 요약 |
| [docs/session_history.md](./session_history.md) | 세션 작업 이력 (본 문서) |
| [docs/guide-esp32c6-led-gemini-flow.md](./guide-esp32c6-led-gemini-flow.md) | ESP32-C6 `GPIO15` LED → Gemini 제어 기술 가이드 |
| [firmware/examples/esp32c6_led_dashboard/README.md](../firmware/examples/esp32c6_led_dashboard/README.md) | ESP32-C6 Super Mini LED 대시보드/Captive Portal 펌웨어 |
| [.gitignore](../.gitignore) | `sdkconfig`, `scratch/`, 빌드 산출물, 임시·민감 파일 제외 규칙 |

---

### 4. 다음 세션 시작 시 착수할 작업 (Next Action Items)
- [ ] **1.** 실물 ESP32-C6 Super Mini 보드에 `esp32c6_led_dashboard` 플래싱 및 Captive Portal·`GPIO15` 점등/극성/안전 차단 테스트 결과 확인
- [ ] **2.** Phase 1 커스텀 `partitions.csv` (4MB Flash A/B OTA + 프로파일 영역) 및 JSON 디바이스 프로파일 스키마 설계
- [ ] **3.** `cloud/` 경량 MQTT 브리지 + Cloud-Terminated Remote MCP Gateway(OAuth 2.1 + PKCE) MVP 설계 및 PoC 구현
