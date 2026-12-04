// [공통·합의 필수] 로직과 화면이 공유하는 상태.
// 규칙: 로직(src/logic)이 값을 쓰고, 렌더러/HUD는 읽기만 한다. 필드 추가·변경은 docs/PROGRESS.md에 알린다.
#pragma once
#include "core/Config.h"
#include "core/Platform.h"

// 화면 흐름: Title → StageSelect → Intro(스테이지 소개·카운트다운) → Playing → Result.
enum class GameMode { Title, StageSelect, Intro, Playing, Result };
// 탑승 동물과 맞는 장애물: 가젤-균열(도약), 들소-바위(돌진), 코끼리-불길 장벽(물 뿌리기), 하마-강(헤엄).
enum class AnimalType { Gazelle, Bison, Elephant, Hippo };
// 구해 줄 아기 동물의 종류(사용자 지시 V6: 이야기의 아홉 자리에 아홉 종). 앞 넷은 AnimalType과 같은 순서다.
enum class BabyKind { Gazelle, Bison, Elephant, Hippo, Lion, Zebra, Giraffe, Rhino, Meerkat };
constexpr int BABY_KIND_COUNT = 9;
enum class ObstacleType { Crack, Rock, FireWall, River };
enum class HurtCause { None, MissedJump, Crack, Rock, Log, Fire, Water, Fork, Oncoming }; // Fork: 갈림길 가운데 바위. Oncoming: 마주 달려오는 동물.
// 이야기(스테이지 3개 + 훈련장) / 기록(끝없이 이어지는 길에서 가장 멀리 가기).
enum class PlayMode { Story, Record };
// 플레이 캐릭터. 토끼는 본 스테이지의 아기 동물 9마리를 모두 구하면 열린다(점프 사거리 +1m, 체력 2).
enum class Character { Monkey, Rabbit };
constexpr int CHARACTER_COUNT = 2;
constexpr int MAX_LEGS = 4; // 한 스테이지의 구간 수 상한(구간 사이가 갈림길).
constexpr int BABIES_PER_STAGE = 3; // 스테이지마다 구해 줄 아기 동물 수(갈림길 3곳의 험한 길에 한 마리씩).
// 묘기(기록 모드에서 점수를 더 받는다). 묘기 동안에는 조향·점프·능력을 쓸 수 없다.
enum class Trick { None, Tumble, Dance };
// 튜토리얼 단계(실습24의 enum class 상태 머신 방식). None이면 튜토리얼이 아니다.
enum class TutorialStep { None, Steer, Dodge, Mount, Leap, Charge, Done };

constexpr int ANIMAL_TYPE_COUNT = 4;
constexpr int OBSTACLE_TYPE_COUNT = 4;
constexpr int FORK_HINT = OBSTACLE_TYPE_COUNT; // 장애물 번호 뒤의 갈림길 안내 번호와 비트 위치.
constexpr int RESCUE_HINT = FORK_HINT + 1;     // 아기 구조 안내(처음으로 구할 수 있는 아기가 가까워졌을 때).
constexpr int ONCOMING_HINT = FORK_HINT + 2;   // 마주 오는 동물 안내(처음으로 마주 오는 동물이 달리기 시작했을 때).
constexpr int TRICK_HINT = FORK_HINT + 3;      // 묘기 안내(기록 모드를 처음 시작해 첫 구간을 달릴 때).
constexpr int HINT_KIND_COUNT = FORK_HINT + 4; // 첫 만남 안내 종류 수(장애물 4 + 갈림길·아기·마주 오는 애·묘기).
constexpr int PLAY_STAGE_COUNT = 3; // 튜토리얼을 뺀 본 스테이지 수(저장 배열 크기).
constexpr int TUTORIAL_STAGE = PLAY_STAGE_COUNT; // STAGES[0~2] = 본 스테이지 1~3, STAGES[3] = 튜토리얼(훈련장).

struct Animal
{
    int id = 0;
    AnimalType type = AnimalType::Gazelle;
    glm::vec3 position{0};  // 발바닥 중심(y=0이 바닥).
    glm::vec3 halfSize{0.4f, 0.7f, 0.9f}; // 충돌/피킹 AABB 반크기.
    float speed = 3.0f;     // +Z 자동 달리기 속도.
    float legPhase = 0.0f;  // 달리기 다리 위상(라디안).
    int segment = 0;        // 속한 구간. 플레이어가 이 구간에 들어오기 전에는 제자리에서 기다린다.
    float yOffset = 0.0f;   // 도약(+)·추락(-) 높이. 그리기와 탑승 위치에 더한다.
    bool waiting = false;   // 멈춰 있는 중(다리 모션 정지).
    float abilityPose = 0.0f; // 능력 동작 정도 0~1(코끼리 코 들기, 하마 입 벌리기). 화면 연출용.
};

struct Obstacle
{
    ObstacleType type = ObstacleType::Crack;
    glm::vec3 position{0};
    glm::vec3 halfSize{1.0f};
    bool consumed = false;   // 바위: 돌진으로 부서졌다(이후 통과 가능).
    float breakTime = -1.0f; // 부서진 시각(GameState::time). 파편 연출용.
};

// 불붙은 통나무. 협곡 폭의 일부만 막아서 좌우 조향으로 피한다(장애물 번호·체크포인트와는 무관).
struct Hazard
{
    glm::vec3 position{0};                // 바닥 위 중심(y=0).
    glm::vec3 halfSize{1.2f, 0.35f, 0.35f};
    bool broken = false;                  // 들소 돌진으로 부서졌다.
};

// 구해 줄 아기 동물. 갈림길을 지난 구간의 험한 쪽 길가에서 울고 있고, 탄 동물이 가까이 지나가면 등에 태운다.
struct Baby
{
    BabyKind kind = BabyKind::Gazelle; // 어느 동물의 아기인가(아홉 종).
    int leg = 1;                // 서 있는 구간 번호(1 ~ legCount - 1).
    int turn = -1;              // 그 구간으로 들어올 때 이 방향(-1 왼쪽, +1 오른쪽)으로 꺾어야 만난다(험한 길).
    glm::vec3 position{0};      // 규칙 좌표(곧은 길). 발바닥 중심.
    bool rescued = false;       // 이번 판에 구했다.
    float rescueTime = -1.0f;   // 구한 시각(GameState::time). 연출용.
    bool missed = false;        // 구하지 못하고 지나쳤다(이번 판에는 더 구할 수 없다).
};

// 마주 달려오는 동물(험한 길의 위험). -Z 쪽으로 달려오고, 탄 동물이 부딪히면 피해를 받는다. 좌우로 피한다.
struct Oncomer
{
    AnimalType type = AnimalType::Bison;
    glm::vec3 position{0};      // 발바닥 중심.
    glm::vec3 halfSize{0.6f, 0.75f, 1.1f};
    float speed = 6.0f;         // -Z 방향 속도(m/s).
    float legPhase = 0.0f;      // 달리기 다리 위상.
    bool active = false;        // 달려오는 중(플레이어가 가까워지면 켜진다).
    bool passed = false;        // 지나갔거나 부딪혔다(더는 충돌하지 않는다).
    float activeTime = -1.0f;   // 달리기 시작한 시각(GameState::time). 경고음·바닥 경고 띠 연출용.
    float startZ = 0.0f;        // 처음 서 있던 z. 피해 뒤 복귀하면 아직 오지 않은 것은 이 자리로 되돌린다.
    // 그리기: !passed(서 있거나 달려오는 중)이거나 active(부딪히거나 지나친 뒤에도 달려가는 중)이면 그린다.
};

struct PlayerState
{
    int hp = START_HP;
    int mountedAnimalId = -1;       // -1 = 공중(점프 중).
    bool isJumping = false;
    int jumpTargetId = -1;
    float jumpTime = 0.0f;
    glm::vec3 jumpStart{0};
    float jumpCarry = 0.0f;         // 뛰어내릴 때 타고 있던 동물의 속도. 원숭이는 이 속도로 앞으로 실려 간다.
    glm::vec3 jumpEnd{0};           // 대상의 최신 등 위치(대상이 사라지면 마지막 값 유지).
    float abilityCooldownLeft = 0.0f;
    bool abilityActive = false;
    float abilityTimeLeft = 0.0f;
    float invincibleLeft = 0.0f;    // 복귀 직후 무적.
    float respawnTimer = 0.0f;      // > 0 이면 피해 연출 중(조작·충돌 정지).
    HurtCause hurtCause = HurtCause::None;
    int checkpoint = 0;             // 지나온 장애물 수. 복귀 지점과 동물 구간 활성화에 쓴다.
    float progress = 0.0f;          // 0~1. 조명 전환에 사용.
    float steerInput = 0.0f;        // -1(왼쪽) ~ +1(오른쪽).
    glm::vec3 position{0};          // 원숭이 위치(탑승 중에는 동물 등 위).
    float bufferedAbilityLeft = 0.0f;
    float bufferedJumpLeft = 0.0f;
    int bufferedJumpTargetId = -1;
    Trick trick = Trick::None;      // 지금 하는 묘기.
    float trickLeft = 0.0f;         // 묘기의 남은 시간(초). > 0 이면 조작할 수 없다.
    float trickDuration = 0.0f;     // 이 묘기의 전체 길이(초). 연출의 진행도 = 1 - trickLeft / trickDuration.
};

// 튜토리얼 진행 상태. 규칙(logic/Tutorial)이 쓰고 HUD가 읽는다.
struct TutorialState
{
    bool active = false;                  // 튜토리얼 스테이지를 진행 중이다.
    TutorialStep step = TutorialStep::None;
    bool panelOpen = false;               // 안내 패널이 떠 있는 동안 게임이 멈춘다(Enter·클릭으로 닫는다).
    float stepStartZ = 0.0f;              // 이 단계를 시작한 z. 실패하면 여기로 돌아온다.
    float movedLeft = 0.0f, movedRight = 0.0f; // 조향 단계: 좌우로 움직인 거리(m).
    float lastMountX = 0.0f;              // 조향 단계: 직전 스텝의 탄 동물 x(움직인 거리 계산용).
    int lastMountId = -1;                 // 조향 단계: 직전 스텝에 탄 동물 id(갈아타면 거리 계산을 새로 시작).
    int hint = -1;                        // 지금 띄운 "첫 만남 안내"(ObstacleType 번호). -1이면 튜토리얼 단계 안내.
};

// 길의 한 구간. 규칙은 달린 거리 z와 좌우 x의 곧은 길만 다루고, 화면이 구간마다 구간 행렬(model/Track)로 길을 꺾어 그린다.
struct TrackLeg
{
    float zStart = 0.0f, zEnd = 0.0f; // 이 구간이 차지하는 달린 거리 범위. zEnd가 다음 갈림길(마지막 구간은 출구).
    int turn = 0;                     // 이 구간으로 들어올 때 꺾은 방향: -1 왼쪽, +1 오른쪽, 0 꺾지 않음(첫 구간).
};

// 저장 파일(save.txt)에 남는 진행 기록.
struct SaveData
{
    bool tutorialDone = false;
    int unlockedStages = 1;                       // 열린 본 스테이지 수(1~PLAY_STAGE_COUNT).
    float bestTime[PLAY_STAGE_COUNT]{};           // 스테이지별 최고 기록(초). 0이면 기록 없음.
    int version = 3;                              // 저장 형식 판 번호(1 = 위 네 항목만 있던 형식, 2 = 별·캐릭터·기록 거리, 3 = 구한 아기·점수).
    int rescued[PLAY_STAGE_COUNT]{};              // 스테이지별로 구한 아기 동물(비트 i = 갈림길 i의 아기). 한 번 구하면 남는다.
    int recordScore[CHARACTER_COUNT]{};           // 기록 모드 최고 점수(거리 + 구조 + 묘기), 캐릭터별.
    bool rabbitUnlocked = false;                  // 아기 9마리를 모두 구해 토끼가 열렸다(2판 이전 파일은 별 9개로 열린 것을 유지).
    Character character = Character::Monkey;      // 마지막으로 고른 캐릭터.
    float recordDistance[CHARACTER_COUNT]{};      // 기록 모드 최고 거리(m), 캐릭터별.
    int recordLap[CHARACTER_COUNT]{};             // 그때의 바퀴 수.
    int volume = 0;                               // 소리 크기 단계(0 크게, 1 보통, 2 작게, 3 끔. Config.h의 VOLUME_LEVELS). 판 번호는 그대로 3판.
};

struct GameState
{
    GameMode mode = GameMode::Title;
    bool resultSuccess = false;
    PlayerState player;
    std::vector<Animal> animals;
    std::vector<Obstacle> obstacles; // z 오름차순.
    std::vector<Hazard> hazards;
    int hoveredAnimalId = -1;       // 마우스로 조준한 동물(점프 대상 후보).
    float mouseX = 0.0f, mouseY = 0.0f; // 프레임버퍼 픽셀, 좌상단 원점.
    int framebufferWidth = WINDOW_WIDTH;
    int framebufferHeight = WINDOW_HEIGHT;
    float time = 0.0f;              // 진행 시간(초).
    std::string notice;             // HUD 중앙에 잠깐 띄우는 안내 문구(UTF-8).
    float noticeLeft = 0.0f;
    bool paused = false;            // P 키 일시정지(Playing에서만).
    float bestTime = 0.0f;          // 최고 기록(초). 0이면 기록 없음. 재시작해도 유지한다.
    bool newRecord = false;         // 이번 판이 최고 기록을 갈아치웠다.
    int stageIndex = 0;             // 지금 스테이지 번호(STAGES 배열 인덱스). BuildStage가 정한다.
    float stageLength = STAGE_LENGTH; // 지금 스테이지 길이(m). 이 z에 도달하면 출구 도착. BuildStage가 정한다.
    float introLeft = 0.0f;         // Intro 화면의 남은 시간(초).
    int menuCursor = 0;             // 메뉴에서 방향키로 고른 버튼·카드 번호.
    TutorialState tutorial;
    SaveData save;
    PlayMode playMode = PlayMode::Story;
    Character character = Character::Monkey;
    TrackLeg legs[MAX_LEGS];        // 지금 스테이지의 구간들. BuildStage가 채운다(구간이 하나면 곧은 길).
    int legCount = 1;
    int legIndex = 0;               // 플레이어가 있는 구간 번호.
    int lap = 0;                    // 기록 모드: 지금 몇 바퀴째인가(0부터).
    float distance = 0.0f;          // 기록 모드: 이번 판에서 달린 누적 거리(m).
    unsigned int runSeed = 0;       // 기록 모드: 이번 판의 길 번호(시드).
    unsigned int hintsShown = 0;    // "첫 만남 안내"를 이미 보여 준 장애물 종류(비트 1 << ObstacleType 번호). BuildStage는 지우지 않는다.
    int legEntryCheckpoint = 0;    // 지금 구간에 들어올 때까지 지나온 장애물 수.
    AnimalType legEntryAnimal = AnimalType::Bison; // 지금 구간에 들어올 때 탔던 동물.
    int nextAnimalId = 0;           // 동물을 새로 배치해도 같은 판에서는 번호를 재사용하지 않는다.
    float completedLapDistance = 0.0f; // 기록 모드에서 끝까지 지난 바퀴들의 길이 합(m).
    bool newRabbitUnlock = false;       // 이번 클리어에서 토끼가 처음 열렸다.
    Baby babies[BABIES_PER_STAGE];      // 지금 스테이지(기록 모드는 지금 바퀴)의 아기 동물. BuildStage가 채운다.
    int babyCount = 0;
    int hardTurn[MAX_LEGS]{};           // 구간 k로 들어오는 갈림길에서 험한 길의 방향(-1 왼쪽, +1 오른쪽, 0 차이 없음). [0]은 쓰지 않는다.
    std::vector<Oncomer> oncomers;      // 마주 달려오는 동물들.
    float speedScale = 1.0f;            // 시간이 지날수록 커지는 무리의 속도 배율(1부터).
    int score = 0;                      // 기록 모드: 이번 판의 점수(거리 + 구조 + 묘기).
    int trickCount = 0;                 // 이번 판에 끝까지 해낸 묘기 수(점수는 기록 모드에서만 받는다).
    int rescueCount = 0;                // 이번 판에 구한 아기 수(기록 모드는 바퀴를 넘어 누적).
    int trickScore = 0;                 // 기록 모드: 이번 판에 묘기로 받은 점수.
};

inline const Animal *FindAnimal(const GameState &state, int id)
{
    for (const Animal &animal : state.animals)
    {
        if (animal.id == id) { return &animal; }
    }
    return nullptr;
}
inline Animal *FindAnimal(GameState &state, int id)
{
    return const_cast<Animal *>(FindAnimal(static_cast<const GameState &>(state), id));
}

// 동물 등 높이(발바닥 기준). 모델(Models.cpp)의 몸통 윗면과 맞춘다.
inline float AnimalBackHeight(AnimalType type)
{
    switch (type)
    {
    case AnimalType::Gazelle: return 1.25f;
    case AnimalType::Elephant: return 2.0f;
    case AnimalType::Hippo: return 1.2f;
    default: return 1.3f; // 들소.
    }
}

// 원숭이가 앉는 위치.
inline glm::vec3 RiderPosition(const Animal &animal)
{
    return animal.position + glm::vec3(0.0f, AnimalBackHeight(animal.type) + animal.yOffset, 0.0f);
}

// 아직 지나지 않은 다음 장애물. 없으면 nullptr.
inline const Obstacle *NextObstacle(const GameState &state)
{
    size_t index = static_cast<size_t>(std::max(state.player.checkpoint, 0));
    return index < state.obstacles.size() ? &state.obstacles[index] : nullptr;
}
