# 프로젝트 세션 작업 이력 (Session History)

이 문서는 AIoT Agent Platform 프로젝트의 각 세션별 작업 내용, 검증 결과, 산출물 및 다음 착수 과제를 **최신 세션이 문서 최상단에 오도록 역순으로** 기록합니다.  
**새 세션 시작 시 본 문서와 [docs/project_status.md](./project_status.md)를 가장 먼저 확인하여 이전 컨텍스트를 이어갑니다.**

---

## 📅 [2026-12-26] 세션 6 (15:45 ~ 16:12 KST)

### 1. 작업 개요
* **주요 목표:**
  1. Phase 1 완료 산출물 커밋 및 `origin/main` 푸시 (`69d8fe3`)
  2. [261226-01](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) **Phase 2A**(`aiot_lifecycle`, `aiot_hal`, `aiot_onboarding` SoftAP Captive Portal + 6자리 Claim Code/QR + `BOOT` 1회/3s/10s) 구현 및 호스트/펌웨어 빌드 검증

---

### 2. 세부 작업 및 검증 내역
* **Git 커밋·푸시:** `69d8fe3` (`feat(firmware): complete phase 1 base firmware, pure C11 components, and Option B identity`, 38개 파일, Rule 12 위생 점검 통과).
* **Phase 2A 구현 (`firmware/components/`):**
  * `aiot_lifecycle/`: 순수 C11 FSM(`FACTORY_UNPROVISIONED` → `WIFI_PROVISIONING` → `IDENTITY_PROVISIONING` → `CLOUD_CONNECTING` → `UNCLAIMED_WAITING` → `OPERATIONAL` / `OTA_UPDATING` / `SAFE_RECOVERY` / `FACTORY_RESET`), `XXX-XXX` Claim Code(`0/O/1/I` 배제, TTL `600 s`), `aiot_lifecycle_nvs.c`(`"nvs"` `"aiot_lc"` 네임스페이스, `mfg_nvs` 미접근).
  * `aiot_hal/`: `GPIO15` 부팅 최우선 안전 `OFF`, 채널별 `esp_timer` 단발 자동 소등, 내장 온도센서(`driver/temperature_sensor.h`, `-10 ~ 80 °C`), `GPIO9 BOOT` 버튼(짧게 / 3s Wi-Fi 리셋 / 10s 공장 초기화 `mfg_nvs` 보존).
  * `aiot_onboarding/`: 동적 SoftAP **`AIoT-C6-<MAC4>`**, UDP/53 DNS 하이재킹, OS 프로브 302 리다이렉트, CSPRNG(`esp_fill_random`) Claim Code 생성, 무CDN `portal.html`(순수 JS QR Version 3-L SVG 인코더 + Phase 2A 10s/999s 진단 패널), 연결 **15초 후 SoftAP/DNS 자동 종료 및 힙 실측 로그**.
  * `firmware/main/app_main.c` 및 `firmware/sdkconfig.defaults` 통합(`CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192`, `HTTPD` 헤더/URI 길이 확장).
* **검증 결과:**
  * **호스트 단위 테스트 (`firmware/tests/run_host_tests.sh`):** 경고 **0건**, **7/7 PASS** (`test_lifecycle_and_claim` 추가).
  * **ESP-IDF `v5.5.1` 클린 빌드 (`cd firmware && idf.py set-target esp32c6 && idf.py build && idf.py size`):** 종료 코드 `0`, `aiot_base_firmware.bin` = **`0xd7750` B (882,512 B)** / `ota_0` `0x1e0000` B → **사용률 44.9%, 여유 `0x1088b0` B (1,083,568 B, 55.1% free / `idf.py` 표시 55%)**, 부트로더 `0x57e0` B (여유 `31%`), DIRAM `147,118 / 452,112 B (32.54%)`.
  * **실물 전 항목 검증 (`ESP32-C6FH4 rev v0.2`, 100% PASS):**
    * `AIoT-C6-E420` Captive Portal → 2.4 GHz 공유기 STA 연결(사설 SSID 비공개), 6자리 Claim Code + 무CDN SVG QR 정상 표시.
    * STA 연결 후 정확히 **15초** 뒤 SoftAP/DNS 자동 종료: `free_heap = 297,216 ~ 298,160 B (~290~291 KB)`, `largest_block = 262,144 ~ 270,336 B (256~264 KB)` *(목표 `>=120 KB / >=64 KB` 대비 **2.4배 / 4.0배** 여유)*.
    * `10.000s` 자체 `esp_timer` 자동 소등, `999s` 차단(`ERR_MAX_DURATION_EXCEEDED`, `blocks=1`), 내장 온도센서 실측(`37.5 ~ 55.5 °C`, AP 종료 후 `-11.0 °C` 하락).
    * `BOOT(GPIO9)` 짧게 1회(BLE 인가 훅 감지), 3초(Wi-Fi 리셋 → `AIoT-C6-E420` 재진입), 10초(공장 초기화 → `aiot_lc`·Wi-Fi 삭제 및 `mfg_nvs`·`device_id` 보존), `TWDT` 리셋 `0`건.

---

### 3. 주요 산출물 목록
| 파일 경로 | 설명 |
| :--- | :--- |
| `firmware/components/aiot_lifecycle/` | 순수 C11 FSM + Claim Code + `aiot_lc` NVS 영속 |
| `firmware/components/aiot_hal/` | 다채널 액추에이터(`esp_timer`), 내장 온도센서, `GPIO9 BOOT` 감지기 |
| `firmware/components/aiot_onboarding/` | `AIoT-C6-<MAC4>` SoftAP Captive Portal, DNS, 무CDN SVG QR HTTP UI |
| [firmware/main/app_main.c](../firmware/main/app_main.c) | Phase 2A 전체 통합 및 50 ms `TWDT`/버튼/헬스 루프 |
| [docs/261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) | `Rev 1.7` — Phase 2A 실물 검증 100% PASS 반영 |
| [docs/project_status.md](./project_status.md) | `Rev 1.9` — Phase 2A 실물 PASS 및 Phase 2B 인계 동기화 |

---

### 4. 다음 세션 시작 시 착수할 작업 (Next Action Items)
- [ ] **1.** **Phase 2B 착수:** `firmware/components/aiot_onboarding/`에 **NimBLE 기반 Improv Wi-Fi via BLE** 구현 ([261226-01](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) 6.3절 공식 GATT UUID, `BOOT` 1회 클릭 60초 물리 인가, `Identify` LED 3회 점멸, Wi-Fi 스캔/연결/URL 반환)
- [ ] **2.** 온보딩 완료 후 `esp_bt_controller_disable()` → `deinit()` → `esp_bt_mem_release(ESP_BT_MODE_BLE)` 적용 및 여유 힙(`>= 120 KB`) / 최대 연속 블록(`>= 64 KB`) 실측 확인
- [ ] **3.** Phase 2B 실물 검증(Chrome/Android Web BLE) 완료 후 Phase 3(Option B CSR 동적 인증서 발급 + mTLS MQTT) 착수

---

## 📅 [2026-12-26] 세션 5 (14:38 ~ 14:54 KST)

### 1. 작업 개요
* **주요 목표:**
  1. [esp32-c6-supermini-board-schematic.pdf](../01_reference/esp32-c6-supermini-board-schematic.pdf) 회로도 교차 검증으로 `GPIO15` LED 극성(`active_low: false`) 및 주변 회로 확정
  2. [261226-01](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) **Phase 1**(공용 순수 C11 컴포넌트 4종, 4 MB A/B OTA `firmware/base/`, `esp32c6_supermini_v1.json`, 서명/프로비저닝 도구) 전체 구현 및 검증

---

### 2. 세부 작업 및 검증 내역
* **회로도 교차 검증 (Rule 07):**
  * 구역 B5: `GPIO15` → `PR9 (1 kΩ)` → `PD2 (SMD LED 0402 蓝色)` → `GND` ⇒ **`active_low: false` (Active HIGH)** 확정.
  * 구역 B4(`LED1 WS2812B` → `GPIO8`), B6(`CHIP_EN` 외부 `10 kΩ` 풀업), B7(`GPIO9 BOOT` 외부 `10 kΩ` 풀업, Active LOW), A1–A2(USB-C `CC1/CC2 5.1 kΩ`, `D-/D+ 22 Ω` → `GPIO12/13`) 확인.
* **Phase 1 구현 (Apache-2.0, `firmware/examples/esp32c6_led_dashboard/` 원형 보존):**
  * `firmware/components/aiot_safety/`: 다채널(최대 8채널), 거부 사유별 카운터(`reject_counts`), `aiot_safety_tick()`, `emergency_stop_all()`.
  * `firmware/components/aiot_profile/`: 무할당(`zero-malloc`) JSON 파서(`aiot_json`), 순수 C11 RFC 8032 Ed25519 검증기 및 엄격 Base64 디코더(`aiot_ed25519`), JSON 정규화 + 서명 검증 + `default_state:"OFF"` 강제 + 안전 폴백(`aiot_profile`).
  * `firmware/components/aiot_manifest/`: Capability Manifest / State / ACK / Telemetry JSON 직렬화(엄격 경계 검사 및 문자열 이스케이프).
  * `firmware/components/aiot_cmd_router/`: JSON 명령 파싱, `expires_at` 재전송 차단, 16-entry LRU `cmd_id` 멱등성 캐시, 안전 엔진 강제 연동.
  * `hardware/profiles/esp32c6_supermini_v1.json`, `firmware/tools/`(`mfg_nvs_template.csv`, `gen_mfg_nvs.sh`, `sign_profile.py`, `README.md`), `firmware/base/`(4 MB 커스텀 `partitions.csv`, `sdkconfig.defaults` + `sdkconfig.defaults.esp32c6`, `app_main.c`, `README.md`).
* **ESP-IDF 공식 표준 프로젝트 구조 전환 (`firmware/` 루트 승격):**
  * `firmware/base/` 계층을 제거하고 `CMakeLists.txt`, `partitions.csv`, `sdkconfig.defaults`, `sdkconfig.defaults.esp32c6`, `main/`, `README.md`를 `firmware/` 루트로 승격(`EXTRA_COMPONENT_DIRS` 제거 → `firmware/components/` 자동 인식).
  * `firmware/main/CMakeLists.txt`: `PRIV_REQUIRES` + `esp_driver_gpio` 적용.
  * `firmware/components/aiot_cmd_router/CMakeLists.txt`: `REQUIRES aiot_safety` + `PRIV_REQUIRES aiot_profile` 분리.
  * `.gitignore`에 `.cache/` 추가, `.vscode/settings.json`의 `cmake.sourceDirectory`를 `firmware/`로 갱신, `firmware/tools/README.md` 경로 수정.
  * 클린 빌드 재실증: `cd firmware && idf.py set-target esp32c6 && idf.py build && idf.py size` 종료 코드 `0` (`sdkconfig.defaults` + `sdkconfig.defaults.esp32c6` 자동 로드, `aiot_base_firmware.bin` `0x27990` B / 여유 `92%` 동일).
* **Option B(100% 단일 공용 공장 이미지 + 동적 CSR 인증서 발급) 확정 반영:**
  * `firmware/main/CMakeLists.txt`: `esp_hw_support` 추가.
  * `firmware/main/app_main.c`: `resolve_device_identity()` 추가(`mfg_nvs` 초기화·보존, 미지정 시 `esp_efuse_mac_get_default()`로 `esp32c6-mini-<mac12>` 자동 생성, `cert_pem`/`key_pem` 발급 여부 로그, Manifest에 실제 `device_id` 반영).
  * [261226-01](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) (`Rev 1.4`), [firmware/README.md](../firmware/README.md), [firmware/tools/README.md](../firmware/tools/README.md), [project_status.md](./project_status.md) (`Rev 1.6`) Option B 기준 동기화 (`gen_mfg_nvs.sh`는 선택 도구로 전환).
  * 재검증: 호스트 **6/6 PASS**, `gen_mfg_nvs.sh` 드라이런(`24,576 B` + 추적 경로 차단 가드 PASS), `ESP-IDF v5.5.1` 재빌드 종료 코드 `0` (`aiot_base_firmware.bin` = **`0x29bf0` B / 170,992 B**, 여유 **`91.3%` / `idf.py` 표시 `91%`**, DIRAM `61,876 / 452,112 B`).
* **Phase 1 실물 스모크 테스트 & ESP32-C6 버그 조기 수정 (Rule 07):**
  * 사용자 실물 보드(`ESP32-C6FH4 rev v0.2`, `/dev/cu.usbmodem21401`) 플래싱/모니터 로그 검증: 4 MB 커스텀 파티션 9개 로드, `ota_0 (0x20000)` 부팅, `mfg_nvs` 점검, 폴백 프로파일, Manifest(`802 B`), **`Free heap: 452,900 B` (~442.3 KiB)** 기준선 실측.
  * **버그 포착 & 수정:** `esptool` 기준 `BASE MAC: 98:88:e0:72:e4:20`인데 펌웨어가 `esp32c6-mini-9888e0fffe72` 출력 → ESP32-C6(`CONFIG_SOC_IEEE802154_SUPPORTED=y`)에서 `esp_efuse_mac_get_default()`가 **8바이트 EUI-64**(`ff:fe` 삽입)를 반환해 `uint8_t mac[6]` 2바이트 스택 오버플로 발생 확인. `esp_read_mac(mac, ESP_MAC_EFUSE_FACTORY)`(6바이트 MAC-48 보장)로 교체.
  * 수정 후 재검증 & 최종 실물 스모크 PASS: 호스트 **6/6 PASS**, `ESP-IDF v5.5.1` 재빌드 종료 코드 `0` (`aiot_base_firmware.bin` = **`0x2a140` B / 172,352 B**, 여유 **`91.2%` / `idf.py` 표시 `91%`**, DIRAM `62,020 / 452,112 B`), 재플래싱 실기 로그에서 `device_id=esp32c6-mini-9888e072e420` (`BASE MAC` 100% 일치), **`Free heap: 452,772 B`**, `GPIO15` LED 안전 `OFF` 유지 및 `TWDT` 리셋 `0`건 확인.
* **검증 결과:**
  * **호스트 단위 테스트 (`firmware/tests/run_host_tests.sh`):** `gcc -Wall -Wextra -Werror -std=c11 -O2` 경고 **0건**, **6/6 PASS** (RFC 8032 Ed25519 TEST 1~3 및 non-canonical `S` 차단 포함).
  * **Python ↔ C11 서명 교차 검증:** 임시 `/tmp` Ed25519 키로 `sign_profile.py sign` → C11 `--verify-file` 정상 검증 통과(임시 키 즉시 삭제).
  * **파티션 & 크로스 컴파일 (`ESP-IDF v5.5.1`, `riscv32-esp-elf-gcc 14.2.0`):** `gen_esp32part.py` 4 MB 정렬 검증 통과, `idf.py set-target esp32c6 && idf.py build` 종료 코드 `0`, `aiot_base_firmware.bin` = **`0x27990` B (162,192 B)** / `ota_0` `0x1e0000` B (1,966,080 B) → **사용률 8.2%, 여유 `0x1b8670` B (1,803,888 B, 91.8% free / `idf.py` 표시 92%)**, 부트로더 `0x57e0` B (여유 `31%`), DIRAM `61,812 / 452,112 B (13.67%)`.

---

### 3. 주요 산출물 목록
| 파일 경로 | 설명 |
| :--- | :--- |
| `firmware/components/aiot_safety/` | 다채널 순수 C11 안전 엔진 & 거부 카운터 |
| `firmware/components/aiot_profile/` | 무할당 JSON 파서, RFC 8032 Ed25519 검증, 프로파일 정규화/폴백 |
| `firmware/components/aiot_manifest/` | Manifest / State / ACK / Telemetry JSON 직렬화 |
| `firmware/components/aiot_cmd_router/` | 명령 라우터(`expires_at` 검증 + 16-entry LRU 멱등성) |
| [firmware/README.md](../firmware/README.md) | ESP-IDF 공식 표준 루트(`firmware/`), 4 MB A/B OTA `partitions.csv` & Base 펌웨어 |
| [hardware/profiles/esp32c6_supermini_v1.json](../hardware/profiles/esp32c6_supermini_v1.json) | `active_low: false` 확정 기본 보드 프로파일 |
| [firmware/tools/README.md](../firmware/tools/README.md) | Ed25519 프로파일 서명(`sign_profile.py`) & `mfg_nvs` 생성(`gen_mfg_nvs.sh`) 도구 |
| `firmware/tests/run_host_tests.sh` | Phase 1 순수 C11 통합 호스트 단위 테스트 스크립트 |
| [docs/261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md](./261226-00_phase0_esp32c6_하드웨어_기본검증_완료기준서.md) | `Rev 1.1` — 회로도 극성(`active_low: false`) 확정 반영 |
| [docs/261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md](./261226-01_esp32c6_공장출하_제미나이_펌웨어_개발계획서.md) | `Rev 1.2` — Phase 1 체크리스트 완료 및 실측 마진 반영 |
| [docs/project_status.md](./project_status.md) | `Rev 1.4` — Phase 1 완료 및 실측 마진 동기화 |
| [README.md](../README.md) | 저장소 구조 트리에 `components/`, `base/`, `tests/`, `tools/`, `hardware/profiles/` 반영 |

---

### 4. 다음 세션 시작 시 착수할 작업 (Next Action Items)
- [ ] **1.** 사용자 확인 후 Phase 1 변경사항 커밋/푸시 (`git status` 위생 점검 완료 상태)
- [ ] **2.** Phase 2A 착수: `aiot_lifecycle` FSM, `aiot_hal`(`GPIO15`, 내장 온도센서, `GPIO9 BOOT` 짧게/3s/10s), SoftAP Captive Portal + 6자리 Claim Code·QR 표시 및 실물 보드 회귀 테스트
- [ ] **3.** Phase 2B: NimBLE Improv Wi-Fi BLE 구현 및 완료 후 BLE 메모리 해제(`>= 120 KB` 여유 힙) 실측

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
