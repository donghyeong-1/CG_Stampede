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

LegLayoutCheck CheckLegLayout(const TrackLegDef &leg, float startZ, AnimalType startAnimal,
                              bool safeStart, bool outgoingFork)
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
    // 아기: 길가(|x| = BABY_SIDE_X)에서 갈림길(출구) 안내 거리보다 앞, 시작 안전 거리보다 뒤.
    // 같은 쪽 통나무가 앞뒤 5m 안에 있으면 피하면서 구할 수 없으므로 안 된다.
    if (leg.hasBaby)
    {
        const BabySpawn &baby = leg.baby;
        bool place = std::abs(std::abs(baby.x) - BABY_SIDE_X) < 0.01f && baby.z >= FORK_SAFE_LENGTH &&
                     baby.z <= leg.length - FORK_LOOKAHEAD;
        for (const LogSpawn &log : leg.logs)
        {
            if (log.x * baby.x > 0.0f && std::abs(log.x) > 1.0f && std::abs(log.z - baby.z) < 5.0f) { place = false; }
        }
        check.positions = check.positions && place;
    }
    // 마주 오는 동물: 켜지는 순간부터 플레이어와 만날 때까지(ONCOMER_TRIGGER) 달려오는 길에 장애물이 없고, 달려오는 줄에 통나무가 없다.
    for (const OncomerSpawn &oncomer : leg.oncomers)
    {
        bool clear = oncomer.z <= leg.length - 1.0f && oncomer.z - ONCOMER_TRIGGER >= FORK_SAFE_LENGTH;
        for (const ObstacleSpawn &obstacle : leg.obstacles)
        {
            float half = ObstacleHalfSize(obstacle.type).z;
            if (obstacle.z + half > oncomer.z - ONCOMER_TRIGGER && obstacle.z - half < oncomer.z) { clear = false; }
        }
        const Animal body = MakeAnimal(0, oncomer.type, oncomer.x, oncomer.z, 0.0f, 0);
        for (const LogSpawn &log : leg.logs)
        {
            if (std::abs(log.x - oncomer.x) < Hazard{}.halfSize.x + body.halfSize.x && log.z < oncomer.z) { clear = false; }
        }
        if (leg.hasBaby && oncomer.x * leg.baby.x > 0.0f) { clear = false; } // 아기 쪽 줄이면 구하고 바로 피할 틈이 없다.
        for (const LogSpawn &log : leg.logs)
        {
            // 아기를 구한 뒤 비켜 설 자리(아기 쪽 줄)를 통나무가 막으면 통나무와 마주 오는 동물 사이에 낀다.
            if (leg.hasBaby && log.x * leg.baby.x > 0.0f && log.z > leg.baby.z && log.z < oncomer.z) { clear = false; }
        }
        check.positions = check.positions && clear;
    }
    if (outgoingFork && !leg.obstacles.empty())
    {
        float returnZ = leg.length - FORK_LOOKAHEAD;
        const ObstacleSpawn &last = leg.obstacles.back();
        check.positions = check.positions && returnZ >= last.z + ObstacleHalfSize(last.type).z + CHECKPOINT_MARGIN &&
                          ClearAt(leg, 0.0f, returnZ, 0.7f, 2.0f, 6.0f);
    }
    return check;
}
