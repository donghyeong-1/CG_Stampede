#include "logic/Simulation.h"
#include "logic/Stage.h"

static const float PI = 3.14159265f;
static const float FALL_SPEED = 7.0f;
static const float SUBSTEP_RATE = 120.0f; // 서브스텝: 한 번에 1/120초보다 길게 진행하지 않는다(실습21·23).

// HUD 중앙에 안내 문구를 잠깐 띄운다.
static void Notify(GameState &state, const char *text, float seconds = 1.8f)
{
    state.notice = text;
    state.noticeLeft = seconds;
}

// 두 점의 xz 평면 거리(높이 무시).
static float HorizontalDistance(const glm::vec3 &a, const glm::vec3 &b)
{
    return glm::length(glm::vec2(a.x - b.x, a.z - b.z));
}

// 두 상자가 xz 평면에서 겹치는가: 축마다 중심 거리(abs 차)가 반크기의 합 이하이면 겹친다(실습23 OverlapXZ).
// 반크기를 0으로 주면 그 축은 "중심이 상대 구간 안에 있는가"를 묻는 것이 된다.
static bool OverlapXZ(const glm::vec3 &centerA, const glm::vec3 &halfA, const glm::vec3 &centerB, const glm::vec3 &halfB)
{
    return std::abs(centerA.x - centerB.x) <= halfA.x + halfB.x &&
           std::abs(centerA.z - centerB.z) <= halfA.z + halfB.z;
}

// 탑승하지 않은 동물이 이 장애물을 스스로 지날 수 있는가: 가젤은 균열을 뛰어넘고, 부서진 바위는 누구나 지난다.
static bool CanPass(const Animal &animal, const Obstacle &obstacle)
{
    if (obstacle.consumed) { return true; }
    return obstacle.type == ObstacleType::Crack && animal.type == AnimalType::Gazelle;
}

// 이동한 거리만큼 다리 모션 위상을 진행한다.
static void AdvanceLegs(Animal &animal, float distance)
{
    animal.legPhase = std::fmod(animal.legPhase + distance * 4.0f, 2.0f * PI);
}

// 타지 않은 동물: 구간 대기, 넘을 수 없는 장애물 앞에서 멈춤, 통나무 회피, 가젤의 균열 뛰어넘기.
static void UpdateNpc(GameState &state, Animal &animal, float dt)
{
    if (animal.yOffset < 0.0f) // 균열에 빠진 동물은 계속 떨어진다.
    {
        animal.yOffset -= FALL_SPEED * dt;
        return;
    }
    if (animal.segment > state.player.checkpoint) // 아직 플레이어가 오지 않은 구간: 제자리 대기.
    {
        animal.waiting = true;
        return;
    }
    const float endZ = state.stageLength + 6.0f;
    float nextZ = std::min(animal.position.z + animal.speed * dt, endZ);
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (CanPass(animal, obstacle)) { continue; }
        float front = obstacle.position.z - obstacle.halfSize.z;
        if (animal.position.z > front) { continue; } // 이미 지나갔다.
        float stopZ = front - animal.halfSize.z - NPC_WAIT_GAP;
        if (nextZ > stopZ) { nextZ = std::max(animal.position.z, stopZ); }
    }
    float moved = nextZ - animal.position.z;
    animal.position.z = nextZ;
    animal.waiting = moved < 1.0e-5f;
    AdvanceLegs(animal, moved);

    // 앞에 통나무가 있으면 옆으로 비켜 달린다.
    float dodge = DodgeDirection(state, animal, NPC_DODGE_LOOKAHEAD);
    if (dodge != 0.0f && !animal.waiting)
    {
        float limit = CANYON_HALF_WIDTH - animal.halfSize.x;
        animal.position.x = std::clamp(animal.position.x + dodge * NPC_DODGE_SPEED * dt, -limit, limit);
    }

    // 가젤은 균열 위를 포물선으로 뛰어넘는다(플레이어에게 가젤의 능력을 보여 주는 역할도 한다).
    animal.yOffset = 0.0f;
    if (animal.type == AnimalType::Gazelle)
    {
        for (const Obstacle &obstacle : state.obstacles)
        {
            if (obstacle.type != ObstacleType::Crack) { continue; }
            float span = obstacle.halfSize.z + NPC_HOP_MARGIN;
            float d = std::abs(animal.position.z - obstacle.position.z) / span;
            if (d < 1.0f) { animal.yOffset = LEAP_HEIGHT * (1.0f - d * d); }
        }
    }
}

// 탄 동물: 자동 달리기, A/D 조향, 가젤 도약 높이. 원숭이는 동물 등 위에 앉는다.
static void UpdateMounted(GameState &state, Animal &mount, float dt)
{
    PlayerState &player = state.player;
    float speed = mount.speed * (player.abilityActive ? ABILITY_SPEED_SCALE : 1.0f);
    float moved = speed * dt;
    mount.position.z += moved;
    mount.waiting = false;
    AdvanceLegs(mount, moved);

    float limit = CANYON_HALF_WIDTH - mount.halfSize.x;
    mount.position.x += player.steerInput * STEER_RIGHT_SIGN * STEER_SPEED * dt;
    mount.position.x = std::clamp(mount.position.x, -limit, limit);

    // 가젤 도약: 능력 지속 시간 동안 사인 곡선으로 떠오른다.
    mount.yOffset = 0.0f;
    if (player.abilityActive && mount.type == AnimalType::Gazelle)
    {
        float u = 1.0f - player.abilityTimeLeft / ABILITY_DURATION;
        mount.yOffset = LEAP_HEIGHT * std::sin(PI * std::clamp(u, 0.0f, 1.0f));
    }
    player.position = RiderPosition(mount);
}

// 점프 중: 대상 동물의 현재 위치로 포물선 보간하고, 끝나면 착지를 판정한다.
static void UpdateJump(GameState &state, float dt)
{
    PlayerState &player = state.player;
    player.jumpTime += dt;
    Animal *target = FindAnimal(state, player.jumpTargetId);
    if (target) { player.jumpEnd = RiderPosition(*target); } // 움직이는 대상의 현재 위치를 따라간다.

    float s = std::clamp(player.jumpTime / JUMP_TIME, 0.0f, 1.0f);
    player.position = glm::mix(player.jumpStart, player.jumpEnd, s);
    player.position.y += JUMP_HEIGHT * 4.0f * s * (1.0f - s); // 포물선.
    if (s < 1.0f) { return; }

    // 착지 판정: 착지 순간 대상의 실제 위치로 판단한다. 대상이 사라졌거나, 추락 중이거나,
    // 닿을 수 있는 거리 밖이면 실패. 원숭이는 타고 있던 동물의 속도만큼 앞으로 실려 가므로,
    // 그만큼 옮긴 지점에서 거리를 잰다(앞서 달리는 동물은 닿기 쉽고, 뒤에 멈춘 동물은 멀어진다).
    player.isJumping = false;
    glm::vec3 carried = player.jumpStart + glm::vec3(0.0f, 0.0f, player.jumpCarry * JUMP_TIME);
    bool landed = target && target->yOffset > -0.5f &&
                  HorizontalDistance(carried, target->position) <= JUMP_RANGE * JUMP_LAND_SLACK;
    if (!landed)
    {
        ApplyHurt(state, HurtCause::MissedJump);
        return;
    }
    player.mountedAnimalId = target->id;
    player.jumpTargetId = -1;
    target->segment = 0; // 한 번 탄 동물은 내린 뒤에도 계속 달린다.
    target->waiting = false;
    player.position = RiderPosition(*target);
}

// 탄 동물과 균열·바위의 충돌. 균열은 "동물 중심이 균열 구간 안", 바위는 "두 상자가 겹침"으로 판정한다.
static void CheckObstacles(GameState &state, Animal &mount)
{
    PlayerState &player = state.player;
    for (Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type == ObstacleType::Crack)
        {
            // 동물의 중심이 균열 위에 있을 때(z 반크기 0 = 중심점), 도약 중인 가젤만 무사하다.
            glm::vec3 centerHalf(mount.halfSize.x, 0.0f, 0.0f);
            bool over = OverlapXZ(mount.position, centerHalf, obstacle.position, obstacle.halfSize);
            bool leaping = player.abilityActive && mount.type == AnimalType::Gazelle;
            if (over && !leaping) { ApplyHurt(state, HurtCause::Crack); return; }
        }
        else if (!obstacle.consumed)
        {
            if (!OverlapXZ(mount.position, mount.halfSize, obstacle.position, obstacle.halfSize)) { continue; }
            if (player.abilityActive && mount.type == AnimalType::Bison)
            {
                obstacle.consumed = true; // 돌진으로 바위를 부순다.
                obstacle.breakTime = state.time;
                Notify(state, "바위 돌파!");
            }
            else
            {
                ApplyHurt(state, HurtCause::Rock);
                return;
            }
        }
    }
}

// 탄 동물과 불붙은 통나무의 충돌(두 상자가 겹침).
static void CheckHazards(GameState &state, Animal &mount)
{
    for (Hazard &hazard : state.hazards)
    {
        if (hazard.broken) { continue; }
        if (!OverlapXZ(mount.position, mount.halfSize, hazard.position, hazard.halfSize)) { continue; }
        if (mount.yOffset > LOG_CLEAR_HEIGHT) { continue; } // 가젤 도약으로 뛰어넘는 중.
        if (state.player.abilityActive && mount.type == AnimalType::Bison)
        {
            hazard.broken = true; // 들소 돌진은 통나무도 부순다.
            Notify(state, "통나무 돌파!", 0.8f);
            continue;
        }
        ApplyHurt(state, HurtCause::Log);
        return;
    }
}

// 탄 동물이 장애물을 완전히 지나면 체크포인트 번호를 올린다.
static void UpdateCheckpoint(GameState &state, const Animal &mount)
{
    PlayerState &player = state.player;
    while (static_cast<size_t>(player.checkpoint) < state.obstacles.size())
    {
        const Obstacle &next = state.obstacles[static_cast<size_t>(player.checkpoint)];
        if (mount.position.z - mount.halfSize.z <= next.position.z + next.halfSize.z + 1.0f) { break; }
        ++player.checkpoint;
        if (next.type == ObstacleType::Crack) { Notify(state, "균열 통과!"); }
    }
}

// 피해 연출(추락) 후 체크포인트에서 복귀하거나, 체력이 0이면 실패로 끝낸다.
static void UpdateHurt(GameState &state, float dt)
{
    PlayerState &player = state.player;
    player.respawnTimer -= dt;
    if (player.hurtCause == HurtCause::Crack)
    {
        // 균열: 탄 동물과 함께 아래로 떨어진다.
        player.position.y -= FALL_SPEED * dt;
        if (Animal *mount = FindAnimal(state, player.mountedAnimalId)) { mount->yOffset -= FALL_SPEED * dt; }
    }
    else if (player.hurtCause == HurtCause::MissedJump)
    {
        player.position.y = std::max(0.0f, player.position.y - FALL_SPEED * dt); // 바닥에 떨어진다.
    }
    if (player.respawnTimer > 0.0f) { return; }

    player.respawnTimer = 0.0f;
    if (player.hp <= 0)
    {
        state.resultSuccess = false;
        state.mode = GameMode::Result;
        return;
    }
    SpawnHerd(state, player.checkpoint); // 가까운 안전 구간에서 탑승 상태로 복귀.
    player.invincibleLeft = INVINCIBLE_TIME;
}

float DodgeDirection(const GameState &state, const Animal &animal, float lookAhead)
{
    for (const Hazard &hazard : state.hazards)
    {
        if (hazard.broken) { continue; }
        float ahead = hazard.position.z - animal.position.z;
        if (ahead < -(hazard.halfSize.z + animal.halfSize.z) || ahead > lookAhead) { continue; }
        float need = hazard.halfSize.x + animal.halfSize.x + 0.3f; // 이만큼 떨어져야 스치지 않는다.
        float offset = animal.position.x - hazard.position.x;
        if (std::abs(offset) >= need) { continue; }
        // 가까운 쪽으로 비키되, 그쪽이 절벽에 막혀 있으면 반대쪽으로 간다.
        float direction = offset >= 0.0f ? 1.0f : -1.0f;
        float limit = CANYON_HALF_WIDTH - animal.halfSize.x;
        if (std::abs(hazard.position.x + direction * need) > limit) { direction = -direction; }
        return direction;
    }
    return 0.0f;
}

void ApplyHurt(GameState &state, HurtCause cause)
{
    PlayerState &player = state.player;
    if (player.respawnTimer > 0.0f || player.invincibleLeft > 0.0f) { return; }
    player.hp = std::max(0, player.hp - 1);
    player.respawnTimer = RESPAWN_DELAY;
    player.hurtCause = cause;
    player.isJumping = false;
    player.abilityActive = false;
    player.abilityTimeLeft = 0.0f;
    switch (cause)
    {
    case HurtCause::MissedJump: Notify(state, "착지 실패!  체력 -1"); break;
    case HurtCause::Crack: Notify(state, "균열에 빠졌다!  체력 -1"); break;
    case HurtCause::Rock: Notify(state, "바위에 부딪혔다!  체력 -1"); break;
    case HurtCause::Log: Notify(state, "불붙은 통나무에 부딪혔다!  체력 -1"); break;
    default: break;
    }
}

bool StartJump(GameState &state, int targetAnimalId)
{
    PlayerState &player = state.player;
    if (state.mode != GameMode::Playing || player.isJumping || player.respawnTimer > 0.0f) { return false; }
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    const Animal *target = FindAnimal(state, targetAnimalId);
    if (!mount || !target || target->id == mount->id) { return false; }
    if (glm::distance(target->position, player.position) > JUMP_RANGE) { return false; }

    player.isJumping = true;
    player.jumpTargetId = target->id;
    player.jumpTime = 0.0f;
    player.jumpStart = player.position;
    player.jumpCarry = mount->speed * (player.abilityActive ? ABILITY_SPEED_SCALE : 1.0f);
    player.jumpEnd = RiderPosition(*target);
    player.mountedAnimalId = -1;
    player.abilityActive = false; // 뛰어내리면 능력은 끊긴다.
    player.abilityTimeLeft = 0.0f;
    return true;
}

bool UseAbility(GameState &state)
{
    PlayerState &player = state.player;
    if (state.mode != GameMode::Playing || player.isJumping || player.respawnTimer > 0.0f) { return false; }
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    if (!mount) { return false; }
    if (player.abilityCooldownLeft > 0.0f)
    {
        Notify(state, "능력 재사용 대기 중", 0.8f);
        return false;
    }
    player.abilityActive = true;
    player.abilityTimeLeft = ABILITY_DURATION;
    player.abilityCooldownLeft = ABILITY_COOLDOWN;
    Notify(state, mount->type == AnimalType::Gazelle ? "도약!" : "돌진!", 0.8f);
    return true;
}

// 1/120초 이하의 짧은 시간 한 번만큼 규칙을 진행한다.
static void UpdateSimulation(GameState &state, float dt)
{
    PlayerState &player = state.player;
    state.time += dt;
    state.noticeLeft = std::max(0.0f, state.noticeLeft - dt);
    player.abilityCooldownLeft = std::max(0.0f, player.abilityCooldownLeft - dt);
    player.invincibleLeft = std::max(0.0f, player.invincibleLeft - dt);

    bool hurting = player.respawnTimer > 0.0f;
    for (Animal &animal : state.animals)
    {
        if (animal.id != player.mountedAnimalId) { UpdateNpc(state, animal, dt); }
    }
    if (hurting)
    {
        UpdateHurt(state, dt);
        return;
    }
    if (player.hp <= 0) // 디버그 키 등으로 체력이 0이 된 경우.
    {
        state.resultSuccess = false;
        state.mode = GameMode::Result;
        return;
    }

    if (player.isJumping)
    {
        UpdateJump(state, dt);
    }
    else if (Animal *mount = FindAnimal(state, player.mountedAnimalId))
    {
        UpdateMounted(state, *mount, dt);
        CheckObstacles(state, *mount);
        if (player.respawnTimer <= 0.0f) { CheckHazards(state, *mount); }
        if (player.respawnTimer <= 0.0f) { UpdateCheckpoint(state, *mount); }
    }

    if (player.abilityActive)
    {
        player.abilityTimeLeft -= dt;
        if (player.abilityTimeLeft <= 0.0f)
        {
            player.abilityActive = false;
            player.abilityTimeLeft = 0.0f;
        }
    }

    player.progress = std::clamp(player.position.z / state.stageLength, 0.0f, 1.0f);
    if (player.respawnTimer <= 0.0f && !player.isJumping && player.position.z >= state.stageLength)
    {
        state.resultSuccess = true;
        state.mode = GameMode::Result;
    }
}

void StepSimulation(GameState &state, float dt)
{
    if (state.mode != GameMode::Playing) { return; }
    // 큰 dt를 잘게 나눠 반복한다(실습21·23): 한 프레임이 길어도 얇은 균열·통나무를 건너뛰지 않는다.
    int steps = std::max(1, static_cast<int>(std::ceil(dt * SUBSTEP_RATE)));
    float step = dt / static_cast<float>(steps);
    for (int n = 0; n < steps; ++n)
    {
        UpdateSimulation(state, step);
        if (state.mode != GameMode::Playing) { return; } // 성공·실패가 정해지면 남은 서브스텝은 버린다.
    }
}
