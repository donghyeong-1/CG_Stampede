// 게임 화면 중심 발표자료를 만든다. 발표자 노트에 5분 진행 순서를 담는다.
// node tools/make_slides.js <node_modules의 상위 폴더> <출력 PPTX>
const path = require("node:path");
const fs = require("node:fs");
const root = path.resolve(__dirname, "..");
const moduleRoot = path.resolve(process.argv[2] || root);
const output = process.argv[3] || path.join(root, "docs/report/STAMPEDE_발표자료.pptx");
const PptxGenJS = require(path.join(moduleRoot, "node_modules", "pptxgenjs"));
const design = { colors: {"paper":"#F4EDE1","black":"#241B16","muted":"#5B4D42","accent":"#A33D21","night":"#211711","white":"#FFF4DF","light":"#DCBDA4","orange":"#FFAB67","rule":"#D7C5B1"}, slides: [
  { bg: "night", title: "STAMPEDE", elements: [
    ["i","deck_cover.jpg",418,0,542,540,"타이틀의 동물 무리"],
    ["t","2026-2 컴퓨터그래픽스 최종 프로젝트",48,55,350,31,14,"light",true],
    ["t","STAMPEDE",45,154,365,72,48,"orange",true],
    ["t","협곡 탈출",49,228,350,62,37,"white",true],
    ["r",49,405,333,1,"light"],
    ["t","2023180031  장수현 · 01반\n2023184005  김동형 · 03반",49,425,345,65,17,"white"]
  ], notes: "0:00~0:10\n안녕하세요. STAMPEDE 협곡 탈출을 소개하겠습니다." },
  { bg: "paper", title: "산불을 피해 협곡을 달립니다", elements: [
    ["t","산불이 난 협곡",47,74,311,73,30,"black",true],
    ["t","새끼 원숭이는 달리는\n동물의 등을 건너뛰며\n출구를 찾습니다.",49,169,292,134,20,"muted"],
    ["i","03_play.png",356,87,557,313,"달리는 동물과 바위 장애물이 보이는 플레이 화면"],
    ["r",49,419,864,2,"rule"],
    ["t","장애물에 맞는 동물로 갈아타고, 능력을 써서 출구까지 갑니다.",49,443,855,48,22,"accent",true]
  ], notes: "0:10~0:35\n산불에 놀란 동물들이 협곡으로 달립니다. 원숭이가 된 플레이어는 달리는 동물 사이를 건너뛰고, 장애물에 맞는 동물을 골라 능력을 씁니다. 체력이 남아 있으면 충돌 후 안전 지점에서 다시 달리고, 출구에 닿으면 성공입니다." },
  { bg: "paper", title: "협곡에서 숲을 지나 새벽의 강으로", elements: [
    ["t","협곡에서 숲을 지나 새벽의 강으로",48,39,860,61,36,"black",true],
    ["i","stage1_overview.jpg",48,132,276,155,"불타는 협곡의 바위 장벽"],
    ["i","07_night.png",342,132,276,155,"잿빛 숲의 밤과 불빛"],
    ["i","08_river.png",636,132,276,155,"새벽 강기슭의 하마와 강"],
    ["t","1  불타는 협곡",48,303,276,46,25,"black",true],
    ["t","2  잿빛 숲",342,303,276,46,25,"black",true],
    ["t","3  새벽 강기슭",636,303,276,46,25,"black",true],
    ["t","균열과 바위가 길을 막습니다",48,349,276,45,16,"muted"],
    ["t","어두운 숲에서 불길을 만납니다",342,349,276,45,16,"muted"],
    ["t","하마를 타고 강을 건넙니다",636,349,276,45,16,"muted"],
    ["r",48,422,864,2,"rule"],
    ["t","훈련장에서는 조작을 익히고, 기록 모드에서는 점수에 도전합니다.",48,443,864,44,20,"accent"]
  ], notes: "0:35~0:52\n본 스테이지 세 곳을 화면으로 보여 드리겠습니다. 불타는 협곡에서 시작해 밤의 잿빛 숲을 지나 새벽 강기슭에 도착합니다. 훈련장과 기록 모드도 있습니다." },
  { bg: "night", title: "동물마다 넘을 수 있는 장애물이 다릅니다", elements: [
    ["t","동물마다 넘을 수 있는 장애물이 다릅니다",48,38,866,61,34,"white",true],
    ["i","gazelle_showcase.jpg",48,126,204,204,"가젤의 게임 모델"],
    ["t","가젤",48,344,204,44,26,"white",true],
    ["t","도약으로 균열 넘기",48,393,204,40,17,"orange"],
    ["i","bison_showcase.jpg",268,126,204,204,"들소의 게임 모델"],
    ["t","들소",268,344,204,44,26,"white",true],
    ["t","돌진으로 바위 부수기",268,393,204,40,17,"orange"],
    ["i","elephant_showcase.jpg",488,126,204,204,"코끼리의 게임 모델"],
    ["t","코끼리",488,344,204,44,26,"white",true],
    ["t","물을 뿌려 불길 끄기",488,393,204,40,17,"orange"],
    ["i","hippo_showcase.jpg",708,126,204,204,"하마의 게임 모델"],
    ["t","하마",708,344,204,44,26,"white",true],
    ["t","헤엄쳐 강 건너기",708,393,204,40,17,"orange"],
    ["r",48,459,864,1,"light"],
    ["t","길에 놓인 통나무와 마주 오는 동물은 좌우로 피해 갑니다.",48,474,864,36,17,"light"]
  ], notes: "0:52~1:15\n탑승 동물과 주요 장애물은 네 종류씩입니다. 가젤은 균열을 넘고, 들소는 바위를 부숩니다. 코끼리는 불길을 끄고, 하마는 강을 건넙니다. 화면에 보이는 모습은 모두 게임 안의 모델입니다." },
  { bg: "paper", title: "마우스로 동물을 고르고 Space로 능력을 씁니다", elements: [
    ["t","갈아타기와 능력 사용",48,39,868,61,38,"black",true],
    ["i","04_fork.png",48,129,545,307,"조준 원과 갈림길의 표지판"],
    ["t","A / D",626,132,280,39,23,"accent",true],
    ["t","좌우로 움직이기",626,171,280,38,20,"black"],
    ["r",626,223,282,1,"rule"],
    ["t","마우스 · 좌클릭",626,242,280,42,23,"accent",true],
    ["t","조준한 동물로 점프",626,283,280,46,19,"black"],
    ["r",626,341,282,1,"rule"],
    ["t","Space",626,357,280,40,23,"accent",true],
    ["t","탑승 동물의 능력 쓰기",626,400,280,51,19,"black"],
    ["t","점선 원은 갈아탈 수 있는 거리입니다.",48,454,544,42,18,"muted"]
  ], notes: "1:15~1:30\nA와 D로 좌우로 움직입니다. 점선 원 안의 동물을 마우스로 가리키고 클릭하면 뛰어 옮겨 탑니다. 장애물에 접근해서 Space로 현재 타고 있는 동물의 능력을 씁니다." },
  { bg: "paper", title: "험한 길에서 아기 동물 9마리를 구합니다", elements: [
    ["t","험한 길에서 아기 동물 9마리를 구합니다",48,40,865,63,35,"black",true],
    ["i","rescue_lineup.jpg",48,124,864,300,"게임에서 구할 수 있는 아기 동물 아홉 마리"],
    ["t","들소 위험 표지를 따라가면 아기 동물을 만납니다.",48,441,864,36,20,"black",true],
    ["t","아홉 마리를 모두 구하면 토끼 캐릭터가 열립니다.",48,483,864,36,18,"muted"]
  ], notes: "1:30~1:45\n갈림길의 들소 표지는 험한 길을 뜻합니다. 그 길에는 위험이 더 많지만 아기 동물을 구할 수 있습니다. 스테이지마다 세 마리씩, 모두 아홉 마리를 구하면 토끼로 플레이할 수 있습니다." },
  { bg: "night", title: "1스테이지 시연", elements: [
    ["i","deck_demo.jpg",480,0,480,540,"조준 원과 구조 대상이 보이는 게임 화면"],
    ["t","1스테이지 시연",48,73,410,78,39,"orange",true],
    ["t","불타는 협곡",49,152,401,49,25,"white"],
    ["r",49,221,381,1,"light"],
    ["t","01   가젤로 갈아타 균열 넘기",49,253,418,50,22,"white",true],
    ["t","02   들소로 바꿔 바위 부수기",49,319,418,50,22,"white",true],
    ["t","03   험한 길에서 아기 동물 구조",49,385,418,61,21,"white",true]
  ], notes: "1:45~2:00\n이제 불타는 협곡을 직접 플레이합니다. 조준 원, 능력을 쓰는 타이밍, 갈림길 표지판을 봐 주세요.\n\n2:00~2:15  실행 및 스테이지 1 선택\n2:15~3:15  가젤로 갈아타 균열 도약, 들소로 갈아타 바위 돌진\n3:15~4:30  위험 표지 쪽으로 진입해 아기 동물 구조. 시간이 남으면 결과 화면을 보여 줍니다.\n4:30~5:00  화면 전환과 재시도 여유" }
] };
const deck = new PptxGenJS();
deck.layout = "LAYOUT_16x9";
deck.title = "STAMPEDE 협곡 탈출";
deck.author = "장수현, 김동형";
deck.theme = { headFontFace: "맑은 고딕", bodyFontFace: "맑은 고딕", lang: "ko-KR" };
const inches = pixels => pixels / 96;
const color = key => design.colors[key].slice(1);

for (const page of design.slides) {
  const slide = deck.addSlide();
  slide.background = { color: color(page.bg) };
  for (const [kind, value, ...args] of page.elements) {
    if (kind === "i") {
      const [x, y, w, h, altText] = args;
      const image = path.join(root, "docs/report/shots", value);
      slide.addImage({ path: image, x: inches(x), y: inches(y), w: inches(w), h: inches(h), altText });
    } else if (kind === "t") {
      const [x, y, w, h, size, tone, bold = false] = args;
      slide.addText(value, {
        x: inches(x), y: inches(y), w: inches(w), h: inches(h), fontFace: "맑은 고딕",
        fontSize: size, color: color(tone), bold, margin: 0, valign: "top", breakLine: false,
        objectName: value === page.title ? "제목" : undefined,
      });
    } else {
      const [y, w, h, tone] = args;
      slide.addShape(deck.ShapeType.rect, {
        x: inches(value), y: inches(y), w: inches(w), h: inches(h),
        line: { transparency: 100 }, fill: { color: color(tone) },
      });
    }
  }
  slide.addNotes(page.notes);
}
fs.mkdirSync(path.dirname(output), { recursive: true });
deck.writeFile({ fileName: output }).catch(error => {
  console.error(error);
  process.exitCode = 1;
});
