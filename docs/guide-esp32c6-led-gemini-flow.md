# ESP32-C6 Super Mini (`GPIO15` LED) → Gemini 제어 기술 가이드

본 문서는 **AIoT Agent Platform**의 허브리스 3계층 아키텍처([`spec-architecture.md`](./spec-architecture.md))를 사용해 **ESP32-C6 Super Mini (MakerGO)** 보드의 온보드 파란색 LED(`GPIO15`)를 개인 AI 에이전트(Gemini)로 안전하게 제어하는 전체 기술 과정을 정리합니다.

---

## 📋 문서 개정/수정 이력 (Revision History)

| 버전 (Rev) | 개정/수정 일자 | 작성자 / 부서 | 주요 변경 내역 (Change Description) |
| :---: | :---: | :---: | :--- |
| **Rev 1.0** | 2026-12-26 | AIoT Agent Platform Contributors | • ESP32-C6 Super Mini `GPIO15` LED → Gemini 제어 전체 흐름 최초 작성 및 검증 펌웨어 링크 연결 |

---

## 전체 흐름 한눈에 보기

```mermaid
sequenceDiagram
    autonumber
    actor User as 사용자
    participant Gemini as Gemini (웹/앱/CLI/Antigravity)
    participant MCPGW as Cloud Remote MCP Gateway + Policy
    participant Broker as MQTT Broker (mTLS)
    participant C6 as ESP32-C6 Super Mini (GPIO15)

    Note over C6,Broker: [사전 1회] Base 펌웨어 + JSON 프로파일 → Wi-Fi 온보딩 → Outbound TLS 연결
    C6->>Broker: Publish manifest (GPIO15 LED + 안전 한계치)
    C6->>Broker: Subscribe devices/{id}/cmd

    Note over User,MCPGW: [사전 1회] Gemini에 Remote MCP URL 등록 + OAuth 2.1(PKCE) 로그인
    Gemini->>MCPGW: POST /mcp (tools/list)
    MCPGW-->>Gemini: [get_device_state(read_only), set_actuator(actuate)]

    Note over User,C6: [실제 제어] "ESP32-C6 보드 LED 30초만 켜줘"
    User->>Gemini: "ESP32-C6 보드 LED 30초만 켜줘"
    Gemini->>MCPGW: POST /mcp (tools/call: set_actuator, ON, 30s)
    MCPGW->>MCPGW: OAuth 스코프(actuate) 및 소유권·정책 검증
    MCPGW->>Broker: Publish devices/{id}/cmd (JSON 명령)
    Broker->>C6: MQTT Push (기존 Outbound TLS 세션)
    C6->>C6: Safety Guardrails 검증 (duration <= max, cooldown, daily cap)
    C6->>C6: gpio_set_level(GPIO15, ON) + 30초 자동 차단 타이머 시작
    C6->>Broker: Publish devices/{id}/ack & state (ON, auto_off=30s)
    Broker->>MCPGW: ACK 전달
    MCPGW-->>Gemini: MCP Tool 실행 결과 반환
    Gemini-->>User: "GPIO15 파란색 LED를 켰습니다. 30초 후 자동 꺼짐 예정입니다."
```

---

## 0단계: ESP32-C6 Super Mini (MakerGO) 하드웨어 유의사항

| 항목 | 사양 / 특징 | 펌웨어 설계 반영 포인트 |
| :--- | :--- | :--- |
| **SoC / 무선** | `ESP32-C6FH4` (160MHz RISC-V, 4MB 내장 Flash, Wi-Fi 6, BLE 5.0, 802.15.4) | `CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y`, 3.3V 전용 GPIO (5V 비허용) |
| **USB-C 직결** | `GPIO12`(D−) / `GPIO13`(D+) 내장 USB Serial/JTAG | `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y` 활성화 (별도 USB-UART 브리지 불필요) |
| **온보드 파란색 LED** | **`GPIO15`** (`JTAG` / **Strapping Pin**) | 부팅 직후 출력 모드 + 안전 `OFF` 강제 초기화, 리비전·클론별 Active HIGH/LOW 차이를 `active_low` 설정으로 흡수 |
| **온보드 RGB LED** | `GPIO8` (WS2812B) | 필요 시 별도 채널(`rgb_led`)로 매핑 가능 |
| **BOOT 버튼** | `GPIO9` (내부/외부 풀업, LOW 눌림) | 3초 이상 길게 누르면 Wi-Fi 자격 증명 초기화 및 재온보딩 진입 |

---

## 1단계: 범용 Base 펌웨어 + JSON 디바이스 프로파일

[`AGENTS.md`](../AGENTS.md)의 **Configuration-driven firmware** 원칙에 따라, 기기마다 C 코드를 포크하지 않고 단일 Apache-2.0 **ESP-IDF** Base 펌웨어에 JSON 프로파일을 주입해 동작시킵니다.

- **Base 펌웨어 구성 (Apache-2.0):** Wi-Fi / BLE 스택, 온보딩(Improv Wi-Fi 또는 Captive Portal), MQTT over TLS(mTLS), JSON 프로파일 로더, 하드웨어 안전 가드레일 엔진, Task Watchdog(TWDT), A/B 파티션 서명 OTA.
- **JSON 프로파일 예시 (NVS / LittleFS 저장):**

```json
{
  "schema_version": "1.0",
  "device_id": "esp32c6-mini-01",
  "board": "esp32c6_supermini",
  "actuators": [
    {
      "id": "status_led",
      "name": "Onboard Blue LED",
      "type": "digital_out",
      "gpio": 15,
      "active_low": false,
      "default_state": "OFF",
      "safety": {
        "max_duration_sec": 300,
        "min_cooldown_sec": 2,
        "daily_max_count": 100
      }
    }
  ]
}
```

> MakerGO 정품 보드의 `GPIO15` LED는 `1kΩ → GND` 구조의 **Active HIGH**(`active_low: false`)이지만, 일부 호환/클론 보드는 Active LOW일 수 있으므로 재컴파일 없이 프로파일 플래그만 변경합니다.

---

## 2단계: 허브리스 Wi-Fi 온보딩 및 클라우드 자동 등록

전용 로컬 허브나 공유기 포트포워딩 없이 연결되는 흐름입니다.

1. **Wi-Fi 프로비저닝 (2가지 경로 지원):**
   - **Improv Wi-Fi (BLE / Serial):** Chrome/Edge Web Bluetooth·Web Serial로 SSID/비밀번호를 전송하는 오픈 표준.
   - **SoftAP Captive Portal 폴백:** iOS Safari 등 Web Bluetooth 미지원 환경에서도 동작하도록 `WIFI_MODE_APSTA` + DNS 하이재킹으로 공유기 정보를 입력받아 NVS에 저장.
2. **Outbound TLS (`MQTT / mTLS`) 연결:**
   - 공유기에 연결된 보드가 고유 디바이스 인증서(X.509) 또는 개별 토큰으로 클라우드 MQTT 브로커(`mqtts://<broker-host>:8883`)에 아웃바운드 TLS 세션을 엽니다.
   - NAT/방화벽 내부에서 바깥으로 연결을 여는 구조이므로 별도 포트포워딩이 필요 없습니다.
3. **Capability Manifest 발행 및 명령 토픽 구독:**
   - 연결 직후 `devices/{device_id}/manifest` 토픽으로 채널 정보(`status_led`, `GPIO15`, 안전 한계치)를 보고합니다.
   - 동시에 `devices/{device_id}/cmd` 토픽을 구독해 명령 대기 상태로 전환합니다.

---

## 3단계: Gemini Remote MCP 커넥터 1회 등록 (BYOA)

1. **커넥터 등록:** Gemini 웹/앱(`Settings → Connectors → Custom MCP`) 또는 Antigravity / Gemini CLI에 플랫폼의 Remote MCP URL(`https://<mcp-gateway>/mcp`)을 등록합니다.
2. **OAuth 2.1 + PKCE 인증 및 스코프 분리:**
   - 클라이언트가 `/.well-known/oauth-protected-resource` 및 `/.well-known/oauth-authorization-server` 메타데이터를 탐색해 브라우저 OAuth 로그인을 수행합니다.
   - 권한은 최소 권한 원칙에 따라 `devices:read`(`read_only`)와 `devices:actuate`(`actuate`) 스코프로 분리됩니다.
3. **도구 목록 자동 탐색 (`tools/list`):**
   - Streamable HTTP(`POST /mcp`, JSON-RPC 2.0) 호출 시 게이트웨이가 기기 Manifest 기반으로 `get_device_state`, `set_actuator` 등의 Tool 스키마를 자동 노출합니다.

---

## 4단계: *"LED 30초만 켜줘"* 실행 시퀀스 (6단계)

### ① Gemini → Remote MCP Gateway (`tools/call`)

```json
{
  "jsonrpc": "2.0",
  "id": "req-001",
  "method": "tools/call",
  "params": {
    "name": "set_actuator",
    "arguments": {
      "device_id": "esp32c6-mini-01",
      "channel": "status_led",
      "state": "ON",
      "duration_sec": 30
    }
  }
}
```

### ② Cloud Policy & Approval Engine 검증
- OAuth 토큰의 `devices:actuate` 스코프 및 `device_id` 소유권 일치 여부 검증.
- Device Shadow에서 기기 온라인 여부(MQTT Heartbeat / LWT) 확인.
- 위험도 정책 판정: 저위험 액추에이터(LED)는 즉시 통과, 고위험 액추에이터(펌프/히터 등)나 임계치 초과 요청은 사용자 승인 대기.

### ③ MQTT Broker → ESP32-C6 명령 푸시
열려 있는 아웃바운드 TLS 세션으로 `devices/esp32c6-mini-01/cmd` 토픽에 경량 JSON 명령을 전달합니다:

```json
{
  "cmd_id": "req-001",
  "channel": "status_led",
  "action": "ON",
  "duration_sec": 30,
  "issued_at": 1798255600
}
```

### ④ 펌웨어 Hardware Safety Guardrails 검증 (우회 불가)
명령 수신 직후 GPIO를 직접 토글하지 않고 안전 상태머신을 반드시 통과시킵니다:
- `duration_sec (30) <= max_duration_sec (300)` 통과 여부
- 직전 OFF 이후 `min_cooldown_sec` 경과 여부
- 일일 누적 작동 횟수 `< daily_max_count` 여부
- 센서 인터록(예: 과열/단수 차단) 미발동 여부

> **예시:** AI가 할루시네이션으로 `duration_sec: 36000`(10시간)을 요청해도 펌웨어 단에서 `ERR_MAX_DURATION_EXCEEDED`로 즉시 거부합니다.

### ⑤ 물리 `GPIO15` 구동 + 자체 자동 차단 타이머
- `gpio_set_level(GPIO_NUM_15, active_low ? 0 : 1)`로 LED를 점등합니다.
- 동시에 내부 `esp_timer` 단발 타이머(30초)를 가동해, 도중에 Wi-Fi나 클라우드 연결이 끊기더라도 **보드 스스로 안전하게 `OFF`로 복귀**합니다.
- Task Watchdog(TWDT)이 펌웨어 정지 상태를 감시하며, 리셋 시 `GPIO15`는 기본 `OFF` 상태로 복구됩니다.

### ⑥ ACK 보고 → Gemini 최종 응답
보드가 `devices/esp32c6-mini-01/ack` 및 `state` 토픽으로 실행 결과를 회신하면, 게이트웨이가 Device Shadow를 갱신하고 JSON-RPC 결과를 Gemini에 반환합니다.

```json
{
  "cmd_id": "req-001",
  "status": "OK",
  "channel": "status_led",
  "state": "ON",
  "auto_off_in_sec": 30
}
```

---

## 5단계: 로컬 LAN(`espressif/mcp-c-sdk`) vs Cloud-Terminated MCP

| 비교 항목 | Cloud-Terminated Remote MCP (권장 기본값) | Local LAN `espressif/mcp-c-sdk` (옵션) |
| :--- | :--- | :--- |
| **원격 제어 (외부망)** | 가능 (Outbound TLS NAT 통과) | 별도 터널/VPN 필요 |
| **OAuth 2.1 + PKCE** | Cloud Gateway에서 표준 구현 | 디바이스 단독 구현 부담 큼 |
| **오프라인 상태 조회** | Device Shadow로 마지막 상태·도구 목록 응답 | 기기 슬립/오프라인 시 응답 불가 |
| **다중 기기 통합** | 단일 Remote MCP URL로 전체 기기 노출 | 기기마다 별도 IP/엔드포인트 등록 |
| **활용 시점** | 상용 서비스 및 외부 AI 웹/앱 연동 | 책상 위 로컬 LAN 단기 PoC 테스트 |

---

## 관련 검증 펌웨어 (Step 0)

클라우드 MCP 서버 연동에 앞서 **실물 ESP32-C6 Super Mini 보드의 `GPIO15` LED 점등, 극성(Active HIGH/LOW), 안전 가드레일(하드캡·자동 소등·쿨다운), 공유기 Captive Portal 온보딩**을 먼저 검증할 수 있는 ESP-IDF 예제 펌웨어가 아래 경로에 포함되어 있습니다:

- [`firmware/examples/esp32c6_led_dashboard/`](../firmware/examples/esp32c6_led_dashboard/README.md)
