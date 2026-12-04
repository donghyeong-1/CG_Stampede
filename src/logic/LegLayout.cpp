#include "logic/LegLayout.h"
#include "logic/Simulation.h"

// 복귀와 대기 자리에 통나무의 충돌 상자가 걸리지 않는지 확인한다.
static bool ClearAt(const TrackLegDef &leg, float x, float z, float halfX, float behind, float ahead)
{
    const Hazard hazard;
    for (const LogSpawn &log : leg.logs)
    {
        float dz = log.z - z;
        if (dz > -behind && dz < ahead && std::abs(log.x - x) < hazard.halfSize.x + halfX) { return false; }
    }
    return true;
}

static bool CheckObstacleLayout(const TrackLegDef &leg, float startZ, AnimalType startAnimal)
{
    const GameState monkey;
    GameState rabbit;
    rabbit.character = Character::Rabbit;
    float respawnZ = startZ;
    AnimalType ride = startAnimal;
    for (size_t k = 0; k <= leg.obstacles.size(); ++k)
    {
        if (!ClearAt(leg, 0.0f, respawnZ, 0.7f, 2.0f, 6.0f)) { return false; }
        if (k == leg.obstacles.size()) { break; }

        const ObstacleSpawn &obstacle = leg.obstacles[k];
        float half = ObstacleHalfSize(obstacle.type).z;
        float front = obstacle.z - half;
        AnimalType needed = CounterAnimal(obstacle.type);
        glm::vec3 rider(0.0f, AnimalBackHeight(ride), respawnZ + 1.5f);
        bool reachable = ride == needed;
        for (const AnimalSpawn &spawn : leg.animals)
        {
            glm::vec3 feet(spawn.x, 0.0f, spawn.z);
            size_t segment = static_cast<size_t>(spawn.segment);
            if (segment == k && spawn.type == needed && glm::distance(rider, feet) <= JumpRange(monkey) * 0.95f)
            {
                reachable = true;
            }
            if (segment > k)
            {
                float dz = spawn.z - (front - 0.8f);
                if (std::sqrt(dz * dz + 1.2f * 1.2f) <= JumpRange(rabbit)) { return false; }
            }
            if (segment <= k && !(obstacle.type == ObstacleType::Crack && spawn.type == AnimalType::Gazelle) &&
                !(obstacle.type == ObstacleType::River && spawn.type == AnimalType::Hippo))
            {
                const Animal animal = MakeAnimal(0, spawn.type, spawn.x, spawn.z, spawn.speed, spawn.segment);
                float waitZ = std::max(spawn.z, front - animal.halfSize.z - NPC_WAIT_GAP);
                float reach = animal.halfSize.z + Hazard{}.halfSize.z;
                if (!ClearAt(leg, spawn.x, waitZ, animal.halfSize.x, reach, reach)) { return false; }
            }
        }
        if (!reachable) { return false; }
        respawnZ = obstacle.z + half + CHECKPOINT_MARGIN;
        ride = needed;
    }
    for (const AnimalSpawn &spawn : leg.animals)
    {
        const Animal animal = MakeAnimal(0, spawn.type, spawn.x, spawn.z, spawn.speed, spawn.segment);
        float reach = animal.halfSize.z + Hazard{}.halfSize.z;
        if (!ClearAt(leg, spawn.x, spawn.z, animal.halfSize.x, reach, reach)) { return false; }
    }
    return true;
}

// ── 험한 길 규칙(V4-규칙 2) ──
// 탄 동물의 앞끝이 통나무·마주 오는 동물에 닿는 z를 "사건"으로 보고, 차례로 닿는 사건 사이에 옆으로 옮길 시간이 있는지 본다.
// 거의 같은 때(TOGETHER_TIME) 닿는 사건은 한 물결(벽 하나)로 묶고, 그 벽이 지나갈 틈을 하나만 남기는지 본다.

float OncomerMeetZ(const OncomerSpawn &oncomer)
{
    const Animal body = MakeAnimal(0, oncomer.type, oncomer.x, oncomer.z, 0.0f, 0);
    return oncomer.z - body.halfSize.z - ONCOMER_REACT_TIME * ONCOMER_SPEED;
}

int DangerScore(const TrackLegDef &side, int fewestObstacles)
{
    return static_cast<int>(side.logs.size()) + static_cast<int>(side.oncomers.size()) * 2 +
           (static_cast<int>(side.obstacles.size()) - fewestObstacles) * 2;
}

// 사건 하나: 탄 동물 앞끝 z로 잰 [닿기 시작, 탄 동물 꼬리까지 다 지나감]과 그동안 막히는 x 구간.
struct HazardEvent
{
    float start, end;
    float left, right;
    bool oncomer;
};

// 가장 긴 탄 동물(코끼리)의 몸길이. 통나무·마주 오는 동물이 꼬리까지 지나가야 옆으로 움직일 수 있다.
static float LongestMount()
{
    return 2.0f * MakeAnimal(0, AnimalType::Elephant, 0.0f, 0.0f, 0.0f, 0).halfSize.z;
}

// 마주 오는 동물과 나란히 지나는 동안 탄 동물 앞끝이 나아가는 거리: 두 몸길이를 다가오는 빠르기로 지나는 시간 × 탄 동물 빠르기.
static float OncomerPassLength(const Animal &body, float riderSpeed)
{
    return (LongestMount() + 2.0f * body.halfSize.z) * riderSpeed / (riderSpeed + ONCOMER_SPEED);
}

// 함께 닿는(지나는 동안이 겹치는) 사건 묶음(물결) 하나.
struct HazardGroup
{
    float first = 0.0f, last = 0.0f; // 처음 닿기 시작하는 z와 모두 지나가는 z.
    bool oncomer = false;            // 마주 오는 동물이 들어 있다.
    int count = 0;
    int logs = 0;                    // 들어 있는 통나무 수(한 물결에 하나까지).
    std::vector<glm::vec2> blocks;   // 막히는 x 구간들.
};

static bool Fail(std::string &problem, const std::string &text)
{
    if (problem.empty()) { problem = text; }
    return false;
}

// 능력을 써야 지나는 장애물(균열 도약·바위 돌진·불길 물 뿌리기). 강은 하마로 헤엄쳐 건넌다.
static bool NeedsAbility(ObstacleType type)
{
    return type != ObstacleType::River;
}

// 길 폭 [-W, W]에서 막힌 구간을 빼고 남은 틈들(시작 x, 끝 x).
static std::vector<glm::vec2> OpenGaps(std::vector<glm::vec2> blocks)
{
    std::sort(blocks.begin(), blocks.end(), [](const glm::vec2 &a, const glm::vec2 &b) { return a.x < b.x; });
    std::vector<glm::vec2> gaps;
    float cursor = -CANYON_HALF_WIDTH;
    for (const glm::vec2 &block : blocks)
    {
        if (block.x > cursor) { gaps.push_back({cursor, std::min(block.x, CANYON_HALF_WIDTH)}); }
        cursor = std::max(cursor, block.y);
    }
    if (cursor < CANYON_HALF_WIDTH) { gaps.push_back({cursor, CANYON_HALF_WIDTH}); }
    return gaps;
}

// 묶음이 남기는 틈 가운데 가장 넓은 탄 동물(코끼리) 폭 + WAVE_GAP_MARGIN 이상인 것의 수와, 그중 가장 넓은 틈의 가운데 x.
// othersClosed: 나머지 틈이 모두 WAVE_CLOSED_GAP 이하. centerOpen: 길 가운데(x = 0)에 선 가장 좁은 가젤이 그대로 지나간다.
static int PassableGaps(const HazardGroup &group, float &widestCenter, bool &othersClosed, bool &centerOpen)
{
    const float need = 2.0f * MakeAnimal(0, AnimalType::Elephant, 0.0f, 0.0f, 0.0f, 0).halfSize.x + WAVE_GAP_MARGIN;
    const float narrow = MakeAnimal(0, AnimalType::Gazelle, 0.0f, 0.0f, 0.0f, 0).halfSize.x;
    int count = 0;
    float widest = -1.0f;
    othersClosed = true;
    centerOpen = false;
    for (const glm::vec2 &gap : OpenGaps(group.blocks))
    {
        float width = gap.y - gap.x;
        if (gap.x <= -narrow && gap.y >= narrow) { centerOpen = true; }
        if (width >= need) { ++count; }
        else if (width > WAVE_CLOSED_GAP) { othersClosed = false; }
        if (width > widest)
        {
            widest = width;
            widestCenter = (gap.x + gap.y) * 0.5f;
        }
    }
    return count;
}

// 마주 오는 동물의 줄을 따라(만나는 자리 6m 뒤부터 서 있던 자리까지) x가 겹치는가.
static bool OnLane(const OncomerSpawn &oncomer, float halfX, float zLow, float zHigh, float x, float otherHalfX, float z, float otherHalfZ)
{
    return z + otherHalfZ > zLow && z - otherHalfZ < zHigh && std::abs(x - oncomer.x) < halfX + otherHalfX + 0.05f;
}

// 통나무·마주 오는 동물을 탄 동물 앞끝 z로 잰 [닿기 시작, 다 지나감] 사건으로 바꾸고, 지나는 동안이 겹치거나
// 거의 이어지는(TOGETHER_TIME) 것끼리 한 묶음(물결·벽)으로 묶는다.
static std::vector<HazardGroup> GroupHazards(const TrackLegDef &leg, float riderSpeedMax)
{
    const Hazard log{};
    const float together = TOGETHER_TIME * RIDER_SPEED;
    std::vector<HazardEvent> events;
    for (const LogSpawn &spawn : leg.logs)
    {
        events.push_back({spawn.z - log.halfSize.z, spawn.z + log.halfSize.z + LongestMount(), spawn.x - log.halfSize.x,
                          spawn.x + log.halfSize.x, false});
    }
    for (const OncomerSpawn &oncomer : leg.oncomers)
    {
        const Animal body = MakeAnimal(0, oncomer.type, oncomer.x, oncomer.z, 0.0f, 0);
        float meet = OncomerMeetZ(oncomer);
        events.push_back({meet, meet + OncomerPassLength(body, riderSpeedMax), oncomer.x - body.halfSize.x, oncomer.x + body.halfSize.x, true});
    }
    std::sort(events.begin(), events.end(), [](const HazardEvent &a, const HazardEvent &b) { return a.start < b.start; });
    std::vector<HazardGroup> groups;
    for (const HazardEvent &event : events)
    {
        // 앞 묶음이 다 지나가기 전에(또는 거의 같은 때) 닿기 시작하면 같은 벽이다.
        if (groups.empty() || event.start > groups.back().last + together)
        {
            groups.push_back(HazardGroup{});
            groups.back().first = event.start;
            groups.back().last = event.end;
        }
        HazardGroup &group = groups.back();
        group.last = std::max(group.last, event.end);
        group.logs += event.oncomer ? 0 : 1;
        group.oncomer = group.oncomer || event.oncomer;
        ++group.count;
        group.blocks.push_back({event.left, event.right});
    }
    return groups;
}

int OncomerWaves(const TrackLegDef &side, float riderSpeedMax)
{
    int waves = 0;
    for (const HazardGroup &group : GroupHazards(side, riderSpeedMax)) { waves += group.oncomer ? 1 : 0; }
    return waves;
}

static bool CheckHazards(const TrackLegDef &leg, bool safeStart, float riderSpeedMax, std::string &problem)
{
    const Hazard log{};
    const float shiftGap = LANE_SHIFT_TIME * riderSpeedMax; // 마주 오는 동물이 끼면 옆으로 옮길 거리.
    const float logGap = LOG_SHIFT_TIME * riderSpeedMax;    // 통나무 다음 통나무(지그재그).
    bool ok = true;

    // 1) 장애물과의 관계: 통나무는 장애물 위나 능력 장애물 앞 6m 안에 두지 않는다. 통나무끼리도 겹치지 않는다.
    for (const LogSpawn &spawn : leg.logs)
    {
        for (const LogSpawn &other : leg.logs)
        {
            // 같은 줄에서 2m 안이면 겹쳐 보이거나 한 덩어리처럼 보인다.
            if (&other != &spawn && std::abs(other.z - spawn.z) < 2.0f &&
                std::abs(other.x - spawn.x) < 2.0f * log.halfSize.x + 0.3f)
            {
                ok = Fail(problem, "통나무끼리 겹친다");
            }
        }
        for (const ObstacleSpawn &obstacle : leg.obstacles)
        {
            float half = ObstacleHalfSize(obstacle.type).z;
            float low = obstacle.z - half - (NeedsAbility(obstacle.type) ? ABILITY_CLEAR_LENGTH : 0.0f);
            if (spawn.z + log.halfSize.z > low && spawn.z - log.halfSize.z < obstacle.z + half)
            {
                ok = Fail(problem, "통나무가 장애물 위나 능력 장애물 앞 6m 안에 있다");
            }
        }
    }

    // 2) 마주 오는 동물: 달려오는 길(만날 때까지)에 장애물이 없고, 만나는 자리는 능력 장애물 앞 6m 밖,
    //    만난 뒤 다음 장애물까지 옆으로 옮길 시간이 있다. 줄 위에는 통나무와 서 있는 무리가 없다.
    for (const OncomerSpawn &oncomer : leg.oncomers)
    {
        const Animal body = MakeAnimal(0, oncomer.type, oncomer.x, oncomer.z, 0.0f, 0);
        float meet = OncomerMeetZ(oncomer);
        float top = oncomer.z + body.halfSize.z;
        if (oncomer.z > leg.length - 1.0f || (safeStart && meet - 1.3f < FORK_SAFE_LENGTH))
        {
            ok = Fail(problem, "마주 오는 동물이 구간 끝이나 갈림길 직후에 너무 가깝다");
        }
        for (const ObstacleSpawn &obstacle : leg.obstacles)
        {
            float half = ObstacleHalfSize(obstacle.type).z;
            float front = obstacle.z - half, back = obstacle.z + half;
            if (back > meet - 0.3f && front < top + 0.3f) { ok = Fail(problem, "마주 오는 동물이 달려오는 길에 장애물이 있다"); }
            float passed = meet + OncomerPassLength(body, riderSpeedMax);
            if (NeedsAbility(obstacle.type) && passed > front - ABILITY_CLEAR_LENGTH && meet < back)
            {
                ok = Fail(problem, "마주 오는 동물을 능력 장애물 앞 6m 안에서 만난다");
            }
            if (front > meet && front - passed < shiftGap) { ok = Fail(problem, "마주 오는 동물 다음 장애물까지 옆으로 옮길 시간이 없다"); }
        }
        float zoneLow = meet - 6.0f, zoneHigh = top;
        for (const LogSpawn &spawn : leg.logs)
        {
            if (OnLane(oncomer, body.halfSize.x, zoneLow, zoneHigh, spawn.x, log.halfSize.x, spawn.z, log.halfSize.z))
            {
                ok = Fail(problem, "통나무가 마주 오는 동물의 줄에 있다");
            }
        }
        for (const AnimalSpawn &spawn : leg.animals)
        {
            const Animal animal = MakeAnimal(0, spawn.type, spawn.x, spawn.z, spawn.speed, spawn.segment);
            // 기다리는 자리: 아직 오지 않은 구간의 무리는 처음 자리, 넘지 못하는 장애물 앞에서는 멈춘 자리.
            std::vector<float> standZ;
            if (spawn.segment > 0) { standZ.push_back(spawn.z); }
            size_t target = static_cast<size_t>(spawn.segment);
            if (target < leg.obstacles.size())
            {
                const ObstacleSpawn &obstacle = leg.obstacles[target];
                bool passes = (obstacle.type == ObstacleType::Crack && spawn.type == AnimalType::Gazelle) ||
                              (obstacle.type == ObstacleType::River && spawn.type == AnimalType::Hippo);
                float front = obstacle.z - ObstacleHalfSize(obstacle.type).z;
                if (!passes) { standZ.push_back(std::max(spawn.z, front - animal.halfSize.z - NPC_WAIT_GAP)); }
            }
            // 기다리는 무리는 달려오는 동물을 보면 옆으로 비켜 서므로(StepAside), 처음 서 있는 자리끼리만 겹치지 않으면 된다.
            for (float z : standZ)
            {
                if (OnLane(oncomer, body.halfSize.x, oncomer.z - body.halfSize.z, top, spawn.x, animal.halfSize.x, z, animal.halfSize.z))
                {
                    ok = Fail(problem, "마주 오는 동물이 무리가 서 있는 자리에 서 있다");
                }
            }
        }
    }

    // 2-1) 지그재그: z 순서로 이어지는 통나무는 좌우를 번갈아 놓는다(가운데 x = 0은 어느 쪽과도 이어질 수 있다).
    std::vector<LogSpawn> ordered = leg.logs;
    std::sort(ordered.begin(), ordered.end(), [](const LogSpawn &a, const LogSpawn &b) { return a.z < b.z; });
    for (size_t i = 1; i < ordered.size(); ++i)
    {
        if (ordered[i].x * ordered[i - 1].x > 0.0f) { ok = Fail(problem, "이어지는 통나무가 같은 쪽에 있다(지그재그가 아니다)"); }
    }

    // 3) 사건 순서: 함께 닿는 것끼리 묶고, 묶음 사이에는 옆으로 옮길 시간을 둔다.
    std::vector<HazardGroup> groups = GroupHazards(leg, riderSpeedMax);
    for (size_t i = 0; i < groups.size(); ++i)
    {
        float center = 0.0f;
        bool closed = true, centerOpen = false;
        int passable = PassableGaps(groups[i], center, closed, centerOpen);
        if (passable == 0) { ok = Fail(problem, "물결에 지나갈 틈이 없다"); }
        // 여럿이 함께 오면(두 마리, 또는 마주 오는 동물과 통나무) 길 가운데를 막고 한쪽에만 틈을 남긴다.
        if (groups[i].count >= 2 && (passable != 1 || !closed || centerOpen)) { ok = Fail(problem, "여럿이 함께 오는 물결은 틈을 한쪽에만 남긴다"); }
        if (groups[i].logs >= 2) { ok = Fail(problem, "통나무 둘이 한 덩어리처럼 붙어 있다"); }
        if (i == 0) { continue; }
        const HazardGroup &previous = groups[i - 1];
        float need = previous.oncomer ? shiftGap : logGap;
        if (groups[i].first - previous.last < need) { ok = Fail(problem, "위험 사이에 옆으로 옮길 시간이 없다"); }
    }

    // 4) 아기: 갈림길 안내 거리 앞, 마지막 위험(통나무·마주 오는 동물)을 지난 뒤에 옆으로 옮길 시간을 두고,
    //    마지막 위험을 피해 가 있게 되는 쪽(가장 넓은 틈)의 반대편 길가에 있다. 같은 쪽 통나무가 앞뒤 5m 안이면 안 된다.
    if (leg.hasBaby)
    {
        const BabySpawn &baby = leg.baby;
        if (std::abs(std::abs(baby.x) - BABY_SIDE_X) > 0.01f || baby.z < FORK_SAFE_LENGTH || baby.z > leg.length - FORK_LOOKAHEAD)
        {
            ok = Fail(problem, "아기가 길가가 아니거나 갈림길 안내 거리 안에 있다");
        }
        for (const LogSpawn &spawn : leg.logs)
        {
            if (spawn.x * baby.x > 0.0f && std::abs(spawn.x) > 1.0f && std::abs(spawn.z - baby.z) < 5.0f)
            {
                ok = Fail(problem, "아기 앞뒤 5m 안 같은 쪽에 통나무가 있다");
            }
        }
        for (const ObstacleSpawn &obstacle : leg.obstacles)
        {
            // 장애물 위나 바로 앞뒤(2m)에 서 있지 않다(균열 가장자리·물속에서 울지 않게).
            float half = ObstacleHalfSize(obstacle.type).z;
            if (baby.z > obstacle.z - half - 2.0f && baby.z < obstacle.z + half + 2.0f) { ok = Fail(problem, "아기가 장애물 위나 바로 앞뒤에 있다"); }
        }
        if (!groups.empty())
        {
            const HazardGroup &last = groups.back();
            float center = 0.0f;
            bool closed = true, centerOpen = false;
            int passable = PassableGaps(last, center, closed, centerOpen);
            float rescueFront = baby.z - BABY_RESCUE_RADIUS + 0.8f; // 가장 짧은 가젤이 구하는 순간의 앞끝.
            if (rescueFront - last.last < shiftGap) { ok = Fail(problem, "아기가 마지막 위험 바로 뒤라 건너갈 시간이 없다"); }
            if (passable != 1 || center * baby.x > 0.0f) { ok = Fail(problem, "아기가 마지막 위험을 피한 쪽과 같은 쪽에 있다"); }
        }
    }
    return ok;
}

LegLayoutCheck CheckLegLayout(const TrackLegDef &leg, float startZ, AnimalType startAnimal,
                              bool safeStart, bool outgoingFork, float riderSpeedMax)
{
    LegLayoutCheck check;
    check.positions = CheckObstacleLayout(leg, startZ, startAnimal);
    for (const AnimalSpawn &animal : leg.animals)
    {
        if (safeStart && animal.z < FORK_ANIMAL_GAP) { check.gaps = false; }
        if (outgoingFork && animal.z > leg.length - FORK_ANIMAL_GAP) { check.gaps = false; }
    }
    if (safeStart)
    {
        for (const ObstacleSpawn &obstacle : leg.obstacles)
        {
            if (obstacle.z - ObstacleHalfSize(obstacle.type).z < FORK_SAFE_LENGTH) { check.gaps = false; }
        }
        for (const LogSpawn &log : leg.logs)
        {
            if (log.z - Hazard{}.halfSize.z < FORK_SAFE_LENGTH) { check.gaps = false; }
        }
    }
    check.hazards = CheckHazards(leg, safeStart, riderSpeedMax, check.problem);
    if (outgoingFork && !leg.obstacles.empty())
    {
        float returnZ = leg.length - FORK_LOOKAHEAD;
        const ObstacleSpawn &last = leg.obstacles.back();
        check.positions = check.positions && returnZ >= last.z + ObstacleHalfSize(last.type).z + CHECKPOINT_MARGIN &&
                          ClearAt(leg, 0.0f, returnZ, 0.7f, 2.0f, 6.0f);
    }
    return check;
}
