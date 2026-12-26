# 프로젝트 세션 작업 이력 (Session History)

이 문서는 AIoT Agent Platform 프로젝트의 각 세션별 작업 내용, 검증 결과, 산출물 및 다음 착수 과제를 시간순으로 기록합니다.  
**새 세션 시작 시 본 문서와 [docs/project_status.md](./project_status.md)를 가장 먼저 확인하여 이전 컨텍스트를 이어갑니다.**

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
