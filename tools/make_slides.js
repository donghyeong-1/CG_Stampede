// 발표자료(.pptx)를 만든다. 3~5분 발표 + 데모 기준 8장. 장마다 발표 대본을 슬라이드 노트에 넣는다.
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
  const full = path.join(SHOTS, "01_title.png");
  if (fs.existsSync(full)) { s.addImage({ path: full, x: 4.3, y: 0, w: 10.0 * 0.57, h: 5.625, sizing: { type: "cover", w: 5.7, h: 5.625 }, altText: "게임 타이틀 화면" }); }
  s.addText("STAMPEDE", { x: 0.5, y: 1.35, w: 3.7, h: 0.9, fontFace: FONT, fontSize: 40, bold: true, color: EMBER, isTextBox: true, margin: 0 });
  s.addText("협곡 탈출", { x: 0.5, y: 2.2, w: 3.7, h: 0.6, fontFace: FONT, fontSize: 26, bold: true, color: WHITE, isTextBox: true, margin: 0 });
  s.addText("2026-2 컴퓨터그래픽스 최종 프로젝트", { x: 0.5, y: 3.15, w: 3.7, h: 0.35, fontFace: FONT, fontSize: 13, color: "E8D9CC", isTextBox: true, margin: 0 });
  s.addText("2023180031 장수현 (01반)\n2023184005 김동형 (03반)", { x: 0.5, y: 3.6, w: 3.7, h: 0.7, fontFace: FONT, fontSize: 13, color: "E8D9CC", isTextBox: true, margin: 0 });
  s.addNotes("안녕하세요. STAMPEDE 협곡 탈출을 발표하겠습니다. 산불을 피해 협곡으로 몰려든 동물 떼 위에서, 새끼 원숭이가 동물의 등을 건너뛰며 출구로 향하는 3D 쿼터뷰 점프 액션 게임입니다.");
}

// 2. 게임 소개
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("동물 떼 위를 건너뛰어 협곡을 탈출합니다", { placeholder: "title" });
  shot(s, "03_play.png", 0.5, 1.3, 5.0, "플레이 화면: 들소를 탄 원숭이와 HUD, 미니맵");
  caption(s, "플레이 화면: 체력과 능력, 다음 장애물 예고, 미니맵", 0.5, 4.2, 5.0);
  body(s, [
    "동물 떼는 스스로 달립니다. 플레이어는 좌우로 움직이고 마우스로 다른 동물을 골라 옮겨 탑니다",
    "장애물마다 맞는 동물의 능력으로 돌파합니다",
    "스테이지 3개(낮의 협곡, 밤의 숲, 새벽의 강기슭)와 끝없이 달리는 기록 모드",
    "체력은 3이고, 부딪히면 가까운 안전한 자리로 돌아옵니다",
  ], 5.9, 1.3, 3.6, 3.4, 15);
  s.addNotes("동물들은 스스로 달립니다. 플레이어는 A와 D로 좌우를 움직이고, 마우스로 다른 동물을 가리켜 클릭하면 그 동물의 등으로 뛰어 옮겨 탑니다. 앞에 나타나는 장애물에 맞는 동물로 미리 갈아타는 것이 핵심입니다. 스테이지는 세 개이고, 쓰러질 때까지 달리는 기록 모드가 있습니다.");
}

// 3. 동물과 장애물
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
    "A / D 좌우 이동,  마우스 조준 + 좌클릭 점프,  Space 능력,  Q / E 묘기",
    "다른 동물로 갈아타면 능력을 바로 다시 쓸 수 있습니다",
  ], 0.5, 4.2, 9.0, 0.9, 15);
  s.addNotes("동물은 네 종이고 장애물도 네 종입니다. 가젤은 균열을 뛰어넘고, 들소는 바위를 부수고, 코끼리는 불길을 끄고, 하마는 강을 건넙니다. 맞지 않는 동물로 장애물에 닿으면 체력을 잃습니다. 능력은 Space이고, 다른 동물로 갈아타면 바로 다시 쓸 수 있습니다.");
}

// 4. 갈림길과 구조
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("갈림길: 험한 길로 들어가 아기 동물을 구합니다", { placeholder: "title" });
  shot(s, "04_fork.png", 0.5, 1.3, 4.4, "갈림길 벽면의 위험 표지판과 안전 표지판");
  shot(s, "05_hard.png", 5.1, 1.3, 4.4, "험한 길에서 마주 달려오는 들소와 경고");
  caption(s, "갈림길 벽의 표지판: 들소 표지 쪽이 험한 길", 0.5, 3.83, 4.4);
  caption(s, "험한 길: 마주 달려오는 들소와 통나무", 5.1, 3.83, 4.4);
  body(s, [
    "스테이지마다 갈림길이 3번 나오고, 길이 실제로 좌우로 꺾입니다",
    "험한 길 끝에서 우는 아기 옆을 지나가면 등에 태웁니다. 아홉 마리(9종)를 다 구하면 토끼 캐릭터가 열립니다",
  ], 0.5, 4.25, 9.0, 0.95, 14);
  s.addNotes("스테이지마다 갈림길이 세 번 나옵니다. 갈림길 벽에는 표지판이 걸려 있는데, 들소 위험 표지와 우는 아기 얼굴이 걸린 쪽이 험한 길입니다. 험한 길에는 마주 달려오는 들소와 통나무가 많지만, 그 끝에서 아기 동물을 구할 수 있습니다. 아홉 마리를 모두 구하면 토끼 캐릭터가 열립니다.");
}

// 5. 그래픽스 기술
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("적용한 그래픽스 기술", { placeholder: "title" });
  const items = [
    ["계층 변환", "상자를 쌓은 모델입니다. 부모 행렬에 T·R·S를 곱해 다리와 꼬리를 움직입니다"],
    ["뷰·투영과 피킹", "화면 좌표를 역투영해 레이를 만들고 동물의 AABB와 교차를 검사합니다"],
    ["Phong 조명", "움직이는 해·달에 가까운 불 최대 4개의 점광원을 더합니다"],
    ["텍스처 매핑", "바닥은 월드 좌표를 UV로 써서 반복하고, 절벽·동물은 크기에 비례한 UV를 씁니다"],
    ["알파 블렌딩", "불투명을 먼저 그리고, 반투명은 먼 것부터 깊이 쓰기를 끄고 그립니다"],
    ["뷰포트 분할", "화면 한쪽에 위에서 본 장면을 한 번 더 그려 미니맵으로 씁니다"],
  ];
  items.forEach((item, index) => {
    const x = 0.5 + (index % 3) * 3.07, y = 1.3 + Math.floor(index / 3) * 1.85;
    s.addShape(pres.shapes.ROUNDED_RECTANGLE, { x, y, w: 2.87, h: 1.65, fill: { color: TINT }, line: { color: TINT }, rectRadius: 0.08, objectName: "tech " + item[0] });
    s.addText(item[0], { x: x + 0.2, y: y + 0.15, w: 2.47, h: 0.4, fontFace: FONT, fontSize: 17, bold: true, color: TERRA, isTextBox: true, margin: 0 });
    s.addText(item[1], { x: x + 0.2, y: y + 0.6, w: 2.47, h: 0.95, fontFace: FONT, fontSize: 14, color: INK, valign: "top", isTextBox: true, margin: 0 });
  });
  s.addNotes("수업에서 배운 기술을 게임의 기능에 하나씩 적용했습니다. 모델은 모두 상자를 계층 변환으로 쌓았고, 마우스 피킹은 역투영으로 만든 레이와 경계 상자의 교차로 합니다. 조명은 실습의 퐁 셰이더에 불빛용 점광원 네 개를 더했습니다. 물과 그림자는 알파 블렌딩, 미니맵은 뷰포트 분할입니다.");
}

// 6. 핵심 개념
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("핵심 개념: 축을 옮긴 회전으로 길을 꺾습니다", { placeholder: "title" });
  shot(s, "06_rescue.png", 5.4, 1.3, 4.1, "갈림길을 꺾은 뒤의 화면");
  caption(s, "꺾인 구간에서도 충돌과 피킹이 그대로 동작합니다", 5.4, 3.66, 4.1);
  s.addShape(pres.shapes.ROUNDED_RECTANGLE, { x: 0.5, y: 1.3, w: 4.6, h: 0.95, fill: { color: DARK }, line: { color: DARK }, rectRadius: 0.08, objectName: "formula" });
  s.addText("L(k) = L(k-1) · T(p) · R(±90°) · T(-p)", { x: 0.7, y: 1.3, w: 4.2, h: 0.95, fontFace: FONT, fontSize: 18, bold: true, color: WHITE, valign: "middle", isTextBox: true, margin: 0 });
  body(s, [
    "규칙(충돌·점프·배치)은 곧은 길 위에서만 계산합니다",
    "그릴 때만 갈림길 자리 p를 축으로 한 회전을 누적해 모델 행렬 앞에 곱합니다",
    "피킹은 반대로 레이에 역행렬을 곱해 곧은 좌표로 되돌립니다",
    "규칙 코드를 바꾸지 않아 기존 검증이 그대로 유효합니다",
  ], 0.5, 2.5, 4.6, 2.6, 14);
  s.addNotes("가장 설명드리고 싶은 부분은 꺾이는 길입니다. 게임의 규칙은 모두 곧은 길 위에서 계산합니다. 길이 꺾여 보이는 것은 그리기 단계뿐입니다. 갈림길 자리를 축으로 한 회전, 곧 축으로 옮기고 돌리고 다시 옮기는 행렬을 구간마다 누적해서 모든 모델 행렬 앞에 곱합니다. 마우스 피킹은 반대로 레이에 역행렬을 곱해 곧은 좌표로 되돌립니다. 그래서 충돌과 배치 코드는 한 줄도 바꾸지 않았습니다.");
}

// 7. AI 활용과 검증
{
  const s = pres.addSlide({ masterName: "CONTENT" });
  s.addText("AI 활용: 실습을 바탕으로, 검증은 자동으로", { placeholder: "title" });
  const stats = [["137", "창 없이 도는 자체 검증 항목"], ["3 + 1", "Claude · Codex · Gemini + ElevenLabs"], ["0", "반영 조건: 빌드 경고"]];
  stats.forEach((stat, index) => {
    const x = 0.5 + index * 3.07;
    s.addText(stat[0], { x, y: 1.25, w: 2.87, h: 0.95, fontFace: FONT, fontSize: 48, bold: true, color: TERRA, isTextBox: true, margin: 0 });
    s.addText(stat[1], { x, y: 2.2, w: 2.87, h: 0.5, fontFace: FONT, fontSize: 13, color: MUTED, valign: "top", isTextBox: true, margin: 0 });
  });
  body(s, [
    "실습에서 다룬 부분은 실습 코드를 바탕으로 삼았고, 실습에 없던 부분은 AI의 도움을 크게 받았습니다",
    "AI가 낸 결과는 자체 검증 137개와 봇의 무피해 완주를 통과해야 반영했습니다",
    "자동 검증이 놓친 문제(소리 버그, 너무 작던 아기 동물, 안 보이던 표지판)는 직접 플레이해서 찾았습니다",
  ], 0.5, 3.0, 9.0, 2.1, 16);
  s.addNotes("AI는 클로드, 코덱스, 제미나이와 효과음용 일레븐랩스를 썼습니다. 셰이더, 변환, 조명, 텍스처처럼 실습에서 다룬 부분은 실습 코드를 바탕으로 삼았고, 꺾이는 길이나 소리 섞개처럼 실습에 없던 부분은 AI의 도움을 크게 받았습니다. AI가 낸 결과를 믿을 근거로 자동 검증을 먼저 만들었습니다. 창 없이 규칙을 검사하는 항목이 137개이고, 봇이 모든 경로를 피해 없이 완주해야 반영했습니다. 그래도 자동 검증이 놓친 문제는 직접 플레이해서 찾았습니다.");
}

// 8. 데모
{
  const s = pres.addSlide({ masterName: "DARK" });
  const full = path.join(SHOTS, "07_night.png");
  if (fs.existsSync(full)) { s.addImage({ path: full, x: 4.3, y: 0, w: 5.7, h: 5.625, sizing: { type: "cover", w: 5.7, h: 5.625 }, altText: "밤 스테이지 플레이 화면" }); }
  s.addText("데모", { x: 0.5, y: 1.5, w: 3.6, h: 0.9, fontFace: FONT, fontSize: 40, bold: true, color: EMBER, isTextBox: true, margin: 0 });
  s.addText([
    { text: "스테이지 1: 갈아타기와 능력", options: { bullet: true, breakLine: true } },
    { text: "갈림길에서 험한 길로, 아기 구조", options: { bullet: true, breakLine: true } },
    { text: "스테이지 2: 밤과 불빛", options: { bullet: true, breakLine: true } },
    { text: "기록 모드: 묘기와 점수", options: { bullet: true } },
  ], { x: 0.5, y: 2.55, w: 3.6, h: 1.9, fontFace: FONT, fontSize: 15, color: WHITE, valign: "top", paraSpaceAfter: 8, isTextBox: true, margin: 0 });
  s.addNotes("이제 직접 실행해 보겠습니다. 스테이지 1에서 갈아타기와 능력을 보여 드리고, 갈림길에서 험한 길로 들어가 아기를 구한 뒤, 밤 스테이지의 불빛과 기록 모드의 묘기를 짧게 보여 드리겠습니다. 감사합니다.");
}

fs.mkdirSync(path.dirname(outFile), { recursive: true });
pres.writeFile({ fileName: outFile }).then(name => console.log("저장:", name));
