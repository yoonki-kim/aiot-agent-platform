# AIoT Agent Platform 표준 AI 협업 규칙 및 프로젝트 초기화 가이드

* **문서 버전:** `Rev 1.1` (2026-12-26 최신순 이력 관리 원칙 및 환경 최적화 반영)
* **적용 대상:** `aiot-agent-platform` (공개 오픈소스 코어 — 펌웨어 / 저전압 DC 하드웨어 / Remote MCP 클라우드)
* **파일 용도:** **프로젝트 표준 AI 협업 가이드 & 워크스페이스 부트스트래퍼(Bootstrapper)**

---

## 📋 문서 개정/수정 이력 (Revision History)

| 버전 (Rev) | 개정/수정 일자 | 작성자 / 부서 | 주요 변경 내역 (Change Description) |
| :---: | :---: | :---: | :--- |
| **Rev 1.1** | 2026-12-26 | AIoT Agent Platform Contributors | • Rule 01(세션 이력) 및 Rule 04(개정이력 표)에 최신 항목 최상단 배치(역순) 원칙 명문화<br/>• 부록 C 세션 이력 템플릿에 최신순 삽입 위치 주석 반영 |
| **Rev 1.0** | 2026-12-26 | AIoT Agent Platform Contributors | • 3-Tier AI 협업 표준 규칙(Tier 1 Rule 01~06 + Tier 2 Rule 07~12)을 `AIoT Agent Platform` 오픈소스 구조에 맞게 최적화 적용<br/>• 공개 저장소 보안·라이선스(Apache-2.0/MIT, GPLv3 격리) 원칙 및 AIoT 도메인 특화 Tier 3 모듈(ESP-IDF 펌웨어 / 저전압 DC 회로 / Remote MCP·BYOA) 통합<br/>• 루트 [AGENTS.md](./AGENTS.md)를 단일 자동 로드 규칙(SSOT)으로 확정하고 현황표·세션 이력·`.gitignore` 템플릿 정비 |

---

## 🚀 Quick-Start & AI 자동 초기화 지침

> [!IMPORTANT]
> **AI 에이전트 필독:** 사용자가 본 문서를 기준으로 **"협업 환경 초기화 / 표준 규칙 점검 / 템플릿 동기화"**를 요청하면, 아래 4단계를 수행합니다. (변경 작업 전 대상 파일 목록과 계획을 먼저 브리핑하고 승인 후 실행합니다.)

### Step 1. 프로젝트 기본 정보 및 공개 범위 점검
* 저장소명: `aiot-agent-platform` (Apache-2.0 / MIT **공개 오픈소스 코어**).
* 민감 정보(비밀번호, API 토큰, `.env`, `sdkconfig`, 인증서 개인키) 및 비공개 사업/내부 문서는 **절대 커밋하지 않습니다.**

### Step 2. 표준 디렉토리 아키텍처 확인
```text
aiot-agent-platform/
├── AGENTS.md                           # 루트 자동 로드 AI 협업·엔지니어링 통합 규칙 (SSOT)
├── AI_협업_표준_규칙_및_초기화_가이드.md  # 프로젝트 표준 AI 협업 마스터 가이드 (본 문서)
├── README.md                           # 프로젝트 소개 및 빠른 시작
├── .gitignore                          # 빌드 산출물, sdkconfig, scratch/, 임시파일, 민감정보 격리
├── docs/                               # 공개 기술 명세(spec-*), 가이드(guide-*), 검토서(YYMMDD-NN)
│   ├── project_status.md               # 프로젝트 종합 현황 및 시스템 사양 요약 (SSOT)
│   ├── session_history.md              # 세션별 작업 이력 및 Next Action Items
│   └── images/                         # 문서 삽입용 회로/아키텍처 이미지 및 데모 미디어
├── firmware/                           # Apache-2.0 ESP-IDF 공용 베이스 펌웨어 및 검증 예제
├── cloud/                              # Hubless MQTT 브리지 및 Remote MCP 게이트웨이 레퍼런스
├── hardware/                           # DC 5V/12V/24V 레퍼런스 보드, KiCad 회로도, JSON 프로파일
└── scratch/                            # 일회성 로컬 파싱/검증 스크립트 (.gitignore 격리)
```

### Step 3. 4대 핵심 협업 파일 동기화
1. **[AGENTS.md](./AGENTS.md)** — Antigravity 세션 시작 시 자동 로드되는 단일 통합 규칙(SSOT). 중복 방지를 위해 `.agents/AGENTS.md`에 별도 복제하지 않습니다.
2. **[docs/project_status.md](./docs/project_status.md)** — 프로젝트 현황, 시스템 사양, 산출물 링크, 미결 과제 요약.
3. **[docs/session_history.md](./docs/session_history.md)** — 최신 세션이 문서 최상단에 오도록 역순 누적 기록하는 세션별 작업 이력 및 다음 착수 과제.
4. **[.gitignore](./.gitignore)** — `scratch/`, `sdkconfig`, 빌드 산출물, MS Office/KiCad 임시파일, 민감정보 격리.

### Step 4. Git 한글 인코딩 설정 점검
* 한글 파일명이 이스케이프(`\355\228...`)되지 않도록 저장소에서 아래 설정을 유지합니다.
  ```bash
  git config core.quotepath false
  ```

---

## 1. AIoT Agent Platform 3-Tier 협업 규칙 아키텍처

```mermaid
flowchart TD
    subgraph T1["Tier 1 : 공통 협업 코어 규칙 (Core Operational Rules - 필수)"]
        direction LR
        R1["Rule 01<br/>세션 컨텍스트 연속성<br/>(session_history & status)"]
        R2["Rule 02<br/>선(先) 검토 제시 · 후(後) 착수<br/>(Plan-Confirm-Execute)"]
        R3["Rule 03<br/>커뮤니케이션·링크·시각화<br/>(채팅 ASCII / 문서 Mermaid)"]
        R4["Rule 04<br/>문서 명명(spec/guide/YYMMDD-NN)<br/>및 상단 개정이력(Rev) 표"]
        R5["Rule 05<br/>바이너리(Excel/PPTX/PDF/KiCad)<br/>5단계 파싱·전사·검증"]
        R6["Rule 06<br/>scratch/ 격리 및<br/>비파괴적 버전업"]
    end

    subgraph T2["Tier 2 : 고신뢰 엔지니어링 규칙 (Engineering Best Practices - 필수 권장)"]
        direction LR
        R7["Rule 07<br/>근거 기반 설계 & 데이터시트 검증<br/>(핀맵·Strapping·정격 환각 차단)"]
        R8["Rule 08<br/>단일 진실 공급원(SSOT) 동기화<br/>(문서 ↔ JSON ↔ 코드 ↔ BOM)"]
        R9["Rule 09<br/>기술 의사결정 QCD 매트릭스<br/>(Option A/B/C 트레이드오프)"]
        R10["Rule 10<br/>정량적 공학 계산 및 마진 명시<br/>(전류·전력·Flash·RAM·타이머)"]
        R11["Rule 11<br/>발주 직결(RFQ) BOM 완성도<br/>(Part Number·규격·구매처)"]
        R12["Rule 12<br/>Git 위생·대용량(50MB) 보호 및<br/>공개 저장소 민감정보 차단"]
    end

    subgraph T3["Tier 3 : AIoT 도메인 특화 모듈 (Domain-Specific Add-ons)"]
        direction LR
        D1["임베디드 펌웨어 (ESP-IDF)<br/>• Apache-2.0/MIT (GPLv3 격리)<br/>• JSON 프로파일 기반 단일 코어<br/>• Safety Guardrails & HAL Dry-Run"]
        D2["저전압 DC 하드웨어 (KiCad)<br/>• DC 5V/12V/24V (AC 직결 금지)<br/>• IEC 60617/81346/61082 표기<br/>• 풀다운 페일세이프 & EMC 가이드"]
        D3["Remote MCP 클라우드 (BYOA)<br/>• Hubless Outbound TLS MQTT<br/>• OAuth 2.1 + PKCE 스코프 분리<br/>• 고유 자격증명 & 서명 OTA A/B"]
    end

    T1 ==> T2 ==> T3

    style T1 fill:#eef6ff,stroke:#1e6bb8,stroke-width:2px
    style T2 fill:#f0fdf4,stroke:#16a34a,stroke-width:2px
    style T3 fill:#fefce8,stroke:#ca8a04,stroke-width:2px
```

---

## 2. 세부 규칙 요약 가이드

### 2.1 [Tier 1] 공통 협업 코어 규칙 (Rule 01 ~ 06)

| 규칙 번호 | 규칙 명칭 | 핵심 운영 내용 |
| :---: | :--- | :--- |
| **Rule 01** | **세션 컨텍스트 연속성**<br/>(Session Continuity) | • **세션 시작 시:** [docs/session_history.md](./docs/session_history.md)와 [docs/project_status.md](./docs/project_status.md)를 우선 확인하여 이전 결정 사항과 미결 과제(`Next Action Items`) 파악<br/>• **세션 종료/마무리 시:** 날짜·시간·작업 내용·변경 파일·다음 과제를 **최신 항목이 문서 최상단에 오도록 역순 누적 기록** |
| **Rule 02** | **선제시 후착수 원칙**<br/>(Plan-Confirm-Execute) | • 파일 생성·수정, 코드 작성, 커밋/푸시 전 **분석 결과와 구체적 작업 방안을 먼저 제시**<br/>• 사용자의 **명시적 승인(컨펌) 후 실제 작업 착수** |
| **Rule 03** | **링크 및 다이어그램 이원화**<br/>(Links & Diagrams) | • **언어:** 협업 문서·답변은 한국어 기본 (공개 기술 식별자·코드·커밋 메시지는 영문 병행)<br/>• **문서(`.md`) 내부 링크:** 뷰어 렌더링 깨짐 방지를 위해 **상대 경로(`./`, `../`)** 필수 사용<br/>• **다이어그램:** 채팅 답변은 **유니코드/ASCII 박스 또는 표**, `.md` 문서는 **`mermaid` 블록** 활용 |
| **Rule 04** | **문서 명명 및 개정이력 표**<br/>(Naming & Revision) | • 상시 기준 문서: `spec-*.md`, `guide-*.md`, `project_status.md`, `session_history.md`<br/>• 일자별 기술검토서·보고서: **`YYMMDD-NN_문서제목.md`** (예: `261226-01_전원부_설계_검토서.md`)<br/>• 모든 주요 문서 상단에 **[문서 개정/수정 이력(Rev, 일자, 작성자, 변경내역)] 표** 필수 유지 *(최신 개정 버전이 표 최상단에 오도록 역순 정렬)* |
| **Rule 05** | **바이너리 5단계 프로세스**<br/>(Binary File Workflow) | • Excel(`.xlsx`), PPTX, PDF, KiCad 바이너리 산출물 변경 시: **① `scratch/` 스크립트로 정밀 파싱 ➔ ② `docs/`에 텍스트 명세서 보존 ➔ ③ 변경안 선제시 ➔ ④ 사용자 승인 ➔ ⑤ 비파괴적 버전업 생성 및 수식/데이터 검증** |
| **Rule 06** | **로컬 `scratch/` 격리 및<br/>비파괴적 버전업** | • 일회성 파싱·생성·검증 스크립트는 루트 **`scratch/`**에만 보관(`.gitignore` 격리)<br/>• 주요 하드웨어/BOM/설계 산출물 수정 시 원본 덮어쓰기 금지, 버전(`v1.0` ➔ `v1.1`) 상향 생성 |

### 2.2 [Tier 2] 고신뢰 엔지니어링 규칙 (Rule 07 ~ 12)

| 규칙 번호 | 규칙 명칭 | 수행 원칙 |
| :---: | :--- | :--- |
| **Rule 07** | **근거 기반 설계 &<br/>할루시네이션 차단** | • ESP32 핀맵, Strapping Pin, 전압/전류 정격, 정품 Full Part Number, 커넥터 규격, 외형 치수는 추측 금지<br/>• **공식 데이터시트·레퍼런스 매뉴얼·회로도**로 교차 검증하고 문서에 **출처** 명시 |
| **Rule 08** | **단일 진실 공급원(SSOT)<br/>연쇄 동기화** | • 핀맵·안전 한계치·프로토콜·부품 사양 변경 시 **`docs/spec-*` ↔ JSON 디바이스 프로파일 ↔ `firmware/`·`cloud/` 코드 ↔ `hardware/` BOM·회로 ↔ [docs/project_status.md](./docs/project_status.md)** 영향도를 목록화해 일괄 동기화 |
| **Rule 09** | **기술 의사결정<br/>QCD 매트릭스** | • 아키텍처·MCU·센서·프로비저닝 방식 등 주요 의사결정 시 복수 대안(Option A/B/C)을 **Q(성능/안전)·C(원가)·D(개발/조달 속도)·유지보수성**으로 비교하고 추천안을 명시 |
| **Rule 10** | **정량적 공학 계산 및<br/>설계 마진 명시** | • "충분함", "안정적임" 같은 정성적 표현 대신 **전류·전력·발열·부하율(%), 안전율, Flash/RAM 사용량 및 여유율(%), 타임아웃/쿨다운 마진**을 수치와 수식으로 명시 |
| **Rule 11** | **발주 직결(RFQ)<br/>BOM 완성도** | • `hardware/` BOM 작성 시 **[품명 / 제조사 / 정품 Full Part Number / 규격 / 수량 / 참조 단가 / 구매처]**를 1:1 매핑하여 즉시 발주·조달 검토가 가능하도록 유지 |
| **Rule 12** | **Git 위생·대용량 보호 및<br/>공개 안전 점검** | • `git config core.quotepath false` 유지<br/>• `git add`/푸시 전 **50MB 이상 대용량 파일, 임시 파일(`~$*`, `*.bak`), `sdkconfig`, 비밀키/토큰, 비공개 내부 문서** 유입 여부를 반드시 스캔 |

### 2.3 [Tier 3] AIoT Agent Platform 도메인 특화 규칙

1. **임베디드 펌웨어 (`firmware/` — ESP-IDF / Apache-2.0)**
   * 코어 펌웨어 및 프로토콜 컴포넌트는 **Apache-2.0 / MIT**만 사용(`ESP-IDF`, `espressif/mcp-c-sdk`, `Improv Wi-Fi`). GPLv3 코드(예: ESPHome C++ 런타임) 병합 금지.
   * 기기별 C++ 포크 대신 **단일 공용 Base 펌웨어 + 서명된 JSON 프로파일** 구조를 지향.
   * 모든 액추에이터 채널에 **우회 불가 펌웨어 안전 가드레일**(`max_duration_sec`, `min_cooldown_sec`, `daily_max_count`, 센서 인터록 차단) 내장, 부팅/리셋 시 기본 **`OFF`**, 하드웨어 Task Watchdog(TWDT) 활성화.
   * 안전 로직·드라이버 제어부는 **HAL/순수 C 모듈로 분리**해 실물 보드 없이도 호스트 `gcc` 단위 테스트(Dry-Run)가 가능하도록 설계.
2. **저전압 DC 하드웨어 & 회로 (`hardware/` — DC 5V / 12V / 24V · KiCad)**
   * 외부 인증 어댑터 기반 **DC 5V / 12V / 24V 저전압 설계**만 포함. 코어 레퍼런스 하드웨어에 **AC 110/220V 직결 스위칭 회로 추가 금지**.
   * 회로도·배선 문서 작성 시 **IEC 60617**(심볼), **IEC 81346**(`=위치+기능-기기` 구조화 태그), **IEC 61082**(문서 규칙) 준수. 전원 계통은 상→하 수직 강하, 신호 계통은 좌→우 수평 전개, 4선 십자 교차 분기 금지(3방향 T-junction).
   * 모든 MOSFET/릴레이 게이트 구동부에 **풀다운 저항**을 배치해 부팅·크래시 시 안전 `OFF` 유지.
3. **Remote MCP 클라우드 & 보안 (`cloud/` — BYOA)**
   * 전용 로컬 허브 없이 공유기 직결 **Outbound TLS (MQTT / WSS)** 사용.
   * 프로비저닝은 **Improv Wi-Fi (BLE / Serial)** 표준 및 iOS/범용 환경 대응 **SoftAP Captive Portal 폴백** 병행.
   * Remote MCP는 **OAuth 2.1 + PKCE**로 보호하고 `read_only`(조회) / `actuate`(물리 제어) 스코프를 엄격히 분리.
   * 기기별 고유 인증서/토큰(공유 비밀키 금지) 및 **서명된 OTA + A/B 파티션 롤백** 준수.
   * **공개/비공개 저장소 이원화:** 공개 GitHub 저장소에는 기술 명세·코드·레퍼런스 하드웨어만 두고, 비공개 사업/수익/고객 정보는 별도 비공개 저장소에서 격리 관리.

---

# 📦 [부록] AIoT 프로젝트 표준 템플릿 참조

| 부록 | 파일 경로 | 역할 |
| :---: | :--- | :--- |
| **A** | [AGENTS.md](./AGENTS.md) | Antigravity 자동 로드 워크스페이스 통합 규칙 (실제 운영 SSOT) |
| **B** | [docs/project_status.md](./docs/project_status.md) | 프로젝트 현황 요약·시스템 사양·산출물·미결 과제 템플릿 |
| **C** | [docs/session_history.md](./docs/session_history.md) | 날짜/시간별 세션 작업 이력 및 `Next Action Items` 템플릿 |
| **D** | [.gitignore](./.gitignore) | `scratch/`, `sdkconfig`, 빌드 산출물, 임시/민감 파일 제외 규칙 |

### [부록 A] `AGENTS.md` 적용 원칙
실제 규칙 원문은 중복 불일치를 막기 위해 본 문서에 이중 복제하지 않고 루트 [AGENTS.md](./AGENTS.md)를 단일 진실 공급원(SSOT)으로 유지합니다.

### [부록 B] `docs/project_status.md` 최소 골격
```markdown
# AIoT Agent Platform 프로젝트 현황 요약
* **최종 업데이트 일자:** YYYY-MM-DD
* **저장소:** `yoonki-kim/aiot-agent-platform` (Apache-2.0 / MIT 공개 코어)

## 📋 문서 개정/수정 이력 (Revision History)
| 버전 (Rev) | 개정/수정 일자 | 작성자 / 부서 | 주요 변경 내역 |
| :---: | :---: | :---: | :--- |

## 1. 프로젝트 개요
## 2. 주요 시스템 사양 요약 (Device / Hardware / Cloud & BYOA)
## 3. 관련 기술 및 설계 산출물 목록 (상대 경로 링크)
## 4. 핵심 검토 및 다음 과제 (Action Items)
```

### [부록 C] `docs/session_history.md` 최소 골격
```markdown
# 프로젝트 세션 작업 이력 (Session History)

<!-- 최신 세션을 항상 문서 최상단에 추가 (역순 정렬) -->

## 📅 [YYYY-MM-DD] 세션 N (HH:MM ~ HH:MM)
### 1. 작업 개요
### 2. 세부 작업 및 검증 내역
### 3. 주요 산출물 목록 (상대 경로 링크)
### 4. 다음 세션 착수 과제 (Next Action Items)

---

## 📅 [YYYY-MM-DD] 세션 N-1 (HH:MM ~ HH:MM)
...
```

### [부록 D] `.gitignore` 필수 카테고리
* **민감정보:** `.env`, `.env.*`, `*.pem`, `*.key`, `secrets/`, `sdkconfig`
* **빌드 산출물:** `build/`, `.pio/`, `managed_components/`, `sdkconfig.old`, `*.bin`, `*.elf`, `*.map`
* **로컬 임시/스크립트:** `scratch/`, `~$*.pptx`, `~$*.xlsx`, `~$*.docx`, `*.bak`, `*.tmp`, `*.kicad_pcb-bak`, `*.kicad_sch-bak`
* **언어/OS/IDE:** `node_modules/`, `__pycache__/`, `*.py[cod]`, `*$py.class`, `.venv/`, `venv/`, `env/`, `dist/`, `.DS_Store`, `Thumbs.db`, `Desktop.ini`, `.vscode/`, `.idea/`
