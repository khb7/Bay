# UI 뼈대 레퍼런스 (2026-12-06 조사)

> 목적: 출시 기준 UI 뼈대(레이어 · 입력 · 화면 흐름)를 짜기 전 참고 자료 정리.
> ✓ = 1 차 자료 (공식 문서 · 개발자 발언) 이번 조사에서 확인, △ = 2 차 (리뷰 · 블로그) 또는 이번에 원문 확인 안 함.
> 전제 (system-design.md §1): 목표 · 점수 없는 샌드박스, 캐릭터 없는 자유 카메라, 연속 브러시 도구 11 종, UE5.

## 1. 엔진 구조 — 뼈대 자체

| 자료 | 내용 | 우리에게 |
|---|---|---|
| **CommonUI 입력 기초 / 입력 기술 가이드** (Epic) ✓ | Activatable Widget 트리로 입력 라우팅. 화면 맨 위 위젯만 입력 받음. 비활성 위젯은 라우팅 대상 아님. 위젯별 `GetDesiredInputConfig` (게임/메뉴/둘 다), 비활성 시 이전 설정 복원. Back 동작 자동 처리 | 도구 사용(게임 입력) ↔ 팔레트 · 일시정지(메뉴 입력) 전환의 근간. 지금 `IsInputKeyDown` 직접 폴링 구조를 Enhanced Input + CommonUI 로 옮길지 결정 필요 |
| **CommonUI 개요** (Epic) ✓ | 멀티플랫폼(마우스 · 패드) UI, 입력 장치별 버튼 아이콘 자동 교체 | 패드 지원 여부와 직결 |
| **Lyra 샘플 UI 구조** (x157 노트 △, Epic Lyra 문서 ✓) | UI Policy → 전체 레이아웃 1 개 + 우선순위 레이어 (Game → GameMenu → Menu → Modal). 입력은 활성 위젯이 있는 가장 높은 레이어로, 아무도 안 잡으면 Enhanced Input 으로 게임에 전달. UIExtension = HUD 슬롯을 GameplayTag 로 지정, 위젯은 갈아끼움 | 레이어 4 단 구조를 그대로 빌려올 후보. UIExtension 은 도구 11 종의 도구별 HUD 조각(브러시 옵션 등) 갈아끼우기에 맞음. GameFeature 까지는 과함 |

## 2. 같은 장르 — "장난감" 빌더의 UI

| 자료 | 내용 | 우리에게 |
|---|---|---|
| **Townscaper** (Stålberg, PC Gamer 인터뷰 ✓) | 스스로 "게임이 아니라 장난감". 조작 = 놓기 · 지우기 · 색 고르기뿐, "radically casual". 후속작들은 UI 옵션 · 도구 · 제스처가 더 많다고 지적 | 도구 11 종은 이미 Townscaper 보다 복잡 → 도구 고르기 UI 가 가장 큰 설계 과제 |
| **Tiny Glade** (리뷰 · 기사 △) | 글자 대신 아이콘 HUD, 튜토리얼 대신 만지며 발견. 시작 시 카메라 조작만 안내. "디오라마 장난감 상자" | 아이콘 중심 · 최소 HUD 의 직접 선례. 단 "제한적으로 느껴진다"는 비판도 있음 |
| From Dust (game-references.md §2) △ | 유일한 실시간 퇴적 게임 — 커서 자체가 도구("신의 손") | 브러시 커서가 UI 의 중심이 되는 선례. 원문 UI 분석은 미확인 |

## 3. 출시 요건 — 지키지 않으면 걸리는 것

| 자료 | 기준 | 우리에게 |
|---|---|---|
| **Steam Deck 호환성** (Steamworks 문서 ✓) | 30 cm 거리에서 읽힘. 1280×800 에서 가장 작은 글자 **최소 9 px, 권장 12 px**. 버튼 아이콘은 현재 입력 장치와 일치해야 함 (패드 쓰는데 키보드 아이콘 금지). SteamInput API 권장 | 패드 지원 = Deck 대응. 글자 크기 · 아이콘 교체를 뼈대 단계에서 넣어야 나중에 안 뜯음 |
| **Xbox Accessibility Guidelines** v3.2 (Microsoft ✓) | XAG 101 글자: 최소 기본 크기 + 플레이어가 크기 조절 가능하게. XAG 102 대비. XAG 107 입력: 키 재지정 · 누르기/유지 선택 | 콘솔 안 가도 접근성 기준선으로 씀. 글자 크기 배율 · 키 재지정을 설정 화면 요건에 넣을지 |
| Game Accessibility Guidelines (gameaccessibilityguidelines.com) △ | 글꼴 크기 조절 등 항목별 기본/중급/고급 | 원문 미확인 |

## 4. 이번에 못 찾은 것 / 다음 조사 후보

- Tiny Glade · Townscaper 개발자의 **UI 설계 발표 원문** (GDC Vault) — 이번 검색에 안 나옴.
- 시뮬레이션 상태(수분 · 조위 · 파고)를 **숫자 없이 화면으로 읽게 하는** 사례 — From Dust, 기타 시뮬 게임.
- Game UI Database (gameuidatabase.com) — 화면 유형별 스크린샷 모음 △, 레퍼런스 수집용.

## 5. 비슷한 게임에 있는 기능 점검 (2026-12-06 추가 조사)

| 기능 | 사례 | 우리 흐름에 |
|---|---|---|
| **되돌리기** | Tiny Glade: Ctrl+Z 횟수 제한 없음 (공략 글 1 건 △). Teardown 창작 모드: 지우개 없이 되돌리기만 (PC Gamer △) | 없었음 → 결정 필요. 물리 상태 스냅숏이라 비용 큼 |
| **사진 모드 · HUD 숨기기** | Tiny Glade: F11 로 UI 전부 숨김 + 해 슬라이더 (△). Teardown: 0.7.4 에 freecam · 줌 사진 모드 (fandom 업데이트 기록 △) | 없었음 → 추가 |
| 시간 조절 | Teardown 은 모드 쪽 time scale (△, 기본 게임 여부 미확인). 우리 설계는 이미 "기다림은 균일 고배속 건너뛰기" (milestones M5) | 흐름에 빠져 있었음 → 추가 |
| Townscaper 되돌리기 · 저장 슬롯 | 이번 검색으로 확인 못 함 | — |

링크: switchbladegaming.com/cozy-games/tiny-glade-tips-and-tricks/ · pcgamer.com/teardowns-new-creative-mode-update-is-a-major-leap-for-its-thriving-modding-scene · teardown.fandom.com/wiki/Updates

## 6. UI 전부 C++ — 참고할 프로젝트 (2026-12-06 추가 조사)

| 자료 | 내용 | 우리에게 |
|---|---|---|
| **Helium Rain** (Deimos Games, Steam 출시) ✓ | 게임 C++ 전체 7 만 줄 공개 (MIT, 에셋 없음 · 빌드 불가 · 참고용). UI 약 2 만 줄이 "전부 Slate · C++" (개발자 포럼 발언). UE 4.19 | **출시된 게임 중 C++ 만으로 UI 를 짠 확인된 사례.** 스타일 세트 · 메뉴 전환 · HUD 구조 참고. UE4 라 CommonUI 없음, 겉모습은 SF 평면풍이라 미감은 빌려오지 않음 |
| UE5 에디터 Starship 스타일 △ | 에디터 전체 룩이 C++ 스타일 세트로 정의 (엔진 소스 SlateCore/StarshipCoreStyle) | 스타일 세트를 코드로 정리하는 방식의 예. 게임 룩은 아님 |
| Tom Looman Survival Game · ShooterGame 샘플 △ | C++ 게임이지만 메뉴는 UMG (Looman), ShooterGame 은 Slate 메뉴 (이번에 원문 미확인) | — |
| 일반 검색 | "Slate 만으로 UI 를 짠 오픈소스 출시작" 은 Helium Rain 외 못 찾음 | — |

결론: **코드 구조 참고 (Helium Rain) 와 미감 참고 (Tiny Glade · Townscaper 등) 는 따로 간다.** C++ 로 짜는 것은 미감을 제한하지 않음 — 미감은 색 · 글꼴 · 아이콘 · 여백 · 움직임에서 나옴.

링크: github.com/niavok/HeliumRain · forums.unrealengine.com/t/full-c-source-code-for-helium-rain-a-realistic-space-sim/69317 · forums.unrealengine.com/t/helium-rain-a-realistic-space-opera-for-pc/34178/56

## 링크
- dev.epicgames.com/documentation/en-us/unreal-engine/input-fundamentals-for-commonui-in-unreal-engine
- dev.epicgames.com/documentation/en-us/unreal-engine/commonui-input-technical-guide-for-unreal-engine
- dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-advanced-multiplatform-user-interfaces-with-common-ui-for-unreal-engine
- dev.epicgames.com/documentation/en-us/unreal-engine/lyra-sample-game-in-unreal-engine
- x157.github.io/UE5/LyraStarterGame/CommonUI · x157.github.io/UE5/LyraStarterGame/Input/UIPolicy · x157.github.io/UE5/UIExtension
- pcgamer.com/townscapers-developer-on-how-its-radically-casual-design-is-inspiring-a-new-wave-of-low-stress-builders-to-adapt-the-blueprint
- pcgamer.com/games/city-builder/tiny-glade-review · spin.atomicobject.com/user-interface-games/
- partner.steamgames.com/doc/steamdeck/compat
- learn.microsoft.com/en-us/gaming/accessibility/guidelines · devdocs.xbox.com/build/game-principles/accessibility/xbox-accessibility-guidelines

## 7. 도구 아이콘 그림 — 어디서 가져오나 (2026-12-09 조사)

| 출처 | 라이선스 · 조건 | 우리에게 |
|---|---|---|
| **game-icons.net** △ (공식 about 페이지 + Iconify 표기) | CC BY 3.0 — 상업 사용 가능, 크레딧에 아이콘별 작가 표기 필요 (Lorc · Delapouite 등) | 4000 여 개, 단색 실루엣 RPG 풍. 삽 · 물뿌리개 등 있음. 단색이라 "물건 그림" 느낌은 약함 |
| **Lucide** △ (lucide.dev · 저장소 LICENSE) | ISC (+ Feather 부분 MIT) — 상업 사용 자유, 라이선스 문구 동봉 | shovel · mound-shovel · hand · droplet · wind 등. 선 아이콘 = 앱 UI 느낌, 게임 아이템 그림과는 거리 |
| **AI 생성** △ (PC Gamer · GamesRadar 등 2 차 보도) | Steam: 플레이어가 보는 사전 생성 AI 콘텐츠는 상점 페이지에 공개 의무, 저작권 책임은 개발자 | 6 개 정도는 직접 그리는 비용이 작아 얻는 것이 적음 |
| **직접 그림 (SVG)** | 우리 것 | 색 · 모양을 Tiny Glade 계열 룩에 맞출 수 있음. 시안을 보고 고르는 흐름 (§8) 과 맞음 |
| **엔진 그리기 경로** △ (Epic API 문서) | `FSlateVectorImageBrush` (SlateCore, SVG) · `FSlateSVGRasterizer` 존재. 에디터 Starship 스타일이 SVG 아이콘을 씀 | .uasset 없이 C++ 만으로 SVG 를 그릴 수 있는 길. **패키징 (Shipping) 빌드에서 SVG 가 그려지는지는 미확인** — 플러그인 쪽 보고: 5.5 에서 색이 바뀜 · 패키지에서 빈 그림. 작은 시험 필요. 안 되면 PNG 로 미리 래스터 |

링크: game-icons.net/about.html · lucide.dev/icons/shovel · github.com/lucide-icons/lucide · pcgamer.com/software/ai/steam-updates-ai-disclosure-form-… · dev.epicgames.com/documentation/unreal-engine/API/Runtime/SlateCore/FSlateVectorImageBrush · …/FSlateSVGRasterizer

### 7-0. 엔진 SVG 시험 결과 (2026-12-11, UE 5.8 · `-game` 과 Shipping 패키지, 1280×800)

- **그려진다 — `-game` 과 Shipping 패키지가 같은 그림.** `FSlateVectorImageBrush` (파일 경로) → `UImage`. 색 틀어짐 없음 (시안 HTML 의 크롬 렌더와 눈으로 비교). 기록은 `Docs/design/ui-03-log.md`.
- **그라디언트 지원 (linearGradient). 단 좌표는 `%` 로 써야 함** — 엔진 파서 nanosvg 는 `x2="1"` 을 비율이 아니라 1 px 로 읽어 (`nsvg__convertToPixels`: 단위 없는 값은 그대로) 단색처럼 나온다. `x2="100%"` 는 됨.
- **`<symbol>` · `<use>` 는 못 읽음** (nanosvg 요소 목록에 없음) → 아이콘마다 독립 파일, 그라디언트도 파일 안에.
- 되는 것: `path` · `rect` · `circle` · `ellipse` · `g` · `transform="rotate(a cx cy)"` · `fill-rule="evenodd"` · `stroke-opacity` · `stop-opacity` · `opacity`.
- **패키지에 싣기**: SVG 는 쿠킹 대상이 아님 → `DefaultGame.ini` `+DirectoriesToAlwaysStageAsUFS=(Path="UI/Icons")`. pak 안에서 읽힘.
- 없는 것: CSS `filter: grayscale` · `box-shadow` 에 해당하는 Slate 기능 → 비활성 칸은 투명도만, 선택 칸은 밝은 테두리만.
- PNG 로 미리 굽는 대안은 필요 없어짐.

### 7-2. HUD 숨기기 — 비슷한 게임 (2026-12-11 조사, ui-03)

| 사례 | 키 · 방식 | 우리에게 |
|---|---|---|
| **Tiny Glade** △ (Steam 토론 · 가이드, 커뮤니티) | 사진 모드에서 H 로 UI 숨김. 키는 설정에서 재지정 가능. 한 기사는 F11 이라 적음 (구버전일 수 있음). 자동 타임랩스 중엔 숨기기 키가 안 먹음 | 키 재지정 가능하게 |
| **Minecraft Java** △ (minecraft.wiki HUD) | F1 토글. 일부 화면 겹침 (overlay) 은 F1 에서도 안 숨겨짐 | F1 = 가장 널리 알려진 관례. "알림 일부는 남김" 의 선례 |
| **Satisfactory** △ (공식 wiki Controls · 공식 Q&A) | 건축 모드 T = Toggle HUD. Q&A 에 "숨긴 HUD 가 건축 모드를 나와도 계속 숨겨져 있다" 보고 | 숨김 상태가 남아 헷갈림 → **저장하지 않고 들어올 때마다 보임** |
| **FFXIV** △ (Destructoid · Dot Esports) | Scroll Lock, 패드 LB + 보기 · L1 + 터치패드, 재지정 가능 | 패드는 보기 (Select 계열) 버튼 |
| **XAG 117** △ (Microsoft) | 움직이거나 저절로 바뀌는 내용을 멈추거나 숨기는 방법을 둘 것 | HUD 숨기기가 이 항목에도 맞음 |

결정 (ui-01-design §5.3): **F1 · 패드 보기**, 재지정 가능. 늘 보이는 판만 숨기고 행동 응답 알림 (되돌리기 · 저장) 은 잠깐 뜸 (완전히 깨끗한 화면은 사진 모드). 숨김 상태 저장 안 함. 엔진 기본 디버그 키 F1 (와이어프레임, 개발 빌드) 은 `DefaultInput.ini` `[/Script/Engine.PlayerInput]` 에서 뺌.

링크: [Tiny Glade Steam 토론](https://steamcommunity.com/app/2198150/discussions/0/597396334368045914/) · [Tiny Glade 조작 가이드](https://steamcommunity.com/sharedfiles/filedetails/?id=3345762737) · [Tiny Glade Steam Deck](https://steamcommunity.com/app/2198150/discussions/0/4844274259591455633/) · [Switchblade Gaming](https://www.switchbladegaming.com/cozy-games/tiny-glade-tips-and-tricks/) · [Minecraft HUD](https://minecraft.wiki/w/Heads-up_display) · [Satisfactory Controls](https://satisfactory.wiki.gg/wiki/Controls) · [Satisfactory Q&A](https://questions.satisfactorygame.com/post/69ba0d47f991d027c570444f) · [FFXIV](https://dotesports.com/mmo/news/ff14-how-to-hide-the-ui) · [XAG 117](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/117). Townscaper · Dorfromantik 은 찾지 못함.

### 7-1. 시뮬 · 서바이벌 게임 아이콘 방식 (2026-12-09 추가 조사)

| 사례 | 방식 | 우리에게 |
|---|---|---|
| **Satisfactory** △ (공식 모딩 문서 docs.ficsit.app) | 아이템 · 건물 아이콘을 **게임 안 메시를 렌더해서** 만듦 (render target 캡처), 바탕 투명. 전체 룩 "Industrial Sci-Fi" | "물건 사진" 계열 — 음영 · 재질이 있음 |
| **Cities: Skylines** △ (모딩 문서 스프라이트 목록) | 툴바 아이콘이 이름 붙은 스프라이트 세트, 상태별 변형 (Disabled · Focused · Hovered · Pressed) | 칸 상태 (선택 · 못 씀 · 누름) 를 아이콘 변형으로 두는 방식 |
| **Subnautica** △ (공식 해부 자료 못 찾음. 개발사 crew 페이지: 아이콘 담당 1 인, 아트 디렉터 Strader 일러스트 전공) | 아이템 그림은 음영 있는 반사실 물건 그림, 어두운 반투명 칸 위 (커뮤니티 · 모드 자료 기준). 포럼에 "새 아이콘들이 서로 구분이 안 된다" 불만 1 건 | 반투명 어두운 칸 + 밝은 물건 그림. 비슷한 실루엣끼리 구분 안 되는 위험 → 실루엣 시험 필수 |
| ss3d 아트 가이드 △ | 렌더한 물건을 어두운 반투명 칸에 놓을 때 밝은 외곽선 | 모래 (밝음) · 바다 (어두움) 둘 다 위에 뜨므로 외곽선 필요 |

결론: 시뮬 · 서바이벌 계열은 **평면 그림이 아니라 음영 · 재질이 있는 물건 그림** (렌더 또는 그 느낌으로 그린 그림) 을 **어두운 반투명 칸** 에 놓는다. 우리는 도구 3D 메시가 없으므로 SVG 그라디언트로 음영을 그린다 (Slate SVG 래스터라이저가 그라디언트를 지원하는지는 시험 때 함께 확인).

링크: docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/generating_icons.html · …/Modeling/style.html · skylines-modding-docs.readthedocs.io/en/master/resources/UI-Sprites-8.html · unknownworlds.com/news/the-crew-of-subnautica · forums.unknownworlds.com/discussion/comment/2348859 · ss3d.gitbook.io/art-guide/2d/ui-elements/icons

## 8. 멀티 저장 · 되돌리기 — Raft (2026-12-09 조사, ui-02 결정용)

- **방장이 세계를 가짐**: 공식 전용 서버 없음, 방장 PC 에서만 세계가 돈다. 저장 파일도 방장 쪽 (`LocalLow\Redbeet Interactive\Raft\User\User_<SteamID>\World\`).
- **자동 저장 10 분** (설정에서 끔), **손님이 나갈 때도 자동 저장**, 손님 인벤토리도 방장 저장에 같이 (Update 6).
- **백업은 파일 깨짐 대비용** (Update 10 저장 개편부터) — 게임 안에서 과거로 되감는 기능 아님. 되감으려면 사람이 폴더를 복사해 두는 수밖에.
- **되돌리기 · 롤백 없음**. 죽으면 바로 저장해 이전 저장을 덮음 (벌칙 회피 막기).
- 시사점: 협동 생존 게임은 "되감기" 를 안 준다 — 세계는 하나, 계속 흐름. 우리 되돌리기 (§5.5) 는 혼자일 때의 창작 편의로 보는 게 맞음.
- 출처: [Raft wiki Update 6](https://raft.fandom.com/wiki/Update_6?oldid=8457) · [Steam 토론 — 백업 목적](https://steamcommunity.com/app/648800/discussions/0/3044978436773733305) · [Steam 토론 — 죽음 저장](https://steamcommunity.com/app/648800/discussions/0/3002172045208758547) · [전용 서버 없음](https://www.redswitches.com/blog/raft-dedicated-server-setup-hosting-requirements-and-limits/) · [저장 위치](https://www.magicgameworld.com/?p=19370) — 공식 패치 노트 원문은 못 봄 (wiki · 커뮤니티 기준)
