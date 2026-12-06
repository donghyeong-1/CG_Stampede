// 게임 캡처와 UI 그림으로 발표자료를 재생성한다. 5분 진행 순서는 발표자 노트에 담는다.
// node tools/make_slides.js <node_modules의 상위 폴더> <출력 PPTX>
const fs = require("node:fs/promises");
const path = require("node:path");
const { pathToFileURL } = require("node:url");

const root = path.resolve(__dirname, "..");
const modules = path.join(path.resolve(process.argv[2] || root), "node_modules");
const output = process.argv[3] || path.join(root, "docs/report/STAMPEDE_발표자료.pptx");
const shots = path.join(root, "docs/report/shots");
const reference = path.join(shots, "reference");
const ui = path.join(root, "assets/textures/ui");
const sharp = require(path.join(modules, "sharp"));
const font = "Malgun Gothic";
const color = {
  paper: "#FFF0BA", card: "#FFD36A", title: "#462217", body: "#563322", edge: "#744023",
};
const noLine = { style: "solid", fill: "none", width: 0 };
const imageCache = new Map();

function box(left, top, width, height) {
  return { left, top, width, height };
}

function block(slide, name, position, fill, borderRadius = 0) {
  return slide.shapes.add({ name, geometry: "rect", position, fill, line: noLine, borderRadius });
}

function text(slide, name, copy, position, size, options = {}) {
  const shape = slide.shapes.add({ name, geometry: "textbox", position, fill: "none", line: noLine });
  shape.text = copy;
  shape.text.style = {
    typeface: font, fontSize: size + "pt", color: options.color || color.body,
    bold: options.bold || false, alignment: options.align || "left",
    verticalAlignment: "middle", insets: 0,
  };
  return shape;
}

function putImage(slide, bytes, contentType, alt, position, options = {}) {
  return slide.images.add({ blob: new Uint8Array(bytes), contentType, alt, position, fit: "cover", ...options });
}

async function image(slide, file, alt, position, options) {
  if (!imageCache.has(file)) imageCache.set(file, await fs.readFile(file));
  const contentType = path.extname(file) === ".jpg" ? "image/jpeg" : "image/png";
  return putImage(slide, imageCache.get(file), contentType, alt, position, options);
}

async function pawTexture() {
  const width = 960;
  const pawFile = path.join(ui, "paw.png");
  const paw = await sharp(pawFile).resize(14, 14).rotate(19, { background: "#00000000" })
    .linear([1, 1, 1, 0.09], [0, 0, 0, 0]).png().toBuffer();
  const { width: pawWidth, height: pawHeight } = await sharp(paw).metadata();
  const stamps = [];
  for (let y = 10; y < 540 - pawHeight; y += 30) {
    const indent = (Math.floor(y / 30) % 2) * 18;
    for (let x = 9 + indent; x < width - pawWidth; x += 36) {
      stamps.push({ input: paw, left: x, top: y });
    }
  }
  return sharp({ create: { width, height: 540, channels: 4, background: "#00000000" } })
    .composite(stamps).png().toBuffer();
}

function title(slide, heading, position = box(98, 32, 818, 62), size = 34) {
  text(slide, "제목", heading, position, size, { bold: true, color: color.title });
}

async function body(deck, heading, texture) {
  const slide = deck.slides.add();
  slide.background.fill = color.paper;
  putImage(slide, texture, "image/png", "", box(0, 0, 960, 540));
  await image(slide, path.join(ui, "monkey_guide.png"), "", box(38, 38, 52, 52));
  title(slide, heading);
  return slide;
}

async function framedShot(slide, file, alt, left, top, width, height) {
  block(slide, alt + " 테두리", box(left - 3, top - 3, width + 6, height + 6), color.edge, 10);
  await image(slide, path.join(shots, file), alt, box(left, top, width, height),
    { geometry: "roundRect", borderRadius: 7 });
}

async function referencePage(deck, name, alt, notes) {
  const slide = deck.slides.add();
  await image(slide, path.join(reference, name + ".png"), alt, box(0, 0, 960, 540));
  slide.speakerNotes.text = notes;
  return slide;
}

async function main() {
  const runtime = path.join(modules, "@oai/artifact-tool/dist/artifact_tool.mjs");
  const { Presentation, PresentationFile } = await import(pathToFileURL(runtime).href);
  const deck = Presentation.create({ slideSize: { width: 960, height: 540 } });
  const paperTexture = await pawTexture();

  // 팀 참고 PDF에서 가져온 그림은 원본의 글꼴과 배치를 함께 보존한다.
  await referencePage(deck, "cover", "STAMPEDE 협곡 탈출 표지",
    "0:00~0:10\n안녕하세요. STAMPEDE 협곡 탈출을 소개하겠습니다.");
  await referencePage(deck, "game", "게임 설명. 달리는 동물로 갈아타며 장애물을 넘고 협곡을 탈출합니다.",
    "0:10~0:28\n산불에 놀란 동물들이 협곡으로 달립니다. 원숭이가 된 플레이어는 동물 사이를 건너뛰고, 장애물에 맞는 동물의 능력을 써서 출구까지 갑니다.");
  await referencePage(deck, "animals", "동물 종류. 가젤과 균열, 들소와 바위, 코끼리와 불길, 하마와 강.",
    "0:28~0:49\n탑승 동물과 주요 장애물은 네 종류씩입니다. 가젤은 균열을 넘고, 들소는 바위를 부숩니다. 코끼리는 불길을 끄고, 하마는 강을 건넙니다.");

  const levels = await body(deck, "스테이지 3곳", paperTexture);
  const stages = [
    ["1  불타는 협곡", "stage1_overview.jpg", "균열과 바위", "불타는 협곡의 게임 화면"],
    ["2  잿빛 숲", "07_night.png", "어둠과 불길", "밤 스테이지의 불빛과 연기"],
    ["3  새벽 강기슭", "08_river.png", "하마로 건너는 강", "하마를 타고 강을 건너는 화면"],
  ];
  for (const [index, [heading, file, label, alt]] of stages.entries()) {
    const left = 44 + index * 297;
    block(levels, heading + " 카드", box(left, 131, 278, 262), color.card, 22);
    await framedShot(levels, file, alt, left + 10, 141, 258, 145);
    text(levels, heading, heading, box(left + 15, 298, 247, 43), 21, { bold: true, align: "center" });
    text(levels, label, label, box(left + 15, 343, 247, 31), 16, { align: "center" });
  }
  text(levels, "추가 모드", "훈련장에서 조작을 익히고, 기록 모드에서 점수에 도전합니다.",
    box(45, 434, 872, 48), 17);
  levels.speakerNotes.text = "0:49~1:06\n불타는 협곡에서 시작해 밤의 잿빛 숲을 지나 새벽 강기슭에 도착합니다. 훈련장과 기록 모드도 있습니다.";

  const controls = await body(deck, "플레이 방법", paperTexture);
  await framedShot(controls, "04_fork.png", "갈림길의 표지판과 점선 조준 원", 47, 137, 525, 295);
  const actions = [
    ["A / D", "좌우로 움직이기"],
    ["마우스 · 좌클릭", "조준한 동물로 점프"],
    ["Space", "탑승 동물의 능력 쓰기"],
  ];
  for (const [index, [key, action]] of actions.entries()) {
    const top = 135 + 102 * index;
    block(controls, key + " 조작 카드", box(600, top, 315, 91), color.card, 17);
    text(controls, key, key, box(619, top + 7, 279, 38), 21, { bold: true });
    text(controls, action, action, box(619, top + 45, 279, 34), 17);
  }
  text(controls, "갈아타기 범위", "점선 원은 갈아탈 수 있는 거리입니다.", box(47, 454, 525, 40), 17);
  controls.speakerNotes.text = "1:06~1:20\nA와 D로 좌우로 움직입니다. 점선 원 안의 동물을 클릭하면 갈아타고, 장애물에 접근해서 Space로 능력을 씁니다.";

  await referencePage(deck, "forks", "게임 요소. 갈림길과 험한 길의 통나무, 마주 오는 들소를 보여 줍니다.",
    "1:20~1:34\n스테이지마다 갈림길이 세 번 나옵니다. 들소 표지가 가리키는 험한 길에서는 통나무와 마주 오는 동물을 피해야 합니다.");

  const rescue = await body(deck, "아기 동물 9마리 구조", paperTexture);
  await framedShot(rescue, "rescue_lineup.jpg", "게임에서 구할 수 있는 아기 동물 아홉 마리", 47, 117, 866, 300);
  block(rescue, "아기 동물 구조 조건", box(44, 440, 872, 59), color.card, 17);
  await image(rescue, path.join(ui, "sign_danger.png"), "험한 길의 들소 표지", box(61, 448, 43, 43));
  text(rescue, "험한 길 안내", "험한 길에서 아기 동물을 만납니다.", box(116, 449, 372, 41), 17, { bold: true });
  text(rescue, "캐릭터 해금", "9마리를 모두 구하면 토끼가 열립니다.", box(500, 449, 397, 41), 17,
    { bold: true });
  rescue.speakerNotes.text = "1:34~1:45\n험한 길에서 아기 동물을 구합니다. 스테이지마다 세 마리씩, 모두 아홉 마리를 구하면 토끼로 플레이할 수 있습니다.";

  await referencePage(deck, "demo", "데모 시연. 갈아타기, 갈림길과 아기 동물 구조, 밤 스테이지와 기록 모드.",
    "1:45~2:00\n이제 불타는 협곡을 직접 플레이합니다. 동물에 올라타는 순간과 능력을 쓰는 타이밍, 갈림길 표지판을 봐 주세요.\n\n2:00~2:15  실행 및 스테이지 1 선택\n2:15~3:15  가젤로 갈아타 균열 도약, 들소로 갈아타 바위 돌진\n3:15~4:30  험한 길로 들어가 아기 동물 구조. 밤 스테이지와 기록 모드는 결과 화면에 도달한 뒤 시간이 남을 때만 소개합니다.\n4:30~5:00  화면 전환과 재시도 여유");

  await fs.mkdir(path.dirname(output), { recursive: true });
  await (await PresentationFile.exportPptx(deck)).save(output);
}

main().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
