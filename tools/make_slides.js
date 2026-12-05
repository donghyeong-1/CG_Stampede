// 발표자료(.pptx)를 만든다. 설명과 현장 플레이를 합쳐 5분 기준 7장. 장마다 발표 대본을 슬라이드 노트에 넣는다.
// 쓰는 법: `node tools/make_slides.js <pptxgenjs 모듈이 있는 폴더> <출력 파일>`. 그림은 docs/report/shots와 assets/textures/ui를 쓴다.
const path = require("path");
const fs = require("fs");
const moduleDir = process.argv[2] || ".";
const outFile = process.argv[3] || "docs/report/STAMPEDE_발표자료.pptx";
const pptxgen = require(path.join(path.resolve(moduleDir), "node_modules", "pptxgenjs"));

const SHOTS = path.join("docs", "report", "shots");
const UI = path.join("assets", "textures", "ui");
const FONT = "맑은 고딕";
const DARK = "2B1A12", TERRA = "B85042", EMBER = "F28C28", INK = "2A2420", MUTED = "6B625C", TINT = "F3ECE6", WHITE = "FFFFFF";

const pres = new pptxgen();
pres.layout = "LAYOUT_16x9"; // 10 × 5.625 인치
pres.theme = { headFontFace: FONT, bodyFontFace: FONT };
pres.title = "STAMPEDE 협곡 탈출";
pres.author = "장수현, 김동형";

pres.defineSlideMaster({
  title: "CONTENT", background: { color: WHITE },
  objects: [
    { placeholder: { options: { name: "title", type: "title", x: 0.5, y: 0.3, w: 9.0, h: 0.75, fontFace: FONT, fontSize: 30, bold: true,
                                color: DARK, align: "left", valign: "middle", margin: 0 }, text: "" } },
  ],
  slideNumber: { x: 9.1, y: 5.2, w: 0.5, h: 0.3, fontFace: FONT, fontSize: 10, color: MUTED, align: "right" },
});
pres.defineSlideMaster({ title: "DARK", background: { color: DARK } });

function shot(slide, file, x, y, w, alt) {
  const full = path.join(SHOTS, file);
  if (!fs.existsSync(full)) { return; }
  slide.addImage({ path: full, x, y, w, h: w * 9 / 16, altText: alt, rounding: false, objectName: "shot " + file });
}
function body(slide, items, x, y, w, h, size) {
  slide.addText(items.map((item, index) => ({ text: item, options: { bullet: true, breakLine: index < items.length - 1 } })),
                { x, y, w, h, fontFace: FONT, fontSize: size || 15, color: INK, valign: "top", paraSpaceAfter: 8, isTextBox: true, margin: 0 });
}
function caption(slide, value, x, y, w) {
  slide.addText(value, { x, y, w, h: 0.3, fontFace: FONT, fontSize: 11, color: MUTED, isTextBox: true, margin: 0 });
}

// 1. 표지
{
  const s = pres.addSlide({ masterName: "DARK" });
  // 그림은 칸의 비율(5.7 : 5.625)에 맞게 미리 잘라 둔 것을 쓴다(tools/make_report_images.py). 늘이지 않는다.
  const full = path.join(SHOTS, "cover_title.png");
  if (fs.existsSync(full)) { s.addImage({ path: full, x: 4.3, y: 0, w: 5.7, h: 5.625, altText: "게임 타이틀 화면" }); }
  s.addText("STAMPEDE", { x: 0.5, y: 1.35, w: 3.7, h: 0.9, fontFace: FONT, fontSize: 40, bold: true, color: EMBER, isTextBox: true, margin: 0 });
  s.addText("협곡 탈출", { x: 0.5, y: 2.2, w: 3.7, h: 0.6, fontFace: FONT, fontSize: 26, bold: true, color: WHITE, isTextBox: true, margin: 0 });
  s.addText("2026-2 컴퓨터그래픽스 최종 프로젝트", { x: 0.5, y: 3.15, w: 3.7, h: 0.35, fontFace: FONT, fontSize: 13, color: "E8D9CC", isTextBox: true, margin: 0 });
  s.addText("2023180031 장수현 (01반)\n2023184005 김동형 (03반)", { x: 0.5, y: 3.6, w: 3.7, h: 0.7, fontFace: FONT, fontSize: 13, color: "E8D9CC", isTextBox: true, margin: 0 });
  s.addNotes("0:00~0:10 | 안녕하세요. 컴퓨터그래픽스 최종 프로젝트 STAMPEDE 협곡 탈출을 소개하겠습니다.");
}

// 2. 스토리와 게임 소개
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("산불을 피해 협곡을 탈출합니다", { placeholder: "title" });
  shot(s, "03_play.png", 0.5, 1.3, 5.0, "플레이 화면: 들소를 탄 원숭이와 HUD, 미니맵");
  caption(s, "달리는 동물 사이에서 다음 탑승 대상을 고르는 장면", 0.5, 4.2, 5.0);
  body(s, [
    "산불에 놀란 동물 떼가 협곡으로 달려갑니다",
    "새끼 원숭이는 달리는 동물의 등을 건너뛰며 출구를 찾습니다",
    "플레이어가 탈 동물을 고르고 능력을 쓰는 3D 점프 액션 게임입니다",
  ], 5.9, 1.3, 3.6, 3.4, 15);
  s.addNotes("0:10~0:30 | 산불에 놀란 동물 떼가 협곡으로 달립니다. 플레이어는 새끼 원숭이가 되어 동물의 등을 건너뛰며 출구를 찾습니다. 진행 방향은 자동이고, 어떤 동물을 타고 언제 능력을 쓸지 결정하는 게임입니다.");
}

// 3. 진행 방식
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("갈아타고, 장애물을 넘고, 출구로 향합니다", { placeholder: "title" });
  shot(s, "04_fork.png", 0.5, 1.3, 4.4, "갈림길 벽면의 위험 표지판과 안전 표지판");
  shot(s, "05_hard.png", 5.1, 1.3, 4.4, "험한 길에서 마주 달려오는 들소와 경고");
  caption(s, "갈림길 벽의 표지판: 들소 표지 쪽이 험한 길", 0.5, 3.83, 4.4);
  caption(s, "험한 길: 마주 달려오는 들소와 통나무", 5.1, 3.83, 4.4);
  body(s, [
    "다음 장애물에 맞는 동물로 갈아타고 능력을 써서 길을 엽니다",
    "체력을 잃으면 안전 지점에서 다시 출발합니다. 체력 0은 실패, 출구 도달은 성공입니다",
    "험한 길에서 아기 동물을 구할 수 있습니다. 9마리를 모두 구하면 토끼가 열립니다",
  ], 0.5, 4.12, 9.0, 1.07, 13);
  s.addNotes("0:30~0:55 | 다음 장애물에 맞는 동물로 갈아타 능력을 쓰고 출구로 향합니다. 충돌하면 체력이 한 칸 줄고, 체력이 남으면 안전 지점에서 다시 시작합니다. 갈림길의 험한 길은 피할 것이 많지만 아기 동물을 구할 수 있습니다. 9마리를 모두 구하면 토끼가 열립니다.");
}

// 4. 스테이지와 구성 규모
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("스테이지 3개와 동물·장애물 4종씩", { placeholder: "title" });
  const stats = [["3", "본 스테이지"], ["4", "탑승 동물 종류"], ["4", "주요 장애물 종류"]];
  stats.forEach((stat, index) => {
    const x = 0.5 + index * 3.07;
    s.addText(stat[0], { x, y: 1.25, w: 2.87, h: 0.95, fontFace: FONT, fontSize: 44, bold: true, color: TERRA, isTextBox: true, margin: 0 });
    s.addText(stat[1], { x, y: 2.2, w: 2.87, h: 0.45, fontFace: FONT, fontSize: 13, color: MUTED, valign: "top", isTextBox: true, margin: 0 });
  });
  body(s, [
    "불타는 협곡(낮), 잿빛 숲(밤), 새벽 강기슭",
    "훈련장에서 조작을 익히고, 기록 모드에서는 쓰러질 때까지 점수를 쌓습니다",
    "주요 장애물 외에도 통나무와 마주 오는 동물을 피해야 합니다",
  ], 0.5, 2.85, 9.0, 2.3, 14);
  s.addNotes("0:55~1:10 | 본 스테이지는 불타는 협곡, 잿빛 숲, 새벽 강기슭 세 곳입니다. 탈 수 있는 동물과 주요 장애물은 네 종류씩입니다. 별도로 훈련장과 점수를 쌓는 기록 모드가 있습니다.");
}

// 5. 동물과 주요 장애물
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("장애물마다 맞는 동물이 있습니다", { placeholder: "title" });
  const pairs = [
    ["animal_gazelle.png", "icon_crack.png", "가젤", "균열을 도약으로 넘습니다"],
    ["animal_bison.png", "icon_rock.png", "들소", "바위를 돌진으로 부숩니다"],
    ["animal_elephant.png", "icon_fire.png", "코끼리", "불길에 물을 뿌려 끕니다"],
    ["animal_hippo.png", "icon_river.png", "하마", "강을 헤엄쳐 건넙니다"],
  ];
  pairs.forEach((pair, index) => {
    const x = 0.5 + index * 2.3;
    s.addShape(pres.shapes.ROUNDED_RECTANGLE, { x, y: 1.35, w: 2.1, h: 2.55, fill: { color: TINT }, line: { color: TINT }, rectRadius: 0.08, objectName: "card " + pair[2] });
    if (fs.existsSync(path.join(UI, pair[0]))) { s.addImage({ path: path.join(UI, pair[0]), x: x + 0.2, y: 1.5, w: 0.95, h: 0.95, altText: pair[2] + " 그림" }); }
    if (fs.existsSync(path.join(UI, pair[1]))) { s.addImage({ path: path.join(UI, pair[1]), x: x + 1.15, y: 1.6, w: 0.75, h: 0.75, altText: pair[3] }); }
    s.addText(pair[2], { x: x + 0.2, y: 2.6, w: 1.7, h: 0.4, fontFace: FONT, fontSize: 18, bold: true, color: TERRA, isTextBox: true, margin: 0 });
    s.addText(pair[3], { x: x + 0.2, y: 3.0, w: 1.7, h: 0.7, fontFace: FONT, fontSize: 14, color: INK, valign: "top", isTextBox: true, margin: 0 });
  });
  body(s, [
    "맞지 않는 동물로 장애물에 닿으면 체력을 1 잃습니다",
    "다른 동물로 갈아타면 능력을 바로 다시 쓸 수 있습니다",
  ], 0.5, 4.2, 9.0, 0.9, 15);
  s.addNotes("1:10~1:30 | 가젤은 균열을 뛰어넘고 들소는 바위를 부숩니다. 코끼리는 불길을 물로 끄고, 하마는 강을 건넙니다. 통나무와 마주 오는 동물은 조향으로 피할 수 있습니다.");
}

// 6. 조작
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("조작: 키보드와 마우스", { placeholder: "title" });
  const full = path.join(SHOTS, "keyboard.png");
  if (fs.existsSync(full)) { s.addImage({ path: full, x: 0.5, y: 1.25, w: 9.0, h: 9.0 * 960 / 2200, altText: "조작 키를 색으로 표시한 키보드와 마우스 그림" }); }
  s.addNotes("1:30~1:45 | A와 D로 좌우로 움직이고, 마우스로 동물을 가리킨 뒤 왼쪽 버튼을 누르면 점프합니다. 탑승 동물의 능력은 Space로 씁니다.");
}

// 7. 시연 관전 포인트
{
  const s = pres.addSlide({ masterName: "DARK" });
  const full = path.join(SHOTS, "cover_demo.png");
  if (fs.existsSync(full)) { s.addImage({ path: full, x: 4.3, y: 0, w: 5.7, h: 5.625, altText: "밤 스테이지 플레이 화면" }); }
  s.addText("시연 관전 포인트", { x: 0.5, y: 1.5, w: 3.6, h: 0.9, fontFace: FONT, fontSize: 30, bold: true, color: EMBER, isTextBox: true, margin: 0 });
  s.addText([
    { text: "조준 원 안의 가젤로 갈아타기", options: { bullet: true, breakLine: true } },
    { text: "가젤 도약으로 균열 넘기", options: { bullet: true, breakLine: true } },
    { text: "들소 돌진으로 바위 부수기", options: { bullet: true, breakLine: true } },
    { text: "위험 표지판 쪽에서 아기 동물 구조", options: { bullet: true } },
  ], { x: 0.5, y: 2.55, w: 3.6, h: 1.9, fontFace: FONT, fontSize: 15, color: WHITE, valign: "top", paraSpaceAfter: 8, isTextBox: true, margin: 0 });
  s.addNotes("1:45~2:00 | 지금부터 불타는 협곡을 직접 플레이하겠습니다. 조준 원, 장애물 앞에서 갈아타는 타이밍, 갈림길 표지판을 봐 주세요.\n\n2:00~2:15 | 실행 파일을 열고 스테이지 1을 선택합니다.\n2:15~3:15 | 조준 원 안의 가젤로 갈아탑니다. 균열 앞에서 Space로 도약합니다. 바위 앞에서는 들소로 바꿔 돌진합니다.\n3:15~4:30 | 갈림길 끝에서 들소 위험 표지 쪽으로 들어갑니다. 통나무나 마주 오는 동물을 피하고 아기 동물 옆을 지나 구조합니다. 시간이 남으면 결과 화면을 보여 줍니다.\n4:30~5:00 | 화면 전환·재시도 여유입니다. 시간이 밀리면 구조까지 보여 준 뒤 마칩니다.");
}

fs.mkdirSync(path.dirname(outFile), { recursive: true });
pres.writeFile({ fileName: outFile }).then(name => console.log("저장:", name));
