# 월드 텍스처 원본 및 생성 요청문 기록

이 폴더(`assets/textures/source/`)에는 이미지 생성 도구(`image-generator`, Antigravity 내장 Gemini 이미지 생성 모델)로 만든 원본 질감 이미지를 보관한다.
요청문에는 프로젝트 이름·개인·학교 등 식별 정보를 일절 넣지 않고 질감의 형태·색·양식만 적었다.
모든 원본은 `tools/make_tileable.py`로 이음매 제거(half-shift 십자 혼합)와 밝기·대비 보정을 거쳐 게임용 텍스처로 변환한다.

## B. 바닥 3종

### 1. `ground_dirt_src.jpg` → `assets/textures/ground.bmp` (512×512 BMP)
- 도구: Antigravity `image-generator` (`gemini-3-pro-image` / `gemini-3.1-flash-image`)
- 요청 요약: 원근·그림자·물체·비네팅 없는 완전 평면 탑다운(orthographic) 타일링 질감. 블록·손그림 양식의 큼직하고 매트한 갈라진 붉은 황토 흙 슬랩(`#A07852~#B48860`)과 부드러운 갈색 틈(`#6E4E34`), 낮은 대비.
- 후처리: 512×512 리사이즈, 14% 폭 십자 이음매 혼합(경계 오차 `1.1/3.9 → 0.7/1.9`), 평균 휘도 `120.0`(기존 `120.2`), 대비 `0.82`.

### 2. `ground_ash_src.jpg` → `assets/textures/ground_ash.bmp` (512×512 BMP)
- 도구: Antigravity `image-generator`
- 요청 요약: 평면 탑다운 블록·손그림 양식의 잿빛 숲 바닥. 따뜻한 회갈색 재 판(`#5A5248~#685E52`), 차분한 숯 얼룩(`#3E3833`), 좁은 틈 사이에 드물고 은은한 주황 숯불 금(`#B85A26`). 밤 조명에서 동물·통나무가 묻히지 않게 중간~낮은 대비.
- 후처리: 512×512 리사이즈, 12% 폭 십자 이음매 혼합(경계 오차 `1.8/2.7 → 0.9/0.8`), 평균 휘도 `84.1`(기존 `81.8`), 대비 `0.68`.

### 3. `ground_grass_src.jpg` → `assets/textures/ground_grass.bmp` (512×512 BMP)
- 도구: Antigravity `image-generator`
- 요청 요약: 평면 탑다운 블록·손그림 양식의 젖은 강기슭 풀과 진흙. 채도 낮은 올리브 숲풀(`#3B582C~#496634`)과 부드러운 젖은 진흙 얼룩(`#544634`), 낮은 대비, 세밀한 잡음 금지.
- 후처리: 512×512 리사이즈, 16% 폭 십자 이음매 혼합(경계 오차 `1.0/1.1 → 0.6/0.5`), 평균 휘도 `73.0`(기존 `72.5`), 대비 `0.88`.

## C·D. 절벽 3종 및 동물·장애물 6종 (서버 503으로 절차적 스크립트 대체)
- 확인 결과: 바닥 3종 생성 후 절벽 생성을 시도했으나 `image-generator`의 `gemini-3.1-flash-image` 서버에서 용량 부족(`HTTP 503: UNAVAILABLE`)이 4회 연속 발생했고, 외부 API 키가 없으며 Codex CLI는 사용 금지 조건이었다.
- 대체 제작: 계획된 대체 절차에 따라 `tools/make_world_textures.py`로 사방 이음매 없는(periodic) 블록·손그림 스타일 질감 9종을 제작해 `assets/textures/world/`에 저장했다(`objectColor` 곱셈용 평균 휘도 `224~238/255`).
  - 절벽 3종(512×512): `wall_canyon.png`(붉은 사암 지층), `wall_forest.png`(숯빛 각진 암반), `wall_river.png`(이끼 낀 젖은 바위)
  - 동물·장애물 6종(256×256): `coat_gazelle.png`(털결·옆구리 띠), `coat_bison.png`(곱슬 털), `coat_elephant.png`(유기적 주름 가죽), `coat_hippo.png`(매끈한 가죽), `rock_obstacle.png`(바위 금), `log_bark.png`(통나무 나무결과 숯)
