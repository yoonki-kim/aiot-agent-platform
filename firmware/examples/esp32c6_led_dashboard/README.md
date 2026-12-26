# ESP32-C6 Super Mini — LED Dashboard & Captive Portal (ESP-IDF)

Apache-2.0 **ESP-IDF (v5.5)** verification firmware for the **ESP32-C6 Super Mini (MakerGO)**.

It validates three core platform building blocks directly on real hardware before connecting the cloud MQTT/Remote MCP bridge:

1. **Onboard `GPIO15` Blue LED Control & Polarity Check:** ON / OFF / Toggle buttons plus live **Active HIGH ↔ Active LOW** polarity switching (handles MakerGO original vs. clone revisions without recompiling).
2. **Hardware Safety Guardrails:** Safe `OFF` initialization on boot/reset, Task Watchdog (`TWDT`), hard `max_duration_sec` cap (with a **999s guardrail block test** button), automatic `esp_timer` shutoff, `min_cooldown_sec`, and `daily_max_count`.
3. **Router Onboarding via SoftAP Captive Portal:** Boots into open setup AP `AIoT-C6-Setup` (`192.168.4.1`) with UDP DNS hijacking and OS captive-portal redirects (works across iOS Safari, Android, Windows, macOS). Saves router credentials to NVS, shuts down the setup AP 15 seconds after connecting, and reconnects automatically on subsequent boots.

---

## Hardware Pinout (`ESP32-C6 Super Mini`)

| Signal | Pin | Notes |
| :--- | :--- | :--- |
| **Onboard Blue LED** | `GPIO15` | Strapping pin; initialized to safe `OFF` immediately on boot (`active_low` configurable in `menuconfig` and live UI). |
| **Wi-Fi Reset (`BOOT`)** | `GPIO9` | Hold LOW for **3 seconds** to blink the LED 3 times, erase saved Wi-Fi credentials, and reboot into Captive Portal mode. |
| **USB Serial / JTAG** | `GPIO12`/`GPIO13` | Native USB-C console enabled via `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`. |

---

## Build Instructions

### Option A: Native ESP-IDF (v5.5+)

```bash
cd firmware/examples/esp32c6_led_dashboard
idf.py set-target esp32c6
idf.py build
```

### Option B: Docker (`espressif/idf:release-v5.5`)

```bash
docker run --rm -v "$PWD":/project -w /project -u "$(id -u):$(id -g)" -e HOME=/tmp -e IDF_COMPONENT_MANAGER=0 \
  espressif/idf:release-v5.5 bash -c "idf.py set-target esp32c6 && idf.py build"
```

---

## Flashing (USB-C)

Replace `<PORT>` with your serial port (e.g., `/dev/ttyACM0`, `/dev/cu.usbmodem*`, or `COM5`):

```bash
idf.py -p <PORT> flash monitor
```

> If the board does not enter download mode automatically, hold **`BOOT` (`GPIO9`)**, tap **`RST`**, release **`BOOT`**, and re-run the flash command.

---

## First-Time Usage (Captive Portal → Router Dashboard)

1. Power the board via USB-C. With no saved Wi-Fi credentials, it starts an open AP named **`AIoT-C6-Setup`**.
2. Connect your phone or laptop to **`AIoT-C6-Setup`**.
   - On most phones/laptops, the Captive Portal sheet opens automatically to `http://192.168.4.1/setup`.
   - If it does not open automatically, browse manually to **`http://192.168.4.1/setup`**.
3. Click **`주변 Wi-Fi 스캔`**, select your **2.4 GHz** router SSID, enter its password, and click **`공유기에 연결 및 저장`**.
4. Once connected, the page displays the assigned router URL (e.g., `http://192.168.0.42/`). The setup AP closes automatically 15 seconds later.
5. Rejoin your home Wi-Fi router and open the displayed URL (also printed on the USB serial monitor).
6. Test:
   - **`켜기 (ON)` / `끄기 (OFF)` / `토글`** to verify `GPIO15` lights up.
   - If the LED behaves inverted, click **`Active HIGH (전환)`** to switch to `Active LOW`.
   - Click **`10초 켜기`** to verify automatic hardware-timer shutoff.
   - Click **`999초 차단테스트`** to confirm the firmware rejects commands exceeding `max_duration_sec` (`400` / `ERR_MAX_DURATION_EXCEEDED`).

To change routers later, click **`Wi-Fi 초기화`** in the dashboard or hold the **`BOOT` (`GPIO9`)** button for 3 seconds.

---

## Host Unit Tests (Safety Engine)

`main/safety_engine.c` has zero ESP-IDF dependencies and runs directly on a host compiler:

```bash
gcc -Wall -Wextra -Werror -std=c11 main/safety_engine.c tests/test_led_safety.c -Imain -o /tmp/test_led_safety
/tmp/test_led_safety
```

---

## HTTP API Reference

| Endpoint | Method | Description |
| :--- | :---: | :--- |
| `/` , `/setup` | `GET` | Serves the self-contained dashboard UI (`main/web/index.html`). |
| `/api/status` | `GET` | Returns board ID, uptime, LED/safety state, and Wi-Fi status. |
| `/api/led` | `POST` | `{"state":"on"\|"off"\|"toggle","duration_sec":30}` (enforces safety limits). |
| `/api/config` | `POST` | `{"active_low":true\|false}` (switches polarity immediately). |
| `/api/wifi/scan` | `GET` | Scans nearby 2.4 GHz Wi-Fi networks (deduplicated, sorted by RSSI). |
| `/api/wifi/connect` | `POST` | `{"ssid":"...","password":"..."}` (saves to NVS on success). |
| `/api/wifi/reset` | `POST` | Erases NVS Wi-Fi credentials and reboots into Captive Portal mode. |

---

## Next Step Toward Gemini / Remote MCP

See [`docs/guide-esp32c6-led-gemini-flow.md`](../../../docs/guide-esp32c6-led-gemini-flow.md) for how `safety_engine.c`, JSON capability profiles, and Wi-Fi onboarding connect into Phase 1's Outbound TLS MQTT + OAuth 2.1 Remote MCP Gateway.
