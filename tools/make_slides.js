// 게임 캡처와 UI 그림으로 발표자료를 재생성한다. 5분 진행 순서는 발표자 노트에 담는다.
// node tools/make_slides.js <node_modules의 상위 폴더> <출력 PPTX>
const fs = require("node:fs/promises");
const path = require("node:path");
const { pathToFileURL } = require("node:url");

const root = path.resolve(__dirname, "..");
const modules = path.join(path.resolve(process.argv[2] || root), "node_modules");
const output = process.argv[3] || path.join(root, "docs/report/STAMPEDE_발표자료.pptx");
const shots = path.join(root, "docs/report/shots");
const ui = path.join(root, "assets/textures/ui");
const sharp = require(path.join(modules, "sharp"));
const font = "Malgun Gothic";
const color = {
  paper: "#FFF0BA", gold: "#FFC845", card: "#FFD36A", cream: "#FFF8D9",
  title: "#462217", body: "#563322", edge: "#744023", rule: "#D39139",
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

async function pawTexture(width) {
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

async function split(deck, file, alt, texture) {
  const slide = deck.slides.add();
  slide.background.fill = color.gold;
  putImage(slide, texture, "image/png", "", box(518, 0, 442, 540));
  await image(slide, path.join(shots, file), alt, box(0, 0, 518, 540));
  return slide;
}

async function main() {
  const runtime = path.join(modules, "@oai/artifact-tool/dist/artifact_tool.mjs");
  const { Presentation, PresentationFile } = await import(pathToFileURL(runtime).href);
  const deck = Presentation.create({ slideSize: { width: 960, height: 540 } });
  const [paperTexture, goldTexture] = await Promise.all([pawTexture(960), pawTexture(442)]);

  // 표지와 시연은 실행 화면이 왼쪽 가장자리를 채우도록 한다.
  const cover = await split(deck, "deck_cover.jpg", "협곡을 달리는 동물 무리", goldTexture);
  text(cover, "과목", "2026-2 컴퓨터그래픽스 최종 프로젝트", box(554, 49, 366, 34), 15,
    { bold: true });
  await image(cover, path.join(ui, "monkey_guide.png"), "게임 속 원숭이", box(821, 108, 86, 86));
  title(cover, "STAMPEDE", box(547, 185, 379, 83), 47);
  text(cover, "부제", "협곡 탈출", box(553, 273, 354, 62), 30, { bold: true, color: color.title });
  block(cover, "표지 구분선", box(553, 399, 354, 2), color.rule);
  text(cover, "발표자", "2023180031  장수현 · 01반\n2023184005  김동형 · 03반",
    box(553, 418, 354, 71), 16);
  cover.speakerNotes.text = "0:00~0:10\n안녕하세요. STAMPEDE 협곡 탈출을 소개하겠습니다.";

  const story = await body(deck, "게임 소개", paperTexture);
  await framedShot(story, "03_play.png", "길을 막은 바위와 달리는 동물", 47, 135, 482, 271);
  block(story, "게임 진행 카드", box(555, 132, 360, 277), color.card, 26);
  text(story, "스토리 제목", "산불이 난 협곡", box(583, 151, 304, 54), 25, { bold: true });
  text(story, "스토리", "새끼 원숭이는 동물에\n올라타 산불을 피합니다.", box(583, 214, 307, 69), 18);
  block(story, "진행 구분선", box(583, 297, 305, 1), color.rule);
  text(story, "게임 목표", "동물을 바꿔 장애물을 넘고\n협곡 출구에 도착합니다.", box(583, 313, 307, 70), 18);
  text(story, "충돌 후 진행", "체력이 남아 있으면 충돌 후 안전 지점에서 다시 달립니다.",
    box(47, 444, 869, 43), 17);
  story.speakerNotes.text = "0:10~0:35\n산불에 놀란 동물들이 협곡으로 달립니다. 원숭이가 된 플레이어는 달리는 동물 사이를 건너뛰고, 장애물에 맞는 동물을 골라 능력을 씁니다. 체력이 남아 있으면 충돌 후 안전 지점에서 다시 달리고, 출구에 닿으면 성공입니다.";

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
  levels.speakerNotes.text = "0:35~0:52\n본 스테이지 세 곳을 화면으로 보여 드리겠습니다. 불타는 협곡에서 시작해 밤의 잿빛 숲을 지나 새벽 강기슭에 도착합니다. 훈련장과 기록 모드도 있습니다.";

  const mounts = await body(deck, "탑승 동물과 주요 장애물", paperTexture);
  const animals = [
    ["가젤", "gazelle_showcase.jpg", "icon_crack.png", "도약으로 균열 넘기"],
    ["들소", "bison_showcase.jpg", "icon_rock.png", "돌진으로 바위 깨기"],
    ["코끼리", "elephant_showcase.jpg", "icon_fire.png", "물을 뿌려 불길 끄기"],
    ["하마", "hippo_showcase.jpg", "icon_river.png", "헤엄쳐 강 건너기"],
  ];
  for (const [index, [name, file, icon, ability]] of animals.entries()) {
    const left = 44 + index * 223;
    block(mounts, name + " 카드", box(left, 125, 203, 317), color.gold, 23);
    text(mounts, name, name, box(left + 12, 137, 179, 40), 22, { bold: true, align: "center" });
    await image(mounts, path.join(shots, file), name + "의 게임 모델", box(left + 20, 184, 163, 163),
      { geometry: "roundRect", borderRadius: 12 });
    await image(mounts, path.join(ui, icon), "", box(left + 79, 350, 45, 45));
    text(mounts, ability, ability, box(left + 7, 397, 189, 36), 15, { bold: true, align: "center" });
  }
  text(mounts, "회피 대상", "통나무와 마주 오는 동물은 좌우로 피합니다.", box(45, 462, 870, 34), 17);
  mounts.speakerNotes.text = "0:52~1:15\n탑승 동물과 주요 장애물은 네 종류씩입니다. 가젤은 균열을 넘고, 들소는 바위를 부숩니다. 코끼리는 불길을 끄고, 하마는 강을 건넙니다. 화면에 보이는 모습은 모두 게임 안의 모델입니다.";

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
  controls.speakerNotes.text = "1:15~1:30\nA와 D로 좌우로 움직입니다. 점선 원 안의 동물을 마우스로 가리키고 클릭하면 뛰어 옮겨 탑니다. 장애물에 접근해서 Space로 현재 타고 있는 동물의 능력을 씁니다.";

  const rescue = await body(deck, "아기 동물 9마리 구조", paperTexture);
  await framedShot(rescue, "rescue_lineup.jpg", "게임에서 구할 수 있는 아기 동물 아홉 마리", 47, 117, 866, 300);
  block(rescue, "아기 동물 구조 조건", box(44, 440, 872, 59), color.card, 17);
  await image(rescue, path.join(ui, "sign_danger.png"), "험한 길의 들소 표지", box(61, 448, 43, 43));
  text(rescue, "험한 길 안내", "험한 길에서 아기 동물을 만납니다.", box(116, 449, 372, 41), 17, { bold: true });
  text(rescue, "캐릭터 해금", "9마리를 모두 구하면 토끼가 열립니다.", box(500, 449, 397, 41), 17,
    { bold: true });
  rescue.speakerNotes.text = "1:30~1:45\n갈림길의 들소 표지는 험한 길을 뜻합니다. 그 길에는 위험이 더 많지만 아기 동물을 구할 수 있습니다. 스테이지마다 세 마리씩, 모두 아홉 마리를 구하면 토끼로 플레이할 수 있습니다.";

  const demo = await split(deck, "deck_demo.jpg", "험한 길에서 아기 동물에게 접근하는 화면", goldTexture);
  title(demo, "1스테이지 시연", box(553, 105, 367, 68), 34);
  text(demo, "시연 스테이지", "불타는 협곡", box(554, 175, 368, 43), 22, { bold: true });
  block(demo, "시연 구분선", box(554, 243, 351, 2), color.rule);
  const highlights = [
    ["icon_crack.png", "가젤로 갈아타 균열 넘기"],
    ["icon_rock.png", "들소로 바꿔 바위 부수기"],
    ["sign_danger.png", "험한 길에서 아기 동물 구조"],
  ];
  for (const [index, [icon, action]] of highlights.entries()) {
    const top = 269 + 59 * index;
    await image(demo, path.join(ui, icon), "", box(552, top, 39, 39));
    text(demo, action, action, box(605, top, 316, 39), 18, { bold: true });
  }
  demo.speakerNotes.text = "1:45~2:00\n이제 불타는 협곡을 직접 플레이합니다. 조준 원, 능력을 쓰는 타이밍, 갈림길 표지판을 봐 주세요.\n\n2:00~2:15  실행 및 스테이지 1 선택\n2:15~3:15  가젤로 갈아타 균열 도약, 들소로 갈아타 바위 돌진\n3:15~4:30  위험 표지 쪽으로 진입해 아기 동물 구조. 시간이 남으면 결과 화면을 보여 줍니다.\n4:30~5:00  화면 전환과 재시도 여유";

  await fs.mkdir(path.dirname(output), { recursive: true });
  await (await PresentationFile.exportPptx(deck)).save(output);
}

main().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
