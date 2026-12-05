// 최종 보고서(.docx)를 만든다. 과제 안내서(최종 보고서 내용 1~8)의 순서를 따른다.
// 쓰는 법: 임시 폴더에서 `npm install docx` 후 `node tools/make_report.js <docx 모듈이 있는 폴더> <출력 파일>`.
// 실행 화면 그림은 docs/report/shots/*.png를 쓴다(없는 그림은 건너뛴다).
const path = require("path");
const fs = require("fs");
const moduleDir = process.argv[2] || ".";
const outFile = process.argv[3] || "docs/report/STAMPEDE_최종보고서.docx";
const docx = require(path.join(path.resolve(moduleDir), "node_modules", "docx"));
const { Document, Packer, Paragraph, TextRun, Table, TableRow, TableCell, WidthType, ShadingType, AlignmentType, HeadingLevel,
        ImageRun, BorderStyle, LevelFormat, Footer, PageNumber } = docx;

const FONT = "맑은 고딕";
const SHOTS = path.join("docs", "report", "shots");
const PAGE_WIDTH = 9638; // A4(11906) - 좌우 여백 1134 × 2 (DXA)

function text(value, options = {}) { return new TextRun({ text: value, font: FONT, size: 20, ...options }); }
function p(value, options = {}) {
  const runs = Array.isArray(value) ? value : [text(value)];
  return new Paragraph({ children: runs, spacing: { after: 100, line: 300 }, ...options });
}
function h1(value) { return new Paragraph({ heading: HeadingLevel.HEADING_1, children: [new TextRun({ text: value, font: FONT })] }); }
function h2(value) { return new Paragraph({ heading: HeadingLevel.HEADING_2, children: [new TextRun({ text: value, font: FONT })] }); }
function bullet(value) {
  return new Paragraph({ numbering: { reference: "bullets", level: 0 }, children: [text(value)], spacing: { after: 60, line: 290 } });
}
function note(value) { return p([text(value, { color: "B00020", bold: true })]); }

const border = { style: BorderStyle.SINGLE, size: 4, color: "8A8A8A" };
const borders = { top: border, bottom: border, left: border, right: border };
function cell(value, width, header) {
  const lines = String(value).split("\n");
  return new TableCell({
    width: { size: width, type: WidthType.DXA }, borders,
    shading: header ? { type: ShadingType.CLEAR, fill: "E9E2D6", color: "auto" } : undefined,
    margins: { top: 60, bottom: 60, left: 90, right: 90 },
    children: lines.map(line => new Paragraph({ children: [text(line, { size: 18, bold: !!header })], spacing: { after: 30, line: 260 } })),
  });
}
function table(widths, rows) {
  const total = widths.reduce((a, b) => a + b, 0);
  return new Table({
    width: { size: total, type: WidthType.DXA }, columnWidths: widths,
    rows: rows.map((row, index) => new TableRow({ tableHeader: index === 0, cantSplit: true,
      children: row.map((value, column) => cell(value, widths[column], index === 0)) })),
  });
}
function gap() { return new Paragraph({ children: [], spacing: { after: 80 } }); }

// 그림 두 장을 한 줄에(표 없이 한 문단에 나란히). 없는 파일은 건너뛴다.
function shots(files, captions) {
  const out = [];
  const runs = [];
  const width = files.length === 1 ? 420 : 300;
  files.forEach((file, index) => {
    const full = path.join(SHOTS, file);
    if (!fs.existsSync(full)) { return; }
    if (runs.length > 0) { runs.push(text("  ")); }
    runs.push(new ImageRun({ type: "png", data: fs.readFileSync(full), transformation: { width, height: Math.round(width * 9 / 16) },
                             altText: { title: captions[index], description: captions[index], name: file } }));
  });
  if (runs.length === 0) { return out; }
  out.push(new Paragraph({ children: runs, alignment: AlignmentType.CENTER, spacing: { before: 80, after: 40 }, keepNext: true }));
  out.push(new Paragraph({ children: [text(captions.join("   |   "), { size: 17, color: "555555" })], alignment: AlignmentType.CENTER,
                           spacing: { after: 140 } }));
  return out;
}

const body = [];
body.push(new Paragraph({ children: [text("컴퓨터 그래픽스  |  2026년 2학기", { size: 20, color: "555555" })], spacing: { after: 60 } }));
body.push(new Paragraph({ children: [text("STAMPEDE 협곡 탈출", { size: 44, bold: true })], spacing: { after: 60 } }));
body.push(new Paragraph({ children: [text("최종 프로젝트 보고서  ·  3D Interactive Program", { size: 24 })], spacing: { after: 60 } }));
body.push(new Paragraph({ children: [text("2023180031 장수현(01반)  ·  2023184005 김동형(03반)", { size: 20 })], spacing: { after: 240 },
                          border: { bottom: { style: BorderStyle.SINGLE, size: 8, color: "8A5A2B", space: 6 } } }));

// ── 1 ──
body.push(h1("1. 최종 프로젝트 소개 및 결과"));
body.push(p("산불을 피해 협곡으로 몰려든 동물 떼 위에서 새끼 원숭이가 동물의 등을 건너뛰며 출구로 향하는 3D 쿼터뷰 점프 액션 게임이다. " +
            "앞에 나타나는 장애물에 맞는 동물로 갈아타 능력을 써서 돌파하고, 갈림길에서는 험한 길로 들어가 우는 아기 동물을 구한다."));
body.push(h2("게임의 목표"));
body.push(bullet("스테이지 3개(불타는 협곡, 잿빛 숲, 새벽 강기슭)를 체력 3으로 끝까지 달려 출구에 도착한다."));
body.push(bullet("스테이지마다 갈림길 3곳의 험한 길에 아기 동물이 한 마리씩 있다. 아홉 마리(9종)를 모두 구하면 토끼 캐릭터가 열린다."));
body.push(bullet("기록 모드에서는 쓰러질 때까지 달려 점수(거리 + 구조 + 묘기)를 겨룬다."));
body.push(h2("진행 방식"));
body.push(bullet("동물 떼는 스스로 달린다. 플레이어는 좌우로 움직이고, 사거리 안의 다른 동물을 마우스로 골라 뛰어 옮겨 탄다."));
body.push(bullet("장애물마다 맞는 동물이 있다: 균열은 가젤의 도약, 바위는 들소의 돌진, 불길은 코끼리의 물 뿌리기, 강은 하마."));
body.push(bullet("갈림길 벽에는 표지판이 걸려 있다. 들소 위험 표지와 우는 아기 얼굴이 걸린 쪽이 험한 길, 풀빛 표지가 걸린 쪽이 쉬운 길이다. " +
                 "험한 길에는 마주 달려오는 동물과 통나무가 많고, 그 끝에서 아기 옆을 지나가면 등에 태울 수 있다."));
body.push(bullet("착지에 실패하거나 장애물·통나무·마주 오는 동물에 부딪히면 체력을 1 잃고 가까운 안전한 자리로 돌아온다. 체력이 0이면 실패다."));
body.push(h2("주요 조작 방법"));
body.push(table([2400, 7238], [
  ["입력", "동작"],
  ["A / D (← / →)", "좌우 이동. 갈림길에서는 구간 끝에 닿는 순간 붙어 있는 쪽 길로 들어간다(가운데면 바위에 부딪힌다)."],
  ["마우스 이동 · 좌클릭", "커서 둘레의 조준 원 안에 든 동물을 강조하고, 클릭하면 그 동물로 점프한다."],
  ["Space", "탄 동물의 능력(가젤 도약, 들소 돌진, 코끼리 물 뿌리기, 하마 가속). 다른 동물로 갈아타면 바로 다시 쓸 수 있다."],
  ["Q / E", "묘기(덤블링 / 춤). 기록 모드에서 점수를 받고, 하는 동안에는 조작할 수 없다."],
  ["P 또는 Esc", "일시정지 메뉴(계속, 다시, 스테이지, 소리)."],
  ["M / R / - · =", "미니맵 켜고 끄기 / 다시 시작 / 소리 작게·크게."],
  ["방향키 · Enter · 마우스 클릭", "메뉴 이동과 선택(타이틀, 스테이지 선택, 결과 화면)."],
]));

// ── 2 ──
body.push(h1("2. 최종 구현 결과"));
body.push(h2("완성한 기능과 미완성 기능"));
body.push(table([1500, 5700, 2438], [
  ["구분", "기능", "상태"],
  ["핵심", "쿼터뷰 추적 카메라, 마우스 피킹과 점프·탑승, 동물 4종의 능력과 장애물 4종, AABB 충돌, 체력·복귀·성공/실패 전환", "완성"],
  ["핵심", "상자를 쌓은 계층 모델(원숭이, 토끼, 동물 4종, 아기 9종)과 달리기·점프·능력·울음·춤 동작", "완성"],
  ["핵심", "Phong 조명(움직이는 해·달, 불빛 보조 광원 4개), 바닥·절벽·모델 텍스처, 반투명 효과(물, 그림자, 빛기둥, 경고 띠)", "완성"],
  ["핵심", "타이틀, 스테이지 선택, 인트로, HUD, 미니맵(뷰포트 분할), 일시정지, 결과 화면, 훈련장(튜토리얼), 저장", "완성"],
  ["확장", "갈림길 3번에서 실제로 꺾이는 길, 쉬운 길·험한 길과 표지판, 아기 동물 9종 구조와 토끼 해금", "완성"],
  ["확장", "기록 모드(시드로 만든 끝없는 길, 점수), 묘기, 마주 달려오는 동물, 시간이 지날수록 빨라지는 속도", "완성"],
  ["확장", "효과음 50여 개와 배경 음악(여러 소리를 겹쳐 내는 섞개), 소리 크기 조절", "완성"],
  ["선택", "OBJ 모델 불러오기", "미적용(상자 모델로 통일)"],
  ["검증", "다른 Windows PC에서의 실행 확인, 사람 손으로 전 스테이지 험한 길 완주", "미완료"],
]));
body.push(gap());
body.push(h2("제안서와 달라진 점과 이유"));
body.push(table([2000, 2500, 2600, 2538], [
  ["항목", "제안서", "최종", "이유"],
  ["규모", "스테이지 1개, 동물 2종, 장애물 2종", "스테이지 3개 + 훈련장 + 기록 모드, 동물 4종, 장애물 4종, 통나무, 마주 오는 동물", "핵심 플레이가 11월 중순에 완성돼 남은 기간에 범위를 넓혔다. 코끼리-불길, 하마-강 조합을 더했다."],
  ["길의 모양", "곧은 협곡", "갈림길 3번에서 좌우로 꺾이는 길, 쉬운 길과 험한 길", "양옆 절벽이 단조롭고 선택의 재미가 없다는 플레이 후 판단. 규칙은 곧은 길 그대로 두고 그릴 때만 구간 행렬로 꺾는다."],
  ["목표", "출구 도달", "출구 도달 + 아기 동물 9종 구조(토끼 해금)", "처음에는 별 3개(클리어·체력·시간)였으나, 험한 길을 고를 이유가 필요해 구조로 바꿨다."],
  ["조명", "방향광", "먼 점광원(실습 26의 lightPos 방식) + 불빛 보조 광원", "수업 실습의 Phong 셰이더 식을 그대로 쓰기 위해 방향광을 300m 떨어진 점광원으로 바꿨다."],
  ["코드 구조", "(명시 없음)", "클래스·네임스페이스 없이 구조체 + 전역 함수, 셰이더 한 쌍", "수업 강의자료와 실습 14~31의 방식에 맞춰 12월 4일에 전체를 다시 정렬했다."],
  ["추가 연출", "OBJ 모델 또는 반투명 먼지(선택)", "블록 효과(불·연기·먼지·물), 그림자, 텍스처, 효과음·음악. OBJ는 쓰지 않음", "상자 양식으로 화면을 통일하는 편이 낫다고 판단했다."],
  ["AI 활용 방식", "개념 확인, 코드 검토, 오류 원인 탐색에 쓰고 구현은 팀이 직접", "AI 에이전트(Claude, Codex, Gemini)가 구현의 대부분을 작성하고, 팀원은 기획 결정·직접 플레이·검증 기준 설정·결과 판단을 맡음", "범위를 크게 넓히면서 구현량이 늘었다. 대신 자동 검증(자체 검증 137개 등)과 화면 확인을 병합 조건으로 두었다. 자세한 내용은 5~7장."],
  ["일정", "12/2 기능 확정", "12/5 기능 확정", "12/4~5에 3차·4차 확장을 넣었다."],
]));

// ── 3 ──
body.push(h1("3. 실행 화면"));
shots(["01_title.png", "02_select.png"], ["타이틀(구한 아기는 춤추고 못 구한 아기는 운다)", "스테이지 선택(아기 얼굴, 캐릭터 판)"]).forEach(x => body.push(x));
shots(["03_play.png", "04_fork.png"], ["플레이(HUD, 미니맵, 조준 원)", "갈림길(벽면의 위험·안전 표지판)"]).forEach(x => body.push(x));
shots(["05_hard.png", "06_rescue.png"], ["험한 길(마주 오는 들소와 경고)", "아기 구조와 등 위의 마름모 배치"]).forEach(x => body.push(x));
shots(["07_night.png", "08_river.png"], ["스테이지 2 잿빛 숲(밤, 불빛 광원)", "스테이지 3 새벽 강기슭(하마와 강)"]).forEach(x => body.push(x));
shots(["09_result.png", "10_record.png"], ["결과 화면(구한 아기의 얼굴)", "기록 모드(점수, 묘기)"]).forEach(x => body.push(x));

// ── 4 ──
body.push(h1("4. 그래픽스 기술 적용"));
body.push(p("실제로 사용한 기술만 적었다. 코드 위치는 파일:함수이고, 기능별 강의자료 쪽 번호와 실습 번호는 저장소의 docs/COURSE_MAP.md에 있다."));
body.push(table([1500, 1900, 3838, 2400], [
  ["기술", "적용한 게임 기능", "구현 원리 및 코드 위치", "실행 결과 / 검증"],
  ["모델링 변환 · 계층 변환", "동물·원숭이·아기 모델, 달리기 다리, 묘기",
   "DrawCube(parent, position, size, color)에 부모 행렬을 넘겨 몸통 → 다리 순으로 T·R·S를 곱한다. 다리는 어깨 축으로 T(p)·R·T(-p).\nsrc/model/Models.cpp: DrawLeg, DrawMonkey / Babies.cpp: DrawBaby",
   "다리가 몸통을 따라 움직이고, 덤블링은 등 위에서 한 바퀴 돈다. --showcase 전시 장면으로 확인."],
  ["축 기준 회전(구간 행렬)", "갈림길에서 꺾이는 길",
   "규칙은 곧은 길(달린 거리 z)만 다루고, 그릴 때 구간마다 갈림길 자리를 축으로 ±90° 회전을 누적한 행렬을 모든 모델 행렬 앞에 곱한다.\nsrc/model/Track.cpp: LegMatrix / src/render/Renderer.cpp: SetWorldBase",
   "길·절벽·동물·효과가 함께 꺾인다. --tracktest가 행렬과 카메라 2만 프레임을 검사."],
  ["뷰 변환 · 원근 투영", "쿼터뷰 추적 카메라, 꺾을 때 도는 카메라",
   "glm::lookAt(eye, target, up)과 glm::perspective. 추적점을 지수 보간으로 따라가고 진행 방향각을 보간한다.\nsrc/logic/Camera.cpp: FollowCamera",
   "탄 동물과 다음 장애물이 한 화면에 들어온다. 창 크기를 바꿔도 비율이 유지된다."],
  ["역투영 · 레이 교차(피킹)", "마우스로 동물 고르기, 조준 원",
   "화면 좌표 → NDC → inverse(projection × view)로 레이를 만들고, 동물의 그리기 행렬의 역행렬로 레이를 옮겨 AABB(슬랩)와 교차. 빗나가면 화면에 투영한 등 가운데가 조준 원 안인 것을 고른다.\nsrc/logic/Picking.cpp: ScreenRay, PickAnimalAt",
   "꺾인 구간과 여러 창 크기에서 강조와 클릭 대상이 일치(자체 검증 항목)."],
  ["Phong 조명 · 법선 변환", "움직이는 해·달, 스테이지별 낮·밤·새벽",
   "(ambient + diffuse + specular) × objectColor. 법선은 mat3(transpose(inverse(model))). 광원은 추적점에서 300m 떨어진 점광원으로 진행도에 따라 호를 그린다.\nshaders/fragment.glsl / src/model/Sky.cpp: StageLight",
   "진행할수록 빛의 색과 방향이 바뀐다. 거울 반사 세기를 낮춰 바닥의 밝은 얼룩을 없앴다."],
  ["여러 광원(점광원 감쇠)", "불타는 통나무·나무·불길의 불빛",
   "가까운 불 4개를 골라 산란 반사 × 감쇠 1/(1 + 0.22d + 0.20d²)를 더한다(uniform 배열).\nshaders/fragment.glsl / src/model/Sky.cpp: ChooseFireLights",
   "밤 스테이지에서 불 가까이의 동물과 바닥이 붉게 밝아진다."],
  ["텍스처 매핑", "바닥 3종, 절벽·동물·바위·통나무, UI 그림, 글자",
   "stb_image로 읽어 glTexImage2D. 바닥은 월드 좌표를 UV로 써서 GL_REPEAT로 반복, 상자는 월드 크기에 비례한 UV(texScale).\nsrc/render/Texture.cpp: LoadTexture / Renderer.cpp: BuildFloor, DrawTexturedCube",
   "상자 크기가 달라도 무늬가 늘어나지 않는다."],
  ["알파 블렌딩(반투명)", "물, 그림자, 출구 빛기둥, 경고 띠, 말풍선",
   "불투명을 모두 그린 뒤 반투명을 카메라에서 먼 것부터 정렬해 glDepthMask(GL_FALSE)로 그린다.\nsrc/render/Renderer.cpp: DrawTransparentObjects",
   "겹친 반투명이 뒤에서 앞으로 올바르게 섞인다."],
  ["뷰포트 분할 · 직교 투영", "미니맵, HUD와 메뉴",
   "glViewport로 화면 한쪽에 위에서 내려다본 장면을 한 번 더 그린다. UI는 glm::ortho로 픽셀 좌표에 그린다.\nsrc/ui/WorldGuides.cpp / Renderer.cpp: BeginViewport, BeginUi",
   "미니맵이 진행 방향을 위로 하고 꺾을 때 함께 돈다."],
  ["AABB 충돌 · 애니메이션 타이밍", "장애물·통나무·마주 오는 동물과의 충돌, 고정 간격 갱신",
   "x·z 범위가 겹치는지로 충돌을 판정하고, 프레임 시간을 1/120초 단위로 나눠 갱신한다.\nsrc/logic/Simulation.cpp: StepSimulation, OverlapXZ",
   "프레임률이 달라도 결과가 같다(1/120과 1/20 일치 검증)."],
]));
body.push(gap());
body.push(h2("핵심 그래픽스 개념 설명: 임의의 점을 축으로 한 회전으로 길을 꺾기"));
body.push(p("원점이 아닌 점 p를 지나는 축으로 물체를 돌리려면, p를 원점으로 옮기고(T(-p)) 회전한 뒤(R) 다시 제자리로 옮긴다(T(p)). " +
            "행렬은 오른쪽부터 적용되므로 M = T(p) · R · T(-p)가 된다. 수업에서 문을 경첩 축으로 여는 예제와 같은 원리다."));
body.push(p("이 게임의 규칙(충돌, 점프, 배치)은 모두 '달린 거리 z와 좌우 x'로 된 곧은 길 위에서 계산한다. 길이 꺾여 보이는 것은 그리기 단계뿐이다. " +
            "구간 k의 시작점(갈림길 자리)을 p_k, 꺾은 방향을 turn_k(왼쪽 -1, 오른쪽 +1)라 하면 구간 k의 행렬은 다음과 같이 앞 구간의 행렬에 누적한다."));
body.push(p([text("L_0 = I,   L_k = L_(k-1) · T(p_k) · R_y(-90° × turn_k) · T(-p_k)", { bold: true })], { alignment: AlignmentType.CENTER }));
body.push(p("물체의 모델 행렬 앞에 그 물체가 속한 구간의 L_k를 곱하면(model = L_k · T · R · S), 곧은 좌표로 놓은 절벽·동물·효과가 한꺼번에 꺾인 자리에 그려진다. " +
            "규칙 코드는 한 줄도 바꾸지 않아도 되므로, 곧은 길에서 검증한 충돌과 배치가 그대로 유효하다."));
body.push(p("반대로 마우스 피킹은 화면에서 만든 레이가 월드(꺾인) 좌표에 있으므로, 동물마다 그리기 행렬의 역행렬을 레이의 시작점과 방향에 곱해 곧은 좌표로 되돌린 뒤 " +
            "기존의 AABB 교차 검사를 그대로 쓴다. 같은 변환을 한쪽은 정방향으로, 한쪽은 역방향으로 쓰는 셈이다. 구현은 src/model/Track.cpp의 LegMatrix와 src/logic/Picking.cpp의 PickAnimalAt에 있다."));

// ── 5 ──
body.push(h1("5. AI 활용 내역"));
body.push(p("사용한 도구는 Claude(Claude Code, 기획 정리·구현·병합 검증), Codex(규칙 구현과 코드 리뷰), Gemini(Antigravity, 모델·절벽·문구 검토), ElevenLabs(효과음·음악 생성)이다. " +
            "작업 기록은 docs/PROGRESS.md, 사례의 근거는 docs/AI_LOG.md에 있다."));
body.push(table([520, 2300, 2100, 2418, 2300], [
  ["사례", "작업 / AI 요청 요약", "AI 결과", "본인의 검토 · 수정", "검증 방법 및 결과"],
  ["1", "기존 코드를 수업 실습 방식(구조체 + 전역 함수, 셰이더 한 쌍, 점광원 Phong)으로 다시 정렬",
   "셰이더를 실습 26의 식으로 바꾸고 방향광을 먼 점광원으로 구현",
   "정렬 전후 화면을 비교해 그림자 쪽이 붉어진 것을 확인. 셰이더 식은 수업과 같게 두고 계수(주변광 0.33 등)만 조정하기로 결정",
   "기준 화면 4장과 비교, 빌드 경고 0, 자체 검증 통과"],
  ["2", "스테이지를 갈림길이 있는 긴 맵으로 넓히면서 '항상 클리어 가능한 배치'를 자동으로 검사",
   "규칙을 OpenGL과 분리해 창 없이 도는 자체 검증(--selftest)과 사람과 같은 입력만 쓰는 봇을 작성",
   "봇이 내부 상태를 고치지 못하게 제한. 험한 길은 '봇이 피해 없이 지날 수 있을 것'을 기준으로 정함",
   "검증 항목 21 → 137개. 모든 경로 무피해 완주"],
  ["3", "화면 문구 전체를 다른 AI(Gemini)에게 규칙 코드와 대조해 검토 요청",
   "용어 혼용과 사실 오류 지적. 예: 실패 문구 '노란 원 안에 있는 애한테 뛰었어야지'가 실제 규칙과 맞지 않음",
   "지적을 받아 '더 가까운 애한테 뛰었어야지'로 수정. 하마 설명 추가 등 일부 제안은 채택하지 않음",
   "수정한 화면을 두 창 크기로 다시 찍어 확인"],
  ["4", "'원숭이 주변만 밝다'는 문제의 원인 찾기",
   "셰이더 사본에서 거울 반사와 불빛을 각각 끄고 같은 장면을 찍어 비교",
   "원인이 해의 거울 반사임을 확인하고 세기를 0.18로 낮추기로 결정",
   "화면 가운데 밝기 123 → 98, 가장자리 85 유지"],
  ["5", "효과음과 음악 제작(ElevenLabs)",
   "소리마다 영어 한 문장으로 요청해 효과음 50여 개 생성. 음악 API는 무료 요금제에서 거절됨",
   "음악은 효과음 생성의 반복 기능으로 24초 루프를 만드는 것으로 바꿈. 무음 자르기·크기 맞춤은 스크립트로 처리",
   "형식·길이·크기를 스크립트로 검사, 게임의 --soundtest 통과"],
]));

// ── 6 ──
body.push(h1("6. AI 활용에 대한 평가"));
body.push(h2("가장 도움이 된 AI 활용 사례"));
body.push(p("제안서의 완료 기준을 자동 검증으로 옮기게 한 것(사례 2)이 가장 유용했다. 제안서 3장의 '예상 문제와 검증 방법'에 적었던 항목들, 곧 착지 성공과 실패, 능력의 적중과 오사용, 피해 1회 적용, " +
            "재시작 시 상태 초기화, 창 크기를 바꿔도 조준한 동물과 강조가 일치하는지를 창 없이 도는 검사 항목으로 만들었다. 규칙을 화면과 분리해 1/120초 간격으로 돌리고, " +
            "사람과 같은 입력만 쓰는 봇이 모든 경로를 완주하는지도 함께 본다."));
body.push(p("이 검사가 있었기 때문에 제안서의 범위(스테이지 1개, 동물 2종)를 넘어 갈림길이나 험한 길처럼 배치를 크게 바꾸는 작업을 할 때마다 '제안서에서 약속한 규칙이 여전히 지켜지는가'를 몇 초 만에 확인할 수 있었다. " +
            "AI가 쓴 코드를 받아들일지의 근거가 사람의 눈이 아니라 반복 가능한 검사가 되었다."));
body.push(h2("AI 답변의 한계 또는 잘못된 결과"));
body.push(bullet("처음 만든 UI는 그림자와 색 상자가 많아 'AI가 만든 느낌'이 강했다. 나무 표지판 양식으로 방향을 다시 정해 전부 다시 만들었다."));
body.push(bullet("자동 플레이는 통과했지만 사람이 누를 때만 생기는 버그가 있었다(점프·능력 소리가 나지 않음). 봇은 갱신 함수 안에서 입력을 넣어 그 경로를 지나지 않았기 때문이다."));
body.push(bullet("AI가 '보인다'고 보고한 것이 실제 플레이 화면에서는 보이지 않았다. 아기 동물이 너무 작았고, 표지판은 카메라 각도 때문에 가까이 가야 보였다. 직접 플레이로 찾았다."));
body.push(bullet("AI가 쓴 실패 문구가 실제 규칙과 달랐고, 가젤 아기의 얼굴 그림이 고양이처럼 그려지기도 했다."));
body.push(bullet("이미지 생성은 서버 오류로 바닥 3종만 만들어졌고, 음악 생성은 요금제 제한으로 쓸 수 없었다. 대체 방법을 정해야 했다."));
body.push(bullet("소리는 AI가 길이와 형식만 확인할 수 있고 들어 볼 수 없다. 어색한지 판단은 사람이 해야 한다."));
body.push(h2("AI를 사용하지 않고 직접 수행한 작업"));
body.push(p("코드의 작성은 제안서에서 계획한 것보다 AI에 많이 맡겼다(2장의 '제안서와 달라진 점'). 그 대신 아래의 일은 팀이 직접 했다."));
body.push(table([2300, 7338], [
  ["구분", "직접 한 일과 그때 내린 결정"],
  ["게임의 구상과 제안서", "동물의 등을 건너뛰며 장애물에 맞는 동물로 갈아탄다는 핵심 규칙, 조작(A/D 조향, 마우스 조준과 클릭 점프, Space 능력), 체력 3과 복귀 규칙, 쿼터뷰 화면 구성, 기능별 완료 기준과 검증 방법을 제안서로 정했다."],
  ["제안서 기능의 사양 결정", "제안서 3장에서 '본인 결정 사항'으로 둔 값과 규칙을 정했다. 동물과 장애물의 조합(코끼리-불길, 하마-강을 더함), 갈림길에서 길을 고르는 방법(구간 끝에 닿는 순간의 좌우 위치), 능력이 다른 동물로 갈아타면 초기화되는 규칙, 스테이지 2를 밤으로 하는 조명 구성."],
  ["수업 방식에 맞추는 기준", "코드를 강의자료와 실습 14~31의 방식(구조체와 전역 함수, 셰이더 한 쌍, 실습 26의 Phong 식)으로 쓰게 하고, 수업 범위를 벗어나는 구현은 동작 원리를 문서(docs/IMPLEMENTATION_NOTES.md)로 남기게 하는 기준을 정했다."],
  ["직접 플레이와 문제 발견", "빌드를 직접 플레이해 자동 검증이 잡지 못한 문제를 찾았다: 양옆 협곡이 단조로움, 글자와 나무 판이 어긋남, 길을 꺾을 때 블록이 잠깐 남음, 원숭이 주변만 유난히 밝음, 구한 아기가 등 밖에서 공중에 뜸, 표지판이 잘 보이지 않음."],
  ["화면과 연출의 방향", "UI를 나무 표지판 양식으로, 안내 문구를 토끼가 원숭이에게 말하는 말투로, 별 대신 우는 아기 동물을 구하는 목표로, 표지판은 들소 위험 표지가 걸린 쪽이 험한 길이라는 뜻으로 정했다."],
  ["채택 판단과 검증 기준", "AI의 결과를 받아들이는 조건을 빌드 경고 0, 자체 검증 통과, 실제 화면 확인으로 정하고, 조건을 채우지 못한 결과는 다시 만들게 했다. 제안 가운데 받아들이지 않은 것도 있다(예: 문구 검토에서 나온 일부 제안)."],
]));
body.push(gap());
body.push(h2("AI를 활용하며 배운 점"));
body.push(bullet("무엇을 만들지와 어떻게 확인할지를 먼저 정해야 AI의 결과를 판단할 수 있다. 제안서에 완료 기준과 검증 방법을 적어 둔 것이 그대로 판단의 기준이 되었다."));
body.push(bullet("자동 검증이 통과해도 직접 플레이하지 않으면 드러나지 않는 문제가 있다. 보기에 어색한 것, 들리지 않는 소리, 읽히지 않는 표지판은 사람이 해 봐야 알 수 있었다."));
body.push(bullet("AI가 쓴 코드도 결국 우리가 설명할 수 있어야 한다. 수업에서 배운 방식으로 쓰게 하고 수업 대조표(docs/COURSE_MAP.md)를 남기게 한 것이 코드를 읽고 이해하는 데 도움이 되었다."));
body.push(bullet("요청이 모호하면 결과도 어긋난다. '블록이 남는다'처럼 본 현상만 말했을 때보다, 언제 어느 쪽에서 무엇이 보였는지를 말했을 때 원인을 빨리 찾았다."));

// ── 7 ──
body.push(h1("7. 개인별 역할 및 기여"));
body.push(p("역할은 제안서의 '팀 구성과 역할'과 '기능별 구현 계획과 개인별 역할'의 분담을 그대로 따랐다. 각자 맡은 기능의 값과 규칙을 정하고, 제안서에 적은 검증 방법으로 결과를 확인했다."));
body.push(table([1100, 2300, 3438, 2800], [
  ["팀원 이름", "담당 기능", "직접 수행한 작업", "설명 가능한 핵심 코드 / 기술"],
  ["김동형\n(게임 로직과 입력)",
   "카메라와 키보드·마우스 입력\n\n점프·탑승·능력·충돌\n\n상태 전환과 Windows Release 빌드",
   "카메라의 사선 위치, 점프 사거리와 능력의 재사용 대기시간을 정했다.\n" +
   "체력 3, 피해 1회, 가까운 안전 구간으로 복귀하는 규칙과 갈림길에서 길을 고르는 방법을 정했다.\n" +
   "착지 성공·실패, 능력 적중·오사용, 재시작 때 상태 초기화를 플레이로 확인했다.\n" +
   "Release 빌드와 저장소 통합을 맡았다.",
   "키보드 입력: glfwGetKey로 A/D를 읽어 좌우 이동 값으로 바꾼다 (Game.cpp: InputProcess)\n" +
   "AABB 충돌: 중심 거리가 반크기의 합 이하이면 겹친다 (Simulation.cpp: OverlapXZ)\n" +
   "추적 카메라: glm::lookAt으로 탄 동물을 따라간다 (Camera.cpp: FollowCamera)\n" +
   "상태 전환: enum class GameMode로 타이틀·플레이·결과를 나눈다 (GameState.h)"],
  ["장수현\n(화면과 그래픽스)",
   "동물 모델과 달리기 애니메이션\n\n조명·텍스처·알파 효과\n\n타이틀·HUD·결과 UI와 창 크기별 화면 배치",
   "기본 도형으로 만든 동물의 실루엣과 다리 회전축, 달리기 동작의 빠르기를 정했다.\n" +
   "진행도에 따른 조명 색의 변화와 바닥 텍스처의 반복 크기를 정했다.\n" +
   "타이틀·HUD·결과 화면의 구성을 정했다.\n" +
   "가젤과 들소가 구별되는지, 창 크기를 바꿔도 글자와 버튼이 잘리지 않는지를 화면으로 확인했다.",
   "계층 변환: 몸통 행렬을 부모로 넘겨 다리를 어깨 축에서 sin으로 흔든다 (Models.cpp: DrawLeg)\n" +
   "Phong 조명: 주변광 + 산란 반사 + 거울 반사를 더해 색에 곱한다 (fragment.glsl)\n" +
   "텍스처 반복: 바닥의 UV를 1보다 크게 주고 GL_REPEAT (Renderer.cpp: BuildFloor)\n" +
   "알파 블렌딩: 불투명을 먼저, 반투명을 나중에 그린다 (Renderer.cpp: DrawTransparentObjects)\n" +
   "직교 투영: glm::ortho로 HUD를 픽셀 좌표에 그린다 (Renderer.cpp: BeginUi)"],
  ["공동", "빌드·통합, 범위 조정",
   "로직과 HUD가 함께 쓰는 상태(체력, 탑승, 능력)를 정하고, 제안서의 범위 조정 기준에 따라 핵심 플레이가 완성된 뒤 범위를 넓히기로 결정했다. 직접 플레이하며 고칠 점을 찾았다.",
   "프로젝트 구조: 규칙(src/logic)과 그리기(src/render, src/model)를 나눈 이유"],
]));

// ── 8 ──
body.push(h1("8. 프로젝트 개발 및 소감"));
body.push(table([1700, 7938], [
  ["기간", "개발 내용"],
  ["11/9 ~ 11/12", "제안서 작성과 면담, 저장소와 작업 규칙, 프로젝트 뼈대(수업 실습 틀 기반)"],
  ["11/16", "제안서의 핵심 기능: 점프·탑승, 능력 2종과 장애물 2종, 충돌과 복귀, HUD와 상태 전환, 조명과 바닥 텍스처"],
  ["12/4", "수업 방식으로 전체 정렬, 동물·장애물·스테이지 확장, UI 재디자인, 맵 비주얼, 갈림길과 꺾이는 길, 기록 모드"],
  ["12/4 ~ 12/5", "아기 동물 구조, 험한 길, 묘기, 조준 원, 텍스처, 효과음과 음악, 표지판, 타이틀 장면"],
  ["12/5 ~ 12/6", "빈 곳 보완, 보고서와 발표자료, 제출"],
]));
body.push(gap());
body.push(h2("소감"));
body.push(p("제안서에 적은 기능은 선택 항목인 OBJ 모델을 빼고 모두 구현했다. 쿼터뷰 카메라, 마우스로 대상을 골라 뛰는 점프, 동물의 능력과 충돌, 계층 변환으로 만든 모델과 달리기 동작, " +
            "Phong 조명과 바닥 텍스처, 반투명 HUD와 화면 전환까지 제안서의 완료 기준을 채운 뒤에 범위를 넓혔다."));
body.push(p("가장 기억에 남는 것은 길을 꺾는 방법이다. 규칙은 곧은 길 그대로 두고 그릴 때만 갈림길 자리를 축으로 한 회전 행렬을 누적해 곱하면 된다는 것을 알고 나서, " +
            "수업에서 배운 '옮기고, 돌리고, 다시 옮기는' 변환이 실제 게임의 큰 기능 하나를 통째로 해결할 수 있다는 것을 실감했다. 마우스 피킹이 그 역행렬을 쓴다는 것도 같은 맥락에서 이해할 수 있었다."));
body.push(p("AI를 계획보다 많이 쓰게 되면서, 코드를 직접 치는 시간보다 무엇을 만들지 정하고 결과가 맞는지 확인하는 시간이 길어졌다. 직접 플레이해서 어색한 점을 찾아 말로 정확히 설명하는 일이 생각보다 어려웠고, " +
            "그 과정에서 조명의 거울 반사나 반투명의 그리기 순서 같은 수업 내용을 화면의 현상과 연결해 다시 보게 되었다."));
body.push(p("아쉬운 점은 일정이다. 제안서에서는 12월 2일에 기능을 확정하기로 했지만 12월 5일까지 기능을 넣었고, 그만큼 다른 PC에서의 실행 확인과 사람 손으로 하는 플레이 검증이 부족했다."));

const document = new Document({
  styles: {
    default: {
      document: { run: { font: FONT, size: 20 } },
      heading1: { run: { font: FONT, size: 28, bold: true, color: "5A3A1A" }, paragraph: { spacing: { before: 320, after: 140 }, keepNext: true } },
      heading2: { run: { font: FONT, size: 22, bold: true, color: "333333" }, paragraph: { spacing: { before: 200, after: 90 }, keepNext: true } },
    },
  },
  numbering: { config: [{ reference: "bullets", levels: [{ level: 0, format: LevelFormat.BULLET, text: "•", alignment: AlignmentType.LEFT,
                         style: { paragraph: { indent: { left: 400, hanging: 240 } } } }] }] },
  sections: [{
    properties: { page: { margin: { top: 1134, bottom: 1134, left: 1134, right: 1134 } } },
    footers: { default: new Footer({ children: [new Paragraph({ alignment: AlignmentType.CENTER,
               children: [new TextRun({ children: [PageNumber.CURRENT], font: FONT, size: 16, color: "777777" })] })] }) },
    children: body,
  }],
});

Packer.toBuffer(document).then(buffer => {
  fs.mkdirSync(path.dirname(outFile), { recursive: true });
  fs.writeFileSync(outFile, buffer);
  console.log("저장:", outFile, buffer.length, "바이트");
});
