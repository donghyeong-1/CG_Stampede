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
    if (outgoingFork && !leg.obstacles.empty())
    {
        float returnZ = leg.length - FORK_LOOKAHEAD;
        const ObstacleSpawn &last = leg.obstacles.back();
        check.positions = check.positions && returnZ >= last.z + ObstacleHalfSize(last.type).z + CHECKPOINT_MARGIN &&
                          ClearAt(leg, 0.0f, returnZ, 0.7f, 2.0f, 6.0f);
    }
    return check;
}
