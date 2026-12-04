#include "logic/Simulation.h"
#include "logic/Record.h"
#include "logic/Stage.h"
#include "logic/Tutorial.h"

static const float PI = 3.14159265f;
static const float FALL_SPEED = 7.0f;
static const float SINK_SPEED = 2.0f;     // 강에 빠졌을 때 가라앉는 빠르기.
static const float SUBSTEP_RATE = 120.0f; // 서브스텝: 한 번에 1/120초보다 길게 진행하지 않는다(실습21·23).

float JumpRange(const GameState &state)
{
    return JUMP_RANGE + (state.character == Character::Rabbit ? RABBIT_RANGE_BONUS : 0.0f);
}

int StartHp(const GameState &state)
{
    return state.character == Character::Rabbit ? RABBIT_START_HP : START_HP;
}

// HUD 중앙에 안내 문구를 잠깐 띄운다.
static void Notify(GameState &state, const std::string &text, float seconds = 1.8f)
{
    state.notice = text;
    state.noticeLeft = seconds;
}

// 묘기 중인가(조향·점프·능력을 받지 않는다).
static bool DoingTrick(const PlayerState &player)
{
    return player.trick != Trick::None && player.trickLeft > 0.0f;
}

// 두 점의 xz 평면 거리(높이 무시).
static float HorizontalDistance(const glm::vec3 &a, const glm::vec3 &b)
{
    return glm::length(glm::vec2(a.x - b.x, a.z - b.z));
}

// 현재 값을 목표까지 일정량씩 접근시킨다(실습15 Approach).
static float Approach(float value, float target, float step)
{
    if (value < target) { return std::min(value + step, target); }
    return std::max(value - step, target);
}

// 두 상자가 xz 평면에서 겹치는가: 축마다 중심 거리(abs 차)가 반크기의 합 이하이면 겹친다(실습23 OverlapXZ).
// 반크기를 0으로 주면 그 축은 "중심이 상대 구간 안에 있는가"를 묻는 것이 된다.
static bool OverlapXZ(const glm::vec3 &centerA, const glm::vec3 &halfA, const glm::vec3 &centerB, const glm::vec3 &halfB)
{
    return std::abs(centerA.x - centerB.x) <= halfA.x + halfB.x &&
           std::abs(centerA.z - centerB.z) <= halfA.z + halfB.z;
}

// 동물의 중심이 장애물 구간 안에 있는가(z 반크기 0 = 중심점).
static bool CenterInside(const Animal &animal, const Obstacle &obstacle)
{
    return OverlapXZ(animal.position, glm::vec3(animal.halfSize.x, 0.0f, 0.0f), obstacle.position, obstacle.halfSize);
}

// 동물의 중심이 강 위에 있는가(헤엄 판정).
static bool InRiver(const GameState &state, const Animal &animal)
{
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type == ObstacleType::River && CenterInside(animal, obstacle)) { return true; }
    }
    return false;
}

// 균열·강에 빠져 떨어지는 중인가. 헤엄치는 하마(yOffset = -SWIM_DEPTH)는 빠진 것이 아니다.
static bool IsFalling(const Animal &animal)
{
    return animal.yOffset < -(SWIM_DEPTH + 0.05f);
}

// 자체 검증 전용: 0보다 크면 시간 배율 상한을 이 값으로 바꾼다(고정 배율로 봇을 돌릴 때 상한에 잘리지 않게).
static float speedCapForTest = 0.0f;

void SetSpeedCapForTest(float cap)
{
    speedCapForTest = cap;
}

float SpeedScaleMax(const GameState &state)
{
    if (speedCapForTest > 0.0f) { return speedCapForTest; }
    if (state.tutorial.active) { return 1.0f; } // 훈련장은 빨라지지 않는다.
    if (state.playMode == PlayMode::Record) { return RECORD_TOTAL_SPEED_MAX / RecordSpeedScale(state.lap); }
    return STORY_SPEED_MAX;
}

// 탄 동물의 지금 빠르기 = 기본 속도(기록 모드는 바퀴 배율이 이미 곱해져 있다) × 시간 배율(speedScale)
//                        × 능력 가속(도약·돌진·가속 2배, 물 뿌리기는 그대로) × 강 감속(0.7).
// 모두 곱셈이라 순서와 관계없이 값이 같다. 빨라진 무리에서도 능력·강의 비율은 그대로 유지된다.
static float MountSpeed(const GameState &state, const Animal &mount)
{
    float speed = mount.speed * state.speedScale;
    if (state.player.abilityActive && mount.type != AnimalType::Elephant) { speed *= ABILITY_SPEED_SCALE; }
    if (InRiver(state, mount)) { speed *= RIVER_SPEED_SCALE; }
    return speed;
}

AnimalType CounterAnimal(ObstacleType type)
{
    switch (type)
    {
    case ObstacleType::Crack: return AnimalType::Gazelle;
    case ObstacleType::Rock: return AnimalType::Bison;
    case ObstacleType::FireWall: return AnimalType::Elephant;
    case ObstacleType::River: return AnimalType::Hippo;
    }
    return AnimalType::Bison;
}

// 탑승하지 않은 동물이 이 장애물을 스스로 지날 수 있는가: 가젤은 균열을 뛰어넘고, 하마는 강을 헤엄쳐 건넌다.
// 바위는 부서질 때까지, 불길은 꺼질 때까지 누구도 지나지 못한다.
static bool CanPass(const Animal &animal, const Obstacle &obstacle)
{
    if (obstacle.consumed) { return true; }
    if (obstacle.type == ObstacleType::Crack) { return animal.type == AnimalType::Gazelle; }
    if (obstacle.type == ObstacleType::River) { return animal.type == AnimalType::Hippo; }
    return false;
}

// 이동한 거리만큼 다리 모션 위상을 진행한다.
static void AdvanceLegs(Animal &animal, float distance)
{
    animal.legPhase = std::fmod(animal.legPhase + distance * 4.0f, 2.0f * PI);
}

static float DodgeLanes(const GameState &state, const Animal &animal, float lookAhead, bool withLogs);

// 서 있는 동물이 마주 달려오는 동물의 줄에서 옆으로 비켜 선다(통나무는 움직이지 않으므로 보지 않는다).
static void StepAside(const GameState &state, Animal &animal, float dt)
{
    float dodge = DodgeLanes(state, animal, NPC_DODGE_LOOKAHEAD, false);
    if (dodge == 0.0f) { return; }
    float limit = CANYON_HALF_WIDTH - animal.halfSize.x;
    animal.position.x = std::clamp(animal.position.x + dodge * NPC_DODGE_SPEED * dt, -limit, limit);
}

// 타지 않은 동물: 구간 대기, 넘을 수 없는 장애물 앞에서 멈춤, 통나무 회피, 가젤의 균열 뛰어넘기, 하마의 헤엄.
static void UpdateNpc(GameState &state, Animal &animal, float dt)
{
    if (IsFalling(animal)) // 균열에 빠진 동물은 계속 떨어진다.
    {
        animal.yOffset -= FALL_SPEED * dt;
        return;
    }
    const TrackLeg &leg = state.legs[state.legIndex];
    bool waitingAtEntry = state.legIndex > 0 && state.player.position.z < leg.zStart + FORK_ENTRY_MARGIN;
    if (animal.segment > state.player.checkpoint || waitingAtEntry) // 아직 플레이어가 오지 않은 구간: 제자리 대기.
    {
        animal.waiting = true;
        StepAside(state, animal, dt); // 기다리면서도 마주 달려오는 동물은 옆으로 비켜 선다.
        return;
    }
    float endZ = state.stageLength + 6.0f;
    if (state.legIndex + 1 < state.legCount) { endZ = std::max(animal.position.z, leg.zEnd - FORK_ANIMAL_GAP); }
    bool swimming = InRiver(state, animal); // 강에 들어갈 수 있는 것은 하마뿐이다(다른 동물은 강 앞에서 멈춘다).
    float speed = animal.speed * state.speedScale; // 타지 않은 무리도 같은 시간 배율로 빨라진다.
    if (swimming) { speed *= RIVER_SPEED_SCALE; }
    float nextZ = std::min(animal.position.z + speed * dt, endZ);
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
    // 장애물 앞에 멈춰 기다리는 동안에는 마주 달려오는 동물만 비켜 선다.
    float dodge = DodgeDirection(state, animal, NPC_DODGE_LOOKAHEAD);
    if (dodge != 0.0f && !animal.waiting)
    {
        float limit = CANYON_HALF_WIDTH - animal.halfSize.x;
        animal.position.x = std::clamp(animal.position.x + dodge * NPC_DODGE_SPEED * dt, -limit, limit);
    }
    if (animal.waiting) { StepAside(state, animal, dt); }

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
    // 하마는 물에서 몸이 반쯤 잠긴 채 헤엄친다.
    if (animal.type == AnimalType::Hippo && InRiver(state, animal)) { animal.yOffset = -SWIM_DEPTH; }
}

// 탄 동물: 자동 달리기, A/D 조향, 가젤 도약 높이, 하마 헤엄. 원숭이는 동물 등 위에 앉는다.
static void UpdateMounted(GameState &state, Animal &mount, float dt)
{
    PlayerState &player = state.player;
    float moved = MountSpeed(state, mount) * dt;
    mount.position.z += moved;
    mount.waiting = false;
    AdvanceLegs(mount, moved);

    float limit = CANYON_HALF_WIDTH - mount.halfSize.x;
    float steer = DoingTrick(player) ? 0.0f : player.steerInput; // 묘기 중에는 조향이 먹지 않는다.
    mount.position.x += steer * STEER_RIGHT_SIGN * STEER_SPEED * dt;
    mount.position.x = std::clamp(mount.position.x, -limit, limit);

    // 가젤 도약: 능력 지속 시간 동안 사인 곡선으로 떠오른다.
    mount.yOffset = 0.0f;
    if (player.abilityActive && mount.type == AnimalType::Gazelle)
    {
        float u = 1.0f - player.abilityTimeLeft / ABILITY_DURATION;
        mount.yOffset = LEAP_HEIGHT * std::sin(PI * std::clamp(u, 0.0f, 1.0f));
    }
    // 하마 헤엄: 물 위에서는 반쯤 잠긴다.
    if (mount.type == AnimalType::Hippo && InRiver(state, mount)) { mount.yOffset = -SWIM_DEPTH; }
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
    bool landed = target && !IsFalling(*target) &&
                  HorizontalDistance(carried, target->position) <= JumpRange(state) * JUMP_LAND_SLACK;
    if (!landed)
    {
        ApplyHurt(state, HurtCause::MissedJump);
        return;
    }
    player.mountedAnimalId = target->id;
    player.jumpTargetId = -1;
    // 다른 동물로 갈아탔다(StartJump는 지금 탄 동물을 고르지 않는다): 능력을 새 동물 것으로 바로 쓸 수 있게 초기화한다
    // (사용자 지시 V5). 쿨다운 0, 발동 중이던 능력과 점프 중에 눌러 둔 능력 입력은 지운다(앞 동물에게 한 입력이므로).
    // 피해 뒤 복귀(SpawnHerd)는 이 길을 지나지 않으므로 지금 규칙(쿨다운 유지) 그대로다.
    player.abilityCooldownLeft = 0.0f;
    player.abilityActive = false;
    player.abilityTimeLeft = 0.0f;
    player.bufferedAbilityLeft = 0.0f;
    target->segment = state.legEntryCheckpoint; // 한 번 탄 동물은 내린 뒤에도 그 구간에서 계속 달린다.
    target->waiting = false;
    player.position = RiderPosition(*target);
}

// ── 장애물 규칙표(plan_final.md 4.1): 통과 방식 네 가지 ──

// 도약(균열-가젤): 동물의 중심이 균열 위에 있을 때 도약 중인 가젤만 무사하다.
static bool CheckLeap(GameState &state, const Animal &mount, const Obstacle &crack)
{
    if (!CenterInside(mount, crack)) { return true; }
    if (state.player.abilityActive && mount.type == AnimalType::Gazelle) { return true; }
    ApplyHurt(state, HurtCause::Crack);
    return false;
}

// 돌진(바위-들소): 돌진 중인 들소가 닿으면 바위가 부서지고, 그 밖에는 부딪힌다.
static bool CheckCharge(GameState &state, const Animal &mount, Obstacle &rock)
{
    if (!OverlapXZ(mount.position, mount.halfSize, rock.position, rock.halfSize)) { return true; }
    if (state.player.abilityActive && mount.type == AnimalType::Bison)
    {
        rock.consumed = true;
        rock.breakTime = state.time; // 성공은 알림 없이 소리와 파편 조각으로 알린다(plan_v4).
        return true;
    }
    ApplyHurt(state, HurtCause::Rock);
    return false;
}

// 물 뿌리기(불길-코끼리): 불길은 UseAbility에서 미리 꺼야 한다. 꺼지지 않은 불길에 닿으면 누구든 화상.
static bool CheckSpray(GameState &state, const Animal &mount, const Obstacle &fire)
{
    if (!OverlapXZ(mount.position, mount.halfSize, fire.position, fire.halfSize)) { return true; }
    ApplyHurt(state, HurtCause::Fire);
    return false;
}

// 헤엄(강-하마): 하마는 그대로 건너고(속도·높이는 UpdateMounted), 다른 동물은 물에 닿으면 빠진다.
// 도약으로 물 위에 떠 있는 동안(LOG_CLEAR_HEIGHT 위)은 닿지 않은 것으로 본다.
static bool CheckSwim(GameState &state, const Animal &mount, const Obstacle &river)
{
    if (mount.type == AnimalType::Hippo) { return true; }
    if (!OverlapXZ(mount.position, mount.halfSize, river.position, river.halfSize)) { return true; }
    if (mount.yOffset > LOG_CLEAR_HEIGHT) { return true; }
    ApplyHurt(state, HurtCause::Water);
    return false;
}

// 탄 동물과 장애물의 충돌. 장애물 종류마다 위의 통과 방식 하나로 판정한다.
static void CheckObstacles(GameState &state, Animal &mount)
{
    for (Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.consumed) { continue; } // 부서진 바위·꺼진 불길은 누구나 지난다.
        bool safe = true;
        switch (obstacle.type)
        {
        case ObstacleType::Crack: safe = CheckLeap(state, mount, obstacle); break;
        case ObstacleType::Rock: safe = CheckCharge(state, mount, obstacle); break;
        case ObstacleType::FireWall: safe = CheckSpray(state, mount, obstacle); break;
        case ObstacleType::River: safe = CheckSwim(state, mount, obstacle); break;
        }
        if (!safe) { return; }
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
            continue;
        }
        ApplyHurt(state, HurtCause::Log);
        return;
    }
}

// 탄 동물과 마주 달려오는 동물의 충돌(두 상자가 겹침). 가젤 도약으로 떠 있으면 넘는다. 부딪힌 것은 지나간 것으로 둔다.
static void CheckOncomers(GameState &state, const Animal &mount)
{
    for (Oncomer &oncomer : state.oncomers)
    {
        if (!oncomer.active || oncomer.passed) { continue; }
        if (!OverlapXZ(mount.position, mount.halfSize, oncomer.position, oncomer.halfSize)) { continue; }
        if (mount.yOffset > LOG_CLEAR_HEIGHT) { continue; }
        oncomer.passed = true;
        ApplyHurt(state, HurtCause::Oncoming);
        return;
    }
}

float OncomerWakeDistance(const Oncomer &oncomer, float riderSpeed, float riderHalfZ)
{
    // 부딪히기까지 남은 시간 = (중심 거리 - 두 몸의 반길이) / (탄 동물 빠르기 + 마주 오는 빠르기).
    // 이 시간이 ONCOMER_REACT_TIME이 되는 거리에서 켠다(거리 = 반길이 합 + 시간 × 다가오는 빠르기).
    float distance = oncomer.halfSize.z + riderHalfZ + ONCOMER_REACT_TIME * (riderSpeed + oncomer.speed);
    return std::min(distance, ONCOMER_TRIGGER);
}

// 마주 달려오는 동물: 부딪히기까지 ONCOMER_REACT_TIME 남았을 때(OncomerWakeDistance) 달리기 시작해 -Z로 달린다.
// 자기 빠르기(ONCOMER_SPEED)로 달린다. 플레이어를 지나쳐 ONCOMER_LEAVE_BEHIND만큼 뒤로 가면 사라진다.
static void UpdateOncomers(GameState &state, float dt)
{
    float playerZ = state.player.position.z;
    // 지금 탄 동물의 빠르기(능력·강 포함). 점프 중이면 기본 빠르기로 본다.
    const Animal *mount = state.player.isJumping ? nullptr : FindAnimal(state, state.player.mountedAnimalId);
    float riderSpeed = mount ? MountSpeed(state, *mount) : RIDER_SPEED * state.speedScale;
    float riderHalfZ = mount ? mount->halfSize.z : 1.1f;
    for (Oncomer &oncomer : state.oncomers)
    {
        if (!oncomer.active)
        {
            if (oncomer.passed || oncomer.position.z - playerZ > OncomerWakeDistance(oncomer, riderSpeed, riderHalfZ)) { continue; }
            oncomer.active = true;
            oncomer.activeTime = state.time;
        }
        float moved = oncomer.speed * dt;
        oncomer.position.z -= moved;
        oncomer.legPhase = std::fmod(oncomer.legPhase + moved * 4.0f, 2.0f * PI);
        if (oncomer.position.z < playerZ - oncomer.halfSize.z) { oncomer.passed = true; } // 지나쳤다.
        if (oncomer.position.z < playerZ - ONCOMER_LEAVE_BEHIND)
        {
            oncomer.active = false;
            oncomer.passed = true;
        }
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
        ++player.checkpoint; // 넘은 것은 알림 없이 소리와 효과 조각으로 알린다.
    }
}

// 아기 동물 구조: 험한 길로 들어와 탄 동물이 아기 곁(BABY_RESCUE_RADIUS 안)을 지나가면 구한다.
// 아기를 지나쳤거나 다른 쪽 길로 갔으면 그 판에서는 못 구한다(missed). 피해를 받아도 구한 아기는 그대로다.
static void UpdateBabies(GameState &state, const Animal &mount)
{
    for (int i = 0; i < state.babyCount; ++i)
    {
        Baby &baby = state.babies[i];
        if (baby.rescued || baby.missed || state.legIndex < baby.leg) { continue; }
        if (state.legIndex > baby.leg || state.legs[baby.leg].turn != baby.turn)
        {
            baby.missed = true; // 쉬운 쪽으로 갔거나 이미 다음 구간이다.
            continue;
        }
        if (HorizontalDistance(mount.position, baby.position) <= BABY_RESCUE_RADIUS)
        {
            baby.rescued = true;
            baby.rescueTime = state.time;
            ++state.rescueCount;
        }
        else if (mount.position.z > baby.position.z + BABY_RESCUE_RADIUS) { baby.missed = true; }
    }
}

static void CheckFork(GameState &state, Animal &mount)
{
    if (state.legIndex + 1 >= state.legCount) { return; }
    const TrackLeg &leg = state.legs[state.legIndex];
    if (mount.position.z < leg.zEnd) { return; }

    float side = mount.position.x * STEER_RIGHT_SIGN;
    if (std::abs(side) > FORK_CENTER_HALF)
    {
        EnterNextLeg(state, side < 0.0f ? -1 : 1);
        return;
    }

    // 피해 연출에서는 아직 꺾기 전 구간의 끝에 선다.
    mount.position.z = std::nextafter(leg.zEnd, leg.zStart);
    state.player.position = RiderPosition(mount);
    ApplyHurt(state, HurtCause::Fork);
}

// 피해 연출(추락) 후 체크포인트에서 복귀하거나, 체력이 0이면 실패로 끝낸다. 튜토리얼은 단계 시작 지점으로 돌아간다.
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
    else if (player.hurtCause == HurtCause::Water)
    {
        // 강: 탄 동물과 함께 천천히 가라앉는다.
        player.position.y -= SINK_SPEED * dt;
        if (Animal *mount = FindAnimal(state, player.mountedAnimalId)) { mount->yOffset -= SINK_SPEED * dt; }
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
    if (state.tutorial.active)
    {
        RestartTutorialStep(state); // 튜토리얼: 이 단계의 시작 지점에서 다시, 안내 패널도 다시 연다.
    }
    else if (player.hurtCause == HurtCause::Fork)
    {
        RespawnBeforeFork(state);
    }
    else
    {
        SpawnHerd(state, player.checkpoint); // 가까운 안전 구간에서 탑승 상태로 복귀.
    }
    player.invincibleLeft = INVINCIBLE_TIME;
}

// 앞쪽의 상자 하나(중심, 반크기)를 피하려면 어느 쪽으로 가야 하는가. 피할 필요가 없으면 0.
static float DodgeBox(const Animal &animal, const glm::vec3 &center, const glm::vec3 &half, float lookAhead)
{
    float ahead = center.z - animal.position.z;
    if (ahead < -(half.z + animal.halfSize.z) || ahead > lookAhead) { return 0.0f; }
    float need = half.x + animal.halfSize.x + 0.3f; // 이만큼 떨어져야 스치지 않는다.
    float offset = animal.position.x - center.x;
    if (std::abs(offset) >= need) { return 0.0f; }
    // 가까운 쪽으로 비키되, 그쪽이 절벽에 막혀 있으면 반대쪽으로 간다.
    float direction = offset >= 0.0f ? 1.0f : -1.0f;
    float limit = CANYON_HALF_WIDTH - animal.halfSize.x;
    if (std::abs(center.x + direction * need) > limit) { direction = -direction; }
    return direction;
}

// 앞쪽 상자 하나가 막는 x 구간(동물 중심 기준)을 blocks에 더한다. 내다보는 거리 밖이면 더하지 않는다.
// 동물이 지금 그 구간 안에 있으면 true(피해야 한다).
static bool AddBlock(const Animal &animal, const glm::vec3 &center, const glm::vec3 &half, float lookAhead,
                     std::vector<glm::vec2> &blocks)
{
    float ahead = center.z - animal.position.z;
    if (ahead < -(half.z + animal.halfSize.z) || ahead > lookAhead) { return false; }
    float need = half.x + animal.halfSize.x + 0.3f; // 이만큼 떨어져야 스치지 않는다.
    blocks.push_back({center.x - need, center.x + need});
    return std::abs(animal.position.x - center.x) < need;
}

float DodgeDirection(const GameState &state, const Animal &animal, float lookAhead)
{
    return DodgeLanes(state, animal, lookAhead, true);
}

static float DodgeLanes(const GameState &state, const Animal &animal, float lookAhead, bool withLogs)
{
    // 앞쪽에서 줄을 막는 통나무와 마주 오는 동물의 x 구간을 모두 모은다.
    // 마주 오는 동물은 서로 가까워지는 빠르기가 커서 더 멀리서부터 피한다(서 있는 동안에도 피해 둔다).
    std::vector<glm::vec2> blocks;
    bool inside = false;
    for (const Hazard &hazard : state.hazards)
    {
        if (withLogs && !hazard.broken && AddBlock(animal, hazard.position, hazard.halfSize, lookAhead, blocks)) { inside = true; }
    }
    for (const Oncomer &oncomer : state.oncomers)
    {
        // 서 있는 동물(withLogs = false)은 달려오기 시작한 것만 비켜 선다.
        if (!withLogs && !oncomer.active) { continue; }
        if (!oncomer.passed && AddBlock(animal, oncomer.position, oncomer.halfSize, lookAhead * ONCOMER_DODGE_SCALE, blocks))
        {
            inside = true;
        }
    }
    if (!inside) { return 0.0f; }

    // 모든 구간 밖이면서 절벽 안인 x 가운데 가장 가까운 곳(후보 = 각 구간의 양 끝)으로 간다.
    // 두 마리가 나란히 오는 물결처럼 막힌 구간이 여럿이어도 한 마리를 피하다 다른 마리 앞으로 가지 않는다.
    float limit = CANYON_HALF_WIDTH - animal.halfSize.x;
    float x = animal.position.x;
    float best = 0.0f, bestDistance = 1.0e9f;
    for (const glm::vec2 &block : blocks)
    {
        for (float edge : {block.x, block.y})
        {
            if (std::abs(edge) > limit) { continue; }
            bool free = true;
            for (const glm::vec2 &other : blocks)
            {
                if (edge > other.x + 1.0e-4f && edge < other.y - 1.0e-4f) { free = false; }
            }
            if (free && std::abs(edge - x) < bestDistance)
            {
                bestDistance = std::abs(edge - x);
                best = edge;
            }
        }
    }
    if (bestDistance < 1.0e8f) { return best >= x ? 1.0f : -1.0f; }

    // 빈 곳이 없으면(멀리 있는 것까지 겹쳐 길이 다 막힘) 가장 가까운 것 하나만 피한다.
    for (const Hazard &hazard : state.hazards)
    {
        if (!withLogs || hazard.broken) { continue; }
        float direction = DodgeBox(animal, hazard.position, hazard.halfSize, lookAhead);
        if (direction != 0.0f) { return direction; }
    }
    for (const Oncomer &oncomer : state.oncomers)
    {
        if (oncomer.passed) { continue; }
        float direction = DodgeBox(animal, oncomer.position, oncomer.halfSize, lookAhead * ONCOMER_DODGE_SCALE);
        if (direction != 0.0f) { return direction; }
    }
    return 0.0f;
}

void ApplyHurt(GameState &state, HurtCause cause)
{
    PlayerState &player = state.player;
    bool invincible = player.invincibleLeft > 0.0f;
    // 착지에 실패하면 무적 중에도 다시 태워야 한다. 조작할 동물이 없는 상태로 남겨 두지 않는다.
    bool unmounted = cause == HurtCause::MissedJump && player.mountedAnimalId < 0;
    if (player.respawnTimer > 0.0f || (invincible && !unmounted)) { return; }
    bool practiceFork = cause == HurtCause::Fork && state.playMode == PlayMode::Story && state.stageIndex == 0 && state.legIndex == 0;
    bool practice = state.tutorial.active || practiceFork;
    if (!practice && !invincible) { player.hp = std::max(0, player.hp - 1); }
    state.speedScale = std::max(1.0f, state.speedScale - HURT_SPEED_DROP); // 피해 뒤에는 조금 느려진다(톱니 모양).
    ClearInputBuffer(state);
    player.respawnTimer = RESPAWN_DELAY;
    player.hurtCause = cause;
    player.isJumping = false;
    player.abilityActive = false;
    player.abilityTimeLeft = 0.0f;
    player.trick = Trick::None; // 하던 묘기는 무효.
    player.trickLeft = 0.0f;
    const char *text = "";
    switch (cause)
    {
    case HurtCause::MissedJump: text = "바닥에 떨어졌다"; break;
    case HurtCause::Crack: text = "균열에 빠졌다"; break;
    case HurtCause::Rock: text = "바위에 부딪혔다"; break;
    case HurtCause::Log: text = "통나무에 부딪혔다"; break;
    case HurtCause::Fire: text = "불길에 닿았다"; break;
    case HurtCause::Water: text = "물에 빠졌다"; break;
    case HurtCause::Fork: text = "갈림길 바위에 부딪혔다"; break;
    case HurtCause::Oncoming: text = "마주 오는 애한테 부딪혔다"; break;
    default: return;
    }
    Notify(state, text);
}

void ClearInputBuffer(GameState &state)
{
    state.player.bufferedAbilityLeft = 0.0f;
    state.player.bufferedJumpLeft = 0.0f;
    state.player.bufferedJumpTargetId = -1;
}

static bool CanAcceptInput(const GameState &state)
{
    return state.mode == GameMode::Playing && !state.paused && !state.tutorial.panelOpen &&
           state.player.respawnTimer <= 0.0f;
}


float TrickDuration(Trick trick)
{
    switch (trick)
    {
    case Trick::Tumble: return TUMBLE_TIME;
    case Trick::Dance: return DANCE_TIME;
    default: return 0.0f;
    }
}

int TrickScore(Trick trick)
{
    switch (trick)
    {
    case Trick::Tumble: return TUMBLE_SCORE;
    case Trick::Dance: return DANCE_SCORE;
    default: return 0;
    }
}

int ComputeScore(const GameState &state)
{
    if (state.playMode != PlayMode::Record) { return 0; }
    return static_cast<int>(std::floor(state.distance)) + state.rescueCount * BABY_SCORE + state.trickScore;
}

bool StartTrick(GameState &state, Trick trick)
{
    PlayerState &player = state.player;
    if (trick == Trick::None || !CanAcceptInput(state) || state.tutorial.active) { return false; }
    if (player.isJumping || !FindAnimal(state, player.mountedAnimalId) || player.abilityActive || DoingTrick(player)) { return false; }
    ClearInputBuffer(state); // 묘기 전에 눌러 둔 입력도 묘기가 끝난 뒤 실행되지 않게 한다.
    player.trick = trick;
    player.trickDuration = TrickDuration(trick);
    player.trickLeft = player.trickDuration;
    return true;
}

// 묘기 진행: 시간이 다 되면 끝까지 해낸 것으로 센다(기록 모드는 점수).
static void UpdateTrick(GameState &state, float dt)
{
    PlayerState &player = state.player;
    if (!DoingTrick(player)) { return; }
    player.trickLeft -= dt;
    if (player.trickLeft > 0.0f) { return; }
    ++state.trickCount;
    if (state.playMode == PlayMode::Record) { state.trickScore += TrickScore(player.trick); }
    player.trick = Trick::None;
    player.trickLeft = 0.0f;
}

static bool LandingSoon(const PlayerState &player)
{
    return player.jumpTime + INPUT_BUFFER_TIME >= JUMP_TIME;
}

static bool JumpStaysInLeg(const GameState &state, float originZ, float targetZ)
{
    const TrackLeg &leg = state.legs[state.legIndex];
    if (state.legIndex > 0 && targetZ < leg.zStart) { return false; }
    if (state.legIndex + 1 >= state.legCount) { return true; }
    float lastJumpZ = leg.zEnd - FORK_ANIMAL_GAP;
    return originZ <= lastJumpZ && targetZ <= lastJumpZ;
}

static bool CanReachJumpTarget(GameState &state, const glm::vec3 &origin, const Animal &target)
{
    // 강 전체가 플레이어와 대상 사이에 있으면 캐릭터와 무관하게 건너뛸 수 없다.
    float nearZ = std::min(origin.z, target.position.z), farZ = std::max(origin.z, target.position.z);
    for (const Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type != ObstacleType::River) { continue; }
        if (obstacle.position.z - obstacle.halfSize.z > nearZ && obstacle.position.z + obstacle.halfSize.z < farZ)
        {
            Notify(state, "강 너머로는 못 뛴다", 0.8f);
            return false;
        }
    }
    if (glm::distance(target.position, origin) > JumpRange(state))
    {
        Notify(state, "너무 멀다", 0.8f);
        return false;
    }
    return true;
}

bool StartJump(GameState &state, int targetAnimalId)
{
    if (!CanAcceptInput(state) || DoingTrick(state.player)) { return false; } // 묘기 중의 클릭은 기억하지 않는다.
    PlayerState &player = state.player;
    const Animal *target = FindAnimal(state, targetAnimalId);
    if (!target || target->id == player.mountedAnimalId || target->id == player.jumpTargetId) { return false; }
    if (player.isJumping)
    {
        if (LandingSoon(player) && !IsFalling(*target) && JumpStaysInLeg(state, player.jumpEnd.z, target->position.z) &&
            CanReachJumpTarget(state, player.jumpEnd, *target))
        {
            player.bufferedJumpTargetId = targetAnimalId;
            player.bufferedJumpLeft = INPUT_BUFFER_TIME;
        }
        return false;
    }
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    if (!mount || !JumpStaysInLeg(state, player.position.z, target->position.z) ||
        !CanReachJumpTarget(state, player.position, *target))
    {
        return false;
    }

    player.bufferedJumpLeft = 0.0f;
    player.bufferedJumpTargetId = -1;
    player.isJumping = true;
    player.jumpTargetId = target->id;
    player.jumpTime = 0.0f;
    player.jumpStart = player.position;
    player.jumpCarry = MountSpeed(state, *mount);
    player.jumpEnd = RiderPosition(*target);
    player.mountedAnimalId = -1;
    player.abilityActive = false; // 뛰어내리면 능력은 끊긴다.
    player.abilityTimeLeft = 0.0f;
    return true;
}

// 코끼리 물 뿌리기: 앞쪽 SPRAY_RANGE 안에 있는 꺼지지 않은 불길 장벽을 끈다. 하나라도 껐으면 true.
static bool SprayWater(GameState &state, const Animal &elephant)
{
    bool extinguished = false;
    float nose = elephant.position.z + elephant.halfSize.z; // 코끼리 앞쪽 끝.
    for (Obstacle &obstacle : state.obstacles)
    {
        if (obstacle.type != ObstacleType::FireWall || obstacle.consumed) { continue; }
        float front = obstacle.position.z - obstacle.halfSize.z;
        float back = obstacle.position.z + obstacle.halfSize.z;
        if (back < elephant.position.z || front - nose > SPRAY_RANGE) { continue; } // 지나왔거나 물이 닿지 않는다.
        obstacle.consumed = true;
        obstacle.breakTime = state.time;
        extinguished = true;
    }
    return extinguished;
}

bool UseAbility(GameState &state)
{
    if (!CanAcceptInput(state) || DoingTrick(state.player)) { return false; } // 묘기 중의 Space는 기억하지 않는다.
    PlayerState &player = state.player;
    if (player.isJumping)
    {
        if (LandingSoon(player) && player.abilityCooldownLeft <= INPUT_BUFFER_TIME)
        {
            player.bufferedAbilityLeft = INPUT_BUFFER_TIME;
        }
        return false;
    }
    const Animal *mount = FindAnimal(state, player.mountedAnimalId);
    if (!mount) { return false; }
    if (player.abilityCooldownLeft > 0.0f)
    {
        if (player.abilityCooldownLeft <= INPUT_BUFFER_TIME) { player.bufferedAbilityLeft = INPUT_BUFFER_TIME; }
        else { Notify(state, "아직 못 쓴다", 0.8f); }
        return false;
    }
    player.bufferedAbilityLeft = 0.0f;
    player.abilityActive = true;
    player.abilityTimeLeft = ABILITY_DURATION;
    player.abilityCooldownLeft = ABILITY_COOLDOWN; // 물이 닿지 않아도 쿨다운은 돈다(오사용).
    switch (mount->type)
    {
    case AnimalType::Gazelle: // 도약·돌진·가속은 눈앞의 동작으로 보이므로 알림을 띄우지 않는다.
    case AnimalType::Bison:
    case AnimalType::Hippo: break;
    case AnimalType::Elephant:
        if (!SprayWater(state, *mount)) { Notify(state, "물이 안 닿았다", 0.8f); } // 불길이 꺼지면 알림 없이 연기로 보인다.
        break;
    }
    return true;
}

static void RunBufferedAbility(GameState &state, float dt)
{
    const PlayerState &player = state.player;
    if (!player.isJumping && player.abilityCooldownLeft == 0.0f &&
        player.bufferedAbilityLeft > 0.0f && player.bufferedAbilityLeft + 1.0e-6f >= dt)
    {
        UseAbility(state);
    }
}

static void UpdateInputBuffer(GameState &state, float dt)
{
    PlayerState &player = state.player;
    // 착지했으면 클릭부터 처리한다. 0.15초 경계의 부동소수점 오차만 허용한다.
    if (player.bufferedJumpLeft > 0.0f)
    {
        if (!player.isJumping && player.bufferedJumpLeft + 1.0e-6f >= dt)
        {
            int target = player.bufferedJumpTargetId;
            player.bufferedJumpLeft = 0.0f;
            player.bufferedJumpTargetId = -1;
            StartJump(state, target);
        }
        player.bufferedJumpLeft = std::max(0.0f, player.bufferedJumpLeft - dt);
        if (player.bufferedJumpLeft == 0.0f) { player.bufferedJumpTargetId = -1; }
    }
    player.bufferedAbilityLeft = std::max(0.0f, player.bufferedAbilityLeft - dt);
}

// 1/120초 이하의 짧은 시간 한 번만큼 규칙을 진행한다.
static void UpdateSimulation(GameState &state, float dt)
{
    PlayerState &player = state.player;
    state.time += dt;
    state.noticeLeft = std::max(0.0f, state.noticeLeft - dt);
    // 쿨다운도 무리와 같은 배율로 줄어든다: 빨라져도 장애물 사이 "거리"로 따지면 준비되는 지점이 지금과 같다
    // (균열과 바위 사이 15m처럼 1배에 맞춰 둔 배치가 빨라진 뒤에도 공정하다).
    player.abilityCooldownLeft = std::max(0.0f, player.abilityCooldownLeft - dt * state.speedScale);
    player.invincibleLeft = std::max(0.0f, player.invincibleLeft - dt);

    bool hurting = player.respawnTimer > 0.0f;
    UpdateOncomers(state, dt);
    for (Animal &animal : state.animals)
    {
        if (animal.id != player.mountedAnimalId) { UpdateNpc(state, animal, dt); }
        // 능력 동작(코끼리 코 들기·하마 입 벌리기): 능력 중에는 1로, 끝나면 0으로 일정 빠르기로 다가간다.
        bool posing = animal.id == player.mountedAnimalId && player.abilityActive &&
                      (animal.type == AnimalType::Elephant || animal.type == AnimalType::Hippo);
        animal.abilityPose = Approach(animal.abilityPose, posing ? 1.0f : 0.0f, ABILITY_POSE_SPEED * dt);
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
    // 시간이 지날수록 무리가 빨라진다(피해 연출 중에는 오르지 않는다).
    state.speedScale = std::min(SpeedScaleMax(state), state.speedScale + SPEED_RAMP * dt);

    if (player.isJumping)
    {
        UpdateJump(state, dt);
        if (player.respawnTimer <= 0.0f) { RunBufferedAbility(state, dt); }
    }
    else if (Animal *mount = FindAnimal(state, player.mountedAnimalId))
    {
        RunBufferedAbility(state, dt); // 쿨다운이 이 스텝에서 끝나면 장애물에 닿기 전에 발동한다.
        UpdateTrick(state, dt);
        UpdateMounted(state, *mount, dt);
        CheckObstacles(state, *mount);
        if (player.respawnTimer <= 0.0f) { CheckHazards(state, *mount); }
        if (player.respawnTimer <= 0.0f) { CheckOncomers(state, *mount); }
        if (player.respawnTimer <= 0.0f)
        {
            UpdateCheckpoint(state, *mount);
            UpdateBabies(state, *mount);
            CheckFork(state, *mount);
        }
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
    if (state.playMode == PlayMode::Record)
    {
        float z = std::min(player.position.z, state.stageLength);
        state.distance = std::max(state.distance, state.completedLapDistance + z);
    }
    if (player.respawnTimer <= 0.0f && !player.isJumping && player.position.z >= state.stageLength)
    {
        if (state.playMode == PlayMode::Record) { AdvanceRecordLap(state); }
        else
        {
            state.resultSuccess = true;
            state.mode = GameMode::Result;
        }
    }
    else if (player.respawnTimer <= 0.0f) { UpdateInputBuffer(state, dt); }
    state.score = ComputeScore(state); // 바퀴가 넘어가 거리가 바뀐 뒤에 센다.
}

void StepSimulation(GameState &state, float dt)
{
    // 안내 패널이 떠 있는 동안에는 규칙이 멈춘다(CloseTutorialPanel로 닫으면 다시 움직인다).
    if (state.mode != GameMode::Playing || state.paused || state.tutorial.panelOpen)
    {
        ClearInputBuffer(state);
        return;
    }
    // 큰 dt를 잘게 나눠 반복한다(실습21·23): 한 프레임이 길어도 얇은 균열·통나무를 건너뛰지 않는다.
    int steps = std::max(1, static_cast<int>(std::ceil(dt * SUBSTEP_RATE)));
    float step = dt / static_cast<float>(steps);
    for (int n = 0; n < steps; ++n)
    {
        UpdateSimulation(state, step);
        if (state.mode != GameMode::Playing)
        {
            ClearInputBuffer(state);
            return; // 성공·실패가 정해지면 남은 서브스텝은 버린다.
        }
        UpdateTutorial(state);    // 튜토리얼 단계 조건을 채웠으면 다음 단계(패널 열림).
        CheckFirstMeeting(state); // 처음 보는 장애물이 다가오면 한 번만 안내(패널 열림).
        if (state.tutorial.panelOpen)
        {
            ClearInputBuffer(state);
            return; // 패널이 뜨면 남은 서브스텝은 버린다.
        }
    }
}
