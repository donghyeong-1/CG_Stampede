#include "model/Babies.h"
#include "model/Track.h"
#include "render/Renderer.h"

// 행렬은 모두 단위행렬에서 만든 translate · rotate · scale의 곱이며, 곱셈은 오른쪽부터 정점에 적용된다.
// 아기 동물 4종은 모두 한 마리당 상자 25개 이하를 지킨다(가젤 22, 들소 21, 코끼리 20, 하마 19).

static const glm::vec3 AXIS_X(1.0f, 0.0f, 0.0f), AXIS_Y(0.0f, 1.0f, 0.0f), AXIS_Z(0.0f, 0.0f, 1.0f);
static const glm::vec3 EYE_DARK(0.10f, 0.08f, 0.07f);
static const glm::vec3 CHEEK_PINK(0.95f, 0.56f, 0.58f);
static const glm::vec3 TEAR_BLUE(0.36f, 0.82f, 1.0f);
static const glm::vec3 MOUTH_CRY(0.62f, 0.16f, 0.18f);
static const glm::vec3 MOUTH_SMILE(0.76f, 0.34f, 0.36f);

static std::vector<glm::mat4> *babyBoxRecorder = nullptr;

void SetBabyBoxRecorder(std::vector<glm::mat4> *boxes)
{
    babyBoxRecorder = boxes;
}

static void BabyCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    if (babyBoxRecorder)
    {
        // 오른쪽부터 적용: 크기(S) → 위치(T) → 부모 좌표계.
        babyBoxRecorder->push_back(parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), size));
        return;
    }
    DrawCube(parent, position, size, color);
}

static void BabyGlowCube(const glm::mat4 &parent, const glm::vec3 &position, const glm::vec3 &size, const glm::vec3 &color)
{
    if (babyBoxRecorder)
    {
        // 오른쪽부터 적용: 크기(S) → 위치(T) → 부모 좌표계.
        babyBoxRecorder->push_back(parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), size));
        return;
    }
    DrawGlowCube(parent, position, size, color);
}

// 다리 하나: 관절 피벗(pivot)에서 X축으로 angleDeg만큼 흔들고 아래(-Y)로 뻗는다(실습23 DrawRobot 방식).
static void DrawBabyLeg(const glm::mat4 &body, const glm::vec3 &pivot, float length, float thickness, float angleDeg,
                        const glm::vec3 &color)
{
    // 오른쪽부터 적용: X축 회전(R) → 관절 위치로 이동(T) → 몸통 좌표계.
    glm::mat4 leg = body * glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), glm::radians(angleDeg), AXIS_X);
    BabyCube(leg, {0.0f, -length * 0.5f, 0.0f}, {thickness, length, thickness}, color);
}

// 공통 움직임 계산: 웃을 때는 통통 뛰고 고개를 까딱, 울 때는 주저앉아 들썩이며 고개를 든다.
struct BabyMotion
{
    float bodyY = 0.0f;      // 발바닥에서 몸통 중심까지의 높이.
    float bodyPitch = 0.0f;  // 몸통 앞뒤 기울기(도, 음수 = 앞쪽이 위로).
    float headPitch = 0.0f;  // 머리 앞뒤 기울기(도, 음수 = 고개를 든다).
    float headRoll = 0.0f;   // 머리 좌우 까딱(도, Z축 회전).
    float frontLeg = 0.0f;   // 앞다리 X축 각도(도).
    float backLeg = 0.0f;    // 뒷다리 X축 각도(도).
    float hop = 0.0f;        // 웃을 때 뜀 정도(0~1).
    float sob = 0.0f;        // 울 때 들썩임 정도(0~1).
};

static BabyMotion ComputeBabyMotion(float standBodyY, float sitBodyY, bool happy, float time)
{
    BabyMotion m;
    if (happy)
    {
        m.hop = std::abs(std::sin(time * 7.5f));
        m.bodyY = standBodyY + m.hop * 0.14f;
        m.bodyPitch = -6.0f * m.hop;
        m.headPitch = -4.0f + 5.0f * m.hop;
        m.headRoll = std::sin(time * 4.8f) * 14.0f;
        float kick = std::sin(time * 7.5f) * 24.0f;
        m.frontLeg = -12.0f + kick;
        m.backLeg = 12.0f - kick;
    }
    else
    {
        m.sob = std::abs(std::sin(time * 6.5f));
        m.bodyY = sitBodyY + m.sob * 0.025f;
        m.bodyPitch = -8.0f - m.sob * 3.0f;  // 주저앉아 상체가 살짝 뒤로 기운다.
        m.headPitch = -16.0f - m.sob * 5.0f; // 고개를 들고 운다.
        m.headRoll = std::sin(time * 5.2f) * 4.0f;
        m.frontLeg = -18.0f; // 앞다리로 바닥을 짚는다.
        m.backLeg = -74.0f;  // 뒷다리를 앞으로 접어 주저앉은 모양.
    }
    return m;
}

// 얼굴 표정(눈 2 + 눈물 또는 볼터치 2 + 선택 입 1 = 4~5상자).
static void DrawBabyFace(const glm::mat4 &head, float eyeX, float eyeY, float faceZ, float mouthY, float mouthZ, float mouthW,
                         bool happy, float time, bool drawMouth)
{
    for (float side : {-1.0f, 1.0f})
    {
        if (happy)
        {
            // 웃는 눈(가로 띠)과 분홍 볼터치.
            BabyCube(head, {side * eyeX, eyeY + 0.008f, faceZ}, {0.075f, 0.022f, 0.024f}, EYE_DARK);
            BabyCube(head, {side * (eyeX + 0.012f), eyeY - 0.036f, faceZ - 0.004f}, {0.055f, 0.028f, 0.02f}, CHEEK_PINK);
        }
        else
        {
            // 우는 눈과 번갈아 떨어지는 파란 눈물 상자.
            BabyCube(head, {side * eyeX, eyeY, faceZ}, {0.05f, 0.055f, 0.024f}, EYE_DARK);
            float phase = std::fmod(time * 1.9f + (side > 0.0f ? 0.5f : 0.0f), 1.0f);
            float drop = phase * phase * 0.20f;
            float tearSize = 0.044f * (1.0f - 0.35f * phase);
            float tearX = side * (eyeX + 0.01f + phase * 0.035f);
            float tearY = eyeY - 0.04f - drop;
            float tearZ = faceZ + 0.015f + phase * 0.025f;
            BabyGlowCube(head, {tearX, tearY, tearZ}, {tearSize, tearSize * 1.25f, tearSize}, TEAR_BLUE);
        }
    }
    if (drawMouth)
    {
        if (happy) { BabyCube(head, {0.0f, mouthY, mouthZ}, {mouthW * 0.8f, 0.022f, 0.02f}, MOUTH_SMILE); }
        else { BabyCube(head, {0.0f, mouthY - 0.01f, mouthZ + 0.008f}, {mouthW, 0.072f, 0.03f}, MOUTH_CRY); }
    }
}

// 몸통 부모 행렬: 발바닥 중심에서 bodyY만큼 올리고 앞뒤로 기울인다.
static glm::mat4 BabyBodyModel(const glm::mat4 &parent, const BabyMotion &m)
{
    // 오른쪽부터 적용: 몸통 앞뒤 기울기(R) → 높이만큼 이동(T) → 부모 좌표계.
    return parent * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, m.bodyY, 0.0f)) *
           glm::rotate(glm::mat4(1.0f), glm::radians(m.bodyPitch), AXIS_X);
}

// 머리 부모 행렬: 목/몸통 앞자리로 옮기고 고개 들기(X)와 까딱(Z)을 적용한다.
static glm::mat4 BabyHeadModel(const glm::mat4 &parent, const glm::vec3 &pivot, const BabyMotion &m)
{
    // 오른쪽부터 적용: 좌우 까딱(Rz) → 고개 들기(Rx) → 머리 관절로 이동(T) → 부모 좌표계.
    return parent * glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), glm::radians(m.headPitch), AXIS_X) *
           glm::rotate(glm::mat4(1.0f), glm::radians(m.headRoll), AXIS_Z);
}

// ── 1. 아기 가젤 (22상자, 서 있을 때 높이 약 0.74m) ──
static void DrawBabyGazelle(const glm::mat4 &parent, bool happy, float time)
{
    const glm::vec3 coat(0.90f, 0.68f, 0.36f), dark(0.36f, 0.22f, 0.12f);
    const glm::vec3 cream(0.97f, 0.93f, 0.84f), horn(0.28f, 0.22f, 0.18f);
    const float legLen = 0.24f, legThick = 0.065f;
    const BabyMotion m = ComputeBabyMotion(legLen + 0.11f, 0.18f, happy, time);
    const glm::mat4 body = BabyBodyModel(parent, m);

    BabyCube(body, {0.0f, 0.0f, 0.0f}, {0.24f, 0.22f, 0.38f}, coat);            // 몸통(1)
    BabyCube(body, {0.0f, 0.01f, -0.20f}, {0.19f, 0.14f, 0.04f}, cream);        // 흰 엉덩이(2)
    BabyCube(body, {0.0f, 0.07f, -0.23f}, {0.05f, 0.11f, 0.05f}, dark);         // 꼬리(3)
    for (float side : {-1.0f, 1.0f})                                            // 옆구리 줄무늬(4~5)
    {
        BabyCube(body, {side * 0.125f, -0.02f, 0.0f}, {0.018f, 0.05f, 0.28f}, dark);
    }

    // 짧은 목(6) → 큰 머리(7) → 주둥이·코(8~9) → 큰 귀(10~11) → 작은 뿔 싹(12~13)
    // 오른쪽부터 적용: 앞으로 22도 기울이고(R) → 몸통 앞 위쪽으로 이동(T) → 몸통 좌표계.
    glm::mat4 neck = body * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.09f, 0.15f)) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(22.0f), AXIS_X);
    BabyCube(neck, {0.0f, 0.08f, 0.0f}, {0.12f, 0.18f, 0.12f}, coat);

    // 목 기울기만큼 되돌린 위에 고개 들기·까딱을 얹는다.
    BabyMotion headM = m;
    headM.headPitch -= 22.0f;
    const glm::mat4 head = BabyHeadModel(neck, {0.0f, 0.17f, 0.01f}, headM);
    BabyCube(head, {0.0f, 0.08f, 0.03f}, {0.25f, 0.24f, 0.26f}, coat);          // 큰 머리
    BabyCube(head, {0.0f, 0.03f, 0.17f}, {0.15f, 0.11f, 0.11f}, cream);         // 짧은 주둥이
    BabyCube(head, {0.0f, 0.06f, 0.23f}, {0.075f, 0.05f, 0.03f}, dark);         // 코
    for (float side : {-1.0f, 1.0f})
    {
        // 오른쪽부터 적용: 귀를 바깥으로 눕히고(Rz) → 머리 옆 위로 이동(T) → 머리 좌표계.
        glm::mat4 ear = head * glm::translate(glm::mat4(1.0f), glm::vec3(side * 0.13f, 0.18f, -0.03f)) *
                        glm::rotate(glm::mat4(1.0f), glm::radians(-side * (happy ? 24.0f : 42.0f)), AXIS_Z);
        BabyCube(ear, {side * 0.04f, 0.04f, 0.0f}, {0.09f, 0.12f, 0.035f}, coat);
        // 작은 뿔 싹: 오른쪽부터 적용 — 뒤로 15도 젖히고(Rx) → 머리 위로 이동(T) → 머리 좌표계.
        glm::mat4 hornM = head * glm::translate(glm::mat4(1.0f), glm::vec3(side * 0.06f, 0.20f, 0.01f)) *
                          glm::rotate(glm::mat4(1.0f), glm::radians(-15.0f), AXIS_X);
        BabyCube(hornM, {0.0f, 0.045f, 0.0f}, {0.036f, 0.09f, 0.036f}, horn);
    }
    DrawBabyFace(head, 0.078f, 0.11f, 0.165f, 0.00f, 0.22f, 0.085f, happy, time, true); // 표정(14~18)

    // 짧은 네 다리(19~22)
    DrawBabyLeg(body, {-0.085f, -0.09f, 0.13f}, legLen, legThick, m.frontLeg, coat);
    DrawBabyLeg(body, {0.085f, -0.09f, 0.13f}, legLen, legThick, happy ? -m.frontLeg : m.frontLeg, coat);
    DrawBabyLeg(body, {-0.085f, -0.09f, -0.13f}, legLen, legThick, m.backLeg, coat);
    DrawBabyLeg(body, {0.085f, -0.09f, -0.13f}, legLen, legThick, happy ? -m.backLeg : m.backLeg, coat);
}

// ── 2. 아기 들소 (21상자, 서 있을 때 높이 약 0.69m) ──
static void DrawBabyBison(const glm::mat4 &parent, bool happy, float time)
{
    const glm::vec3 backTop(0.88f, 0.72f, 0.52f), coat(0.46f, 0.29f, 0.18f);
    const glm::vec3 mane(0.20f, 0.13f, 0.09f), dark(0.11f, 0.07f, 0.05f), horn(0.96f, 0.92f, 0.82f);
    const float legLen = 0.18f, legThick = 0.10f;
    const BabyMotion m = ComputeBabyMotion(legLen + 0.13f, 0.17f, happy, time);
    const glm::mat4 body = BabyBodyModel(parent, m);

    BabyCube(body, {0.0f, -0.02f, 0.0f}, {0.34f, 0.22f, 0.44f}, coat);          // 몸통(1)
    BabyCube(body, {0.0f, 0.11f, 0.0f}, {0.34f, 0.08f, 0.44f}, backTop);        // 밝은 등 띠(2)
    BabyCube(body, {0.0f, 0.17f, 0.10f}, {0.33f, 0.12f, 0.22f}, mane);          // 복슬한 어깨 혹(3)
    BabyCube(body, {0.0f, 0.02f, -0.24f}, {0.05f, 0.15f, 0.05f}, dark);         // 꼬리(4)

    // 큰 복슬 머리(5) + 정수리 밝은 털(6) + 주둥이·코(7~8) + 귀(9~10) + 작은 뿔 싹(11~12)
    const glm::mat4 head = BabyHeadModel(body, {0.0f, 0.06f, 0.22f}, m);
    BabyCube(head, {0.0f, 0.08f, 0.08f}, {0.36f, 0.34f, 0.30f}, mane);
    BabyCube(head, {0.0f, 0.25f, 0.07f}, {0.26f, 0.06f, 0.22f}, backTop);
    BabyCube(head, {0.0f, -0.01f, 0.24f}, {0.20f, 0.12f, 0.06f}, coat);
    BabyCube(head, {0.0f, 0.01f, 0.275f}, {0.13f, 0.06f, 0.03f}, dark);
    for (float side : {-1.0f, 1.0f})
    {
        BabyCube(head, {side * 0.21f, 0.12f, 0.05f}, {0.08f, 0.06f, 0.045f}, coat); // 귀
        BabyCube(head, {side * 0.15f, 0.24f, 0.07f}, {0.055f, 0.09f, 0.055f}, horn); // 작은 뿔
    }
    DrawBabyFace(head, 0.105f, 0.10f, 0.235f, -0.05f, 0.27f, 0.10f, happy, time, true); // 표정(13~17)

    // 짧고 굵은 네 다리(18~21)
    DrawBabyLeg(body, {-0.115f, -0.10f, 0.14f}, legLen, legThick, m.frontLeg, dark);
    DrawBabyLeg(body, {0.115f, -0.10f, 0.14f}, legLen, legThick, happy ? -m.frontLeg : m.frontLeg, dark);
    DrawBabyLeg(body, {-0.115f, -0.10f, -0.14f}, legLen, legThick, m.backLeg, dark);
    DrawBabyLeg(body, {0.115f, -0.10f, -0.14f}, legLen, legThick, happy ? -m.backLeg : m.backLeg, dark);
}

// ── 3. 아기 코끼리 (20상자, 서 있을 때 높이 약 0.77m) ──
static void DrawBabyElephant(const glm::mat4 &parent, bool happy, float time)
{
    const glm::vec3 skin(0.62f, 0.62f, 0.66f), top(0.76f, 0.75f, 0.77f);
    const glm::vec3 dark(0.38f, 0.37f, 0.41f), inner(0.78f, 0.58f, 0.60f);
    const float legLen = 0.22f, legThick = 0.12f;
    const BabyMotion m = ComputeBabyMotion(legLen + 0.15f, 0.20f, happy, time);
    const glm::mat4 body = BabyBodyModel(parent, m);

    BabyCube(body, {0.0f, -0.02f, 0.0f}, {0.38f, 0.26f, 0.48f}, skin);          // 통통한 몸통(1)
    BabyCube(body, {0.0f, 0.13f, 0.0f}, {0.36f, 0.08f, 0.44f}, top);            // 밝은 등(2)
    BabyCube(body, {0.0f, 0.02f, -0.25f}, {0.045f, 0.17f, 0.045f}, dark);       // 꼬리(3)

    // 아주 큰 둥근 머리(4) + 정수리(5) + 펄럭이는 큰 귀(6~9) + 2마디 짧은 코(10~11)
    const glm::mat4 head = BabyHeadModel(body, {0.0f, 0.09f, 0.23f}, m);
    BabyCube(head, {0.0f, 0.10f, 0.08f}, {0.40f, 0.36f, 0.36f}, skin);
    BabyCube(head, {0.0f, 0.29f, 0.07f}, {0.30f, 0.07f, 0.28f}, top);
    const float earFlap = happy ? (26.0f + 16.0f * std::sin(time * 9.0f)) : (18.0f + 6.0f * m.sob);
    for (float side : {-1.0f, 1.0f})
    {
        // 오른쪽부터 적용: Y축으로 펄럭이고(Ry) → 머리 옆면으로 이동(T) → 머리 좌표계.
        glm::mat4 ear = head * glm::translate(glm::mat4(1.0f), glm::vec3(side * 0.20f, 0.10f, 0.06f)) *
                        glm::rotate(glm::mat4(1.0f), glm::radians(-side * earFlap), AXIS_Y);
        BabyCube(ear, {side * 0.025f, -0.02f, -0.11f}, {0.05f, 0.31f, 0.25f}, dark);
        BabyCube(ear, {side * 0.052f, -0.02f, -0.11f}, {0.018f, 0.23f, 0.18f}, inner);
    }

    // 2마디 아기 코: 울 때는 위로 살짝 말아 입이 보이게 하고, 웃을 때는 신나게 흔든다.
    float trunkBaseAngle = happy ? (-22.0f + std::sin(time * 7.5f) * 16.0f) : (-62.0f - m.sob * 10.0f);
    float trunkTipAngle = happy ? (-26.0f + std::sin(time * 7.5f + 0.8f) * 18.0f) : (-28.0f);
    // 오른쪽부터 적용: 1마디 굽히기(Rx) → 머리 앞쪽으로 이동(T) → 머리 좌표계.
    glm::mat4 trunk0 = head * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.07f, 0.25f)) *
                       glm::rotate(glm::mat4(1.0f), glm::radians(trunkBaseAngle), AXIS_X);
    BabyCube(trunk0, {0.0f, -0.085f, 0.0f}, {0.105f, 0.17f, 0.105f}, skin * 0.92f);
    // 오른쪽부터 적용: 2마디 굽히기(Rx) → 1마디 끝으로 이동(T) → 1마디 좌표계.
    glm::mat4 trunk1 = trunk0 * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.16f, 0.0f)) *
                       glm::rotate(glm::mat4(1.0f), glm::radians(trunkTipAngle), AXIS_X);
    BabyCube(trunk1, {0.0f, -0.07f, 0.0f}, {0.08f, 0.14f, 0.08f}, dark);

    DrawBabyFace(head, 0.125f, 0.14f, 0.265f, -0.04f, 0.265f, 0.11f, happy, time, true); // 표정(12~16)

    // 짧은 기둥 다리 4개(17~20)
    DrawBabyLeg(body, {-0.125f, -0.12f, 0.15f}, legLen, legThick, m.frontLeg, dark);
    DrawBabyLeg(body, {0.125f, -0.12f, 0.15f}, legLen, legThick, happy ? -m.frontLeg : m.frontLeg, dark);
    DrawBabyLeg(body, {-0.125f, -0.12f, -0.15f}, legLen, legThick, m.backLeg, dark);
    DrawBabyLeg(body, {0.125f, -0.12f, -0.15f}, legLen, legThick, happy ? -m.backLeg : m.backLeg, dark);
}

// ── 4. 아기 하마 (19상자, 서 있을 때 높이 약 0.62m) ──
static void DrawBabyHippo(const glm::mat4 &parent, bool happy, float time)
{
    const glm::vec3 skin(0.58f, 0.48f, 0.60f), dark(0.42f, 0.34f, 0.44f);
    const glm::vec3 belly(0.80f, 0.58f, 0.63f), mouth(0.88f, 0.44f, 0.50f);
    const float legLen = 0.14f, legThick = 0.11f;
    const BabyMotion m = ComputeBabyMotion(legLen + 0.13f, 0.15f, happy, time);
    const glm::mat4 body = BabyBodyModel(parent, m);

    BabyCube(body, {0.0f, 0.0f, 0.0f}, {0.36f, 0.26f, 0.46f}, skin);            // 통통한 몸통(1)
    BabyCube(body, {0.0f, -0.13f, 0.0f}, {0.30f, 0.055f, 0.38f}, belly);        // 분홍 배(2)
    BabyCube(body, {0.0f, 0.03f, -0.24f}, {0.055f, 0.10f, 0.055f}, dark);       // 짧은 꼬리(3)

    // 큰 머리(4) + 넓은 주둥이(5) + 작은 귀(6~7) + 콧구멍(8~9) + 여닫히는 아래턱(10~11)
    BabyMotion hippoM = m;
    if (!happy) { hippoM.headPitch = -10.0f - m.sob * 4.0f; } // 주둥이가 눈을 가리지 않게 고개 각도를 적당히.
    const glm::mat4 head = BabyHeadModel(body, {0.0f, 0.07f, 0.22f}, hippoM);
    BabyCube(head, {0.0f, 0.11f, 0.04f}, {0.36f, 0.29f, 0.24f}, skin);
    BabyCube(head, {0.0f, 0.02f, 0.22f}, {0.38f, 0.15f, 0.21f}, skin * 1.03f);
    for (float side : {-1.0f, 1.0f})
    {
        BabyCube(head, {side * 0.14f, 0.27f, 0.01f}, {0.07f, 0.08f, 0.05f}, dark);         // 작은 둥근 귀
        BabyCube(head, {side * 0.09f, 0.10f, 0.27f}, {0.055f, 0.024f, 0.045f}, EYE_DARK); // 콧구멍
    }
    // 아래턱: 울 때는 32도 벌려 분홍 입속을 보여 준다.
    float jawOpen = happy ? 4.0f : (30.0f + 8.0f * m.sob);
    // 오른쪽부터 적용: 턱 벌리기(Rx) → 머리 아래 턱 경첩으로 이동(T) → 머리 좌표계.
    glm::mat4 jaw = head * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.05f, 0.11f)) *
                    glm::rotate(glm::mat4(1.0f), glm::radians(jawOpen), AXIS_X);
    BabyCube(jaw, {0.0f, -0.045f, 0.11f}, {0.34f, 0.085f, 0.21f}, skin);
    BabyCube(jaw, {0.0f, 0.005f, 0.11f}, {0.26f, 0.025f, 0.16f}, mouth);

    // 눈은 넓은 주둥이 위쪽에 높여 앞에서도 잘 보이게 한다.
    DrawBabyFace(head, 0.115f, 0.185f, 0.17f, 0.0f, 0.0f, 0.0f, happy, time, false); // 눈·눈물/볼터치(12~15)

    // 아주 짧은 네 다리(16~19)
    DrawBabyLeg(body, {-0.12f, -0.10f, 0.14f}, legLen, legThick, m.frontLeg, dark);
    DrawBabyLeg(body, {0.12f, -0.10f, 0.14f}, legLen, legThick, happy ? -m.frontLeg : m.frontLeg, dark);
    DrawBabyLeg(body, {-0.12f, -0.10f, -0.14f}, legLen, legThick, m.backLeg, dark);
    DrawBabyLeg(body, {0.12f, -0.10f, -0.14f}, legLen, legThick, happy ? -m.backLeg : m.backLeg, dark);
}

void DrawBaby(const glm::mat4 &parent, AnimalType type, bool happy, float time)
{
    switch (type)
    {
    case AnimalType::Gazelle: DrawBabyGazelle(parent, happy, time); break;
    case AnimalType::Bison: DrawBabyBison(parent, happy, time); break;
    case AnimalType::Elephant: DrawBabyElephant(parent, happy, time); break;
    case AnimalType::Hippo: DrawBabyHippo(parent, happy, time); break;
    }
}

// 2번 항목에서 길가·탑승 아기 그리기를 채운다.
void DrawBabies(const GameState &, float) {}
