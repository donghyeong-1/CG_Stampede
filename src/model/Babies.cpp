#include "model/Babies.h"
#include "logic/Camera.h"
#include "model/Track.h"
#include "render/Renderer.h"

// 행렬은 모두 단위행렬에서 만든 translate · rotate · scale의 곱이며, 곱셈은 오른쪽부터 정점에 적용된다.
// 아기 동물 9종은 모두 한 마리당 상자 25개 이하를 지킨다(가장 많은 것 24개. --tracktest가 센다).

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

// ── 5. 아기 사자 (서 있을 때 높이 약 0.68m) ──
// 특징: 머리 둘레의 갈기 싹(상자 6개, 짙은 색과 밝은 색을 번갈아), 꼬리 끝의 술.
static void DrawBabyLion(const glm::mat4 &parent, bool happy, float time)
{
    const glm::vec3 coat(0.88f, 0.66f, 0.32f), mane(0.72f, 0.38f, 0.14f), maneDark(0.55f, 0.27f, 0.10f);
    const glm::vec3 cream(0.98f, 0.90f, 0.72f), nose(0.42f, 0.20f, 0.16f);
    const float legLen = 0.20f, legThick = 0.10f;
    const BabyMotion m = ComputeBabyMotion(legLen + 0.12f, 0.17f, happy, time);
    const glm::mat4 body = BabyBodyModel(parent, m);

    BabyCube(body, {0.0f, 0.0f, 0.0f}, {0.30f, 0.22f, 0.42f}, coat);            // 몸통(1)
    BabyCube(body, {0.0f, 0.06f, -0.27f}, {0.04f, 0.04f, 0.14f}, coat);         // 꼬리(2)
    BabyCube(body, {0.0f, 0.06f, -0.36f}, {0.08f, 0.08f, 0.08f}, maneDark);     // 꼬리 끝 술(3)

    // 머리(4) + 갈기 싹 6개(5~10) + 둥근 귀(11~12) + 주둥이·코(13~14)
    const glm::mat4 head = BabyHeadModel(body, {0.0f, 0.08f, 0.22f}, m);
    BabyCube(head, {0.0f, 0.08f, 0.06f}, {0.30f, 0.28f, 0.26f}, coat);
    BabyCube(head, {0.0f, 0.25f, 0.0f}, {0.30f, 0.08f, 0.22f}, mane);           // 정수리
    BabyCube(head, {0.0f, -0.08f, 0.02f}, {0.30f, 0.07f, 0.20f}, maneDark);     // 턱 아래
    for (float side : {-1.0f, 1.0f})
    {
        BabyCube(head, {side * 0.18f, 0.08f, 0.0f}, {0.08f, 0.30f, 0.22f}, maneDark); // 옆
        BabyCube(head, {side * 0.16f, 0.23f, 0.0f}, {0.10f, 0.10f, 0.20f}, mane);     // 위 모서리
        BabyCube(head, {side * 0.11f, 0.28f, 0.10f}, {0.08f, 0.08f, 0.04f}, coat);    // 둥근 귀
    }
    BabyCube(head, {0.0f, 0.01f, 0.20f}, {0.15f, 0.10f, 0.06f}, cream);
    BabyCube(head, {0.0f, 0.05f, 0.235f}, {0.06f, 0.035f, 0.02f}, nose);
    DrawBabyFace(head, 0.08f, 0.12f, 0.195f, -0.03f, 0.235f, 0.08f, happy, time, true); // 표정(15~19)

    // 네 다리(20~23)
    DrawBabyLeg(body, {-0.10f, -0.09f, 0.14f}, legLen, legThick, m.frontLeg, coat);
    DrawBabyLeg(body, {0.10f, -0.09f, 0.14f}, legLen, legThick, happy ? -m.frontLeg : m.frontLeg, coat);
    DrawBabyLeg(body, {-0.10f, -0.09f, -0.14f}, legLen, legThick, m.backLeg, coat);
    DrawBabyLeg(body, {0.10f, -0.09f, -0.14f}, legLen, legThick, happy ? -m.backLeg : m.backLeg, coat);
}

// ── 6. 아기 얼룩말 (서 있을 때 높이 약 0.74m) ──
// 특징: 몸통을 감는 검은 줄무늬 상자 3개와 목 줄무늬, 이마 줄, 목과 정수리의 검은 갈기, 짙은 회색 주둥이.
static void DrawBabyZebra(const glm::mat4 &parent, bool happy, float time)
{
    const glm::vec3 white(0.95f, 0.94f, 0.90f), black(0.12f, 0.11f, 0.12f), muzzle(0.32f, 0.30f, 0.33f);
    const float legLen = 0.24f, legThick = 0.065f;
    const BabyMotion m = ComputeBabyMotion(legLen + 0.11f, 0.18f, happy, time);
    const glm::mat4 body = BabyBodyModel(parent, m);

    BabyCube(body, {0.0f, 0.0f, 0.0f}, {0.26f, 0.22f, 0.40f}, white);           // 몸통(1)
    for (float z : {-0.11f, 0.0f, 0.11f})                                      // 몸통을 감는 줄무늬(2~4)
    {
        BabyCube(body, {0.0f, 0.005f, z}, {0.27f, 0.225f, 0.05f}, black);
    }
    BabyCube(body, {0.0f, 0.05f, -0.23f}, {0.04f, 0.12f, 0.04f}, black);        // 꼬리(5)

    // 목(6) + 목 갈기(7) → 머리(8) + 이마 줄(9) + 주둥이(10) + 정수리 갈기(11) + 귀(12~13)
    // 오른쪽부터 적용: 앞으로 22도 기울이고(R) → 몸통 앞 위쪽으로 이동(T) → 몸통 좌표계.
    glm::mat4 neck = body * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.09f, 0.15f)) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(22.0f), AXIS_X);
    BabyCube(neck, {0.0f, 0.08f, 0.0f}, {0.12f, 0.18f, 0.12f}, white);
    BabyCube(neck, {0.0f, 0.09f, -0.065f}, {0.04f, 0.18f, 0.03f}, black);
    BabyCube(neck, {0.0f, 0.06f, 0.0f}, {0.125f, 0.035f, 0.125f}, black); // 목을 감는 줄무늬(앞에서도 보인다)
    BabyMotion headM = m;
    headM.headPitch -= 22.0f; // 목 기울기만큼 되돌린다.
    const glm::mat4 head = BabyHeadModel(neck, {0.0f, 0.17f, 0.01f}, headM);
    BabyCube(head, {0.0f, 0.08f, 0.03f}, {0.22f, 0.22f, 0.26f}, white);
    BabyCube(head, {0.0f, 0.15f, 0.035f}, {0.23f, 0.04f, 0.20f}, black);
    BabyCube(head, {0.0f, 0.02f, 0.18f}, {0.14f, 0.10f, 0.10f}, muzzle);
    BabyCube(head, {0.0f, 0.22f, -0.02f}, {0.05f, 0.08f, 0.16f}, black);
    for (float side : {-1.0f, 1.0f})
    {
        // 오른쪽부터 적용: 귀를 바깥으로 눕히고(Rz) → 머리 옆 위로 이동(T) → 머리 좌표계.
        glm::mat4 ear = head * glm::translate(glm::mat4(1.0f), glm::vec3(side * 0.09f, 0.19f, -0.02f)) *
                        glm::rotate(glm::mat4(1.0f), glm::radians(-side * (happy ? 18.0f : 38.0f)), AXIS_Z);
        BabyCube(ear, {0.0f, 0.05f, 0.0f}, {0.06f, 0.11f, 0.03f}, white);
    }
    DrawBabyFace(head, 0.07f, 0.11f, 0.165f, 0.0f, 0.235f, 0.07f, happy, time, true); // 표정(14~18)

    // 가는 네 다리(19~22)
    DrawBabyLeg(body, {-0.085f, -0.09f, 0.13f}, legLen, legThick, m.frontLeg, white);
    DrawBabyLeg(body, {0.085f, -0.09f, 0.13f}, legLen, legThick, happy ? -m.frontLeg : m.frontLeg, white);
    DrawBabyLeg(body, {-0.085f, -0.09f, -0.13f}, legLen, legThick, m.backLeg, white);
    DrawBabyLeg(body, {0.085f, -0.09f, -0.13f}, legLen, legThick, happy ? -m.backLeg : m.backLeg, white);
}

// ── 7. 아기 기린 (서 있을 때 높이 약 0.98m) ──
// 특징: 긴 목, 노란 몸의 갈색 얼룩 상자, 머리 위 뿔 두 개(끝이 짙은 혹).
static void DrawBabyGiraffe(const glm::mat4 &parent, bool happy, float time)
{
    const glm::vec3 coat(0.95f, 0.78f, 0.38f), spot(0.60f, 0.36f, 0.16f), cream(0.98f, 0.92f, 0.76f), knob(0.36f, 0.22f, 0.12f);
    const float legLen = 0.27f, legThick = 0.07f;
    const BabyMotion m = ComputeBabyMotion(legLen + 0.12f, 0.20f, happy, time);
    const glm::mat4 body = BabyBodyModel(parent, m);

    BabyCube(body, {0.0f, 0.0f, 0.0f}, {0.26f, 0.24f, 0.36f}, coat);            // 몸통(1)
    for (float side : {-1.0f, 1.0f})                                            // 옆구리 얼룩(2~3)
    {
        BabyCube(body, {side * 0.131f, 0.02f, 0.05f}, {0.01f, 0.09f, 0.11f}, spot);
    }
    BabyCube(body, {0.0f, 0.121f, -0.07f}, {0.12f, 0.01f, 0.11f}, spot);        // 등 얼룩(4)
    BabyCube(body, {0.0f, 0.04f, -0.20f}, {0.035f, 0.14f, 0.035f}, knob);       // 꼬리(5)

    // 긴 목(6) + 목 얼룩(7) → 머리(8) + 주둥이(9) + 뿔 두 개와 혹(10~13) + 옆으로 누운 귀(14~15)
    // 오른쪽부터 적용: 앞으로 15도 기울이고(R) → 몸통 앞 위쪽으로 이동(T) → 몸통 좌표계.
    glm::mat4 neck = body * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.10f, 0.13f)) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(15.0f), AXIS_X);
    BabyCube(neck, {0.0f, 0.15f, 0.0f}, {0.11f, 0.32f, 0.11f}, coat);
    BabyCube(neck, {0.0f, 0.17f, 0.056f}, {0.06f, 0.07f, 0.01f}, spot);
    BabyMotion headM = m;
    headM.headPitch -= 15.0f;
    const glm::mat4 head = BabyHeadModel(neck, {0.0f, 0.30f, 0.01f}, headM);
    BabyCube(head, {0.0f, 0.06f, 0.04f}, {0.19f, 0.18f, 0.24f}, coat);
    BabyCube(head, {0.0f, 0.0f, 0.17f}, {0.13f, 0.10f, 0.10f}, cream);
    for (float side : {-1.0f, 1.0f})
    {
        BabyCube(head, {side * 0.05f, 0.19f, 0.0f}, {0.03f, 0.09f, 0.03f}, coat);
        BabyCube(head, {side * 0.05f, 0.245f, 0.0f}, {0.05f, 0.04f, 0.05f}, knob);
        BabyCube(head, {side * 0.12f, 0.11f, -0.02f}, {0.08f, 0.035f, 0.05f}, coat);
    }
    DrawBabyFace(head, 0.065f, 0.09f, 0.161f, -0.015f, 0.222f, 0.07f, happy, time, true); // 표정(16~20)

    // 긴 네 다리(21~24)
    DrawBabyLeg(body, {-0.09f, -0.10f, 0.12f}, legLen, legThick, m.frontLeg, coat);
    DrawBabyLeg(body, {0.09f, -0.10f, 0.12f}, legLen, legThick, happy ? -m.frontLeg : m.frontLeg, coat);
    DrawBabyLeg(body, {-0.09f, -0.10f, -0.12f}, legLen, legThick, m.backLeg, coat);
    DrawBabyLeg(body, {0.09f, -0.10f, -0.12f}, legLen, legThick, happy ? -m.backLeg : m.backLeg, coat);
}

// ── 8. 아기 코뿔소 (서 있을 때 높이 약 0.60m) ──
// 특징: 통통한 회색 몸, 주둥이 위의 크고 밝은 뿔(+ 뒤의 작은 뿔).
static void DrawBabyRhino(const glm::mat4 &parent, bool happy, float time)
{
    const glm::vec3 skin(0.60f, 0.60f, 0.58f), top(0.70f, 0.70f, 0.67f), dark(0.42f, 0.42f, 0.40f), horn(0.96f, 0.92f, 0.82f);
    const float legLen = 0.15f, legThick = 0.12f;
    const BabyMotion m = ComputeBabyMotion(legLen + 0.14f, 0.15f, happy, time);
    const glm::mat4 body = BabyBodyModel(parent, m);

    BabyCube(body, {0.0f, -0.01f, 0.0f}, {0.38f, 0.26f, 0.48f}, skin);         // 통통한 몸통(1)
    BabyCube(body, {0.0f, 0.125f, 0.0f}, {0.34f, 0.04f, 0.40f}, top);           // 밝은 등(2)
    BabyCube(body, {0.0f, 0.03f, -0.25f}, {0.04f, 0.10f, 0.04f}, dark);         // 꼬리(3)

    // 머리(4) + 넓은 주둥이(5) + 큰 뿔(6) + 작은 뿔(7) + 귀(8~9)
    const glm::mat4 head = BabyHeadModel(body, {0.0f, 0.05f, 0.23f}, m);
    BabyCube(head, {0.0f, 0.07f, 0.06f}, {0.30f, 0.24f, 0.26f}, skin);
    BabyCube(head, {0.0f, 0.0f, 0.22f}, {0.24f, 0.15f, 0.14f}, skin * 1.05f);
    // 오른쪽부터 적용: 뿔을 뒤로 20도 젖히고(Rx) → 주둥이 위로 이동(T) → 머리 좌표계.
    glm::mat4 hornM = head * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.07f, 0.25f)) *
                      glm::rotate(glm::mat4(1.0f), glm::radians(-20.0f), AXIS_X);
    BabyCube(hornM, {0.0f, 0.08f, 0.0f}, {0.075f, 0.16f, 0.075f}, horn);
    BabyCube(head, {0.0f, 0.215f, 0.14f}, {0.05f, 0.07f, 0.05f}, horn);
    for (float side : {-1.0f, 1.0f})
    {
        BabyCube(head, {side * 0.11f, 0.22f, 0.0f}, {0.05f, 0.08f, 0.04f}, dark);
    }
    DrawBabyFace(head, 0.10f, 0.13f, 0.191f, -0.04f, 0.292f, 0.09f, happy, time, true); // 표정(10~14)

    // 짧고 굵은 네 다리(15~18)
    DrawBabyLeg(body, {-0.12f, -0.10f, 0.15f}, legLen, legThick, m.frontLeg, dark);
    DrawBabyLeg(body, {0.12f, -0.10f, 0.15f}, legLen, legThick, happy ? -m.frontLeg : m.frontLeg, dark);
    DrawBabyLeg(body, {-0.12f, -0.10f, -0.15f}, legLen, legThick, m.backLeg, dark);
    DrawBabyLeg(body, {0.12f, -0.10f, -0.15f}, legLen, legThick, happy ? -m.backLeg : m.backLeg, dark);
}

// ── 9. 아기 미어캣 (서 있을 때 높이 약 0.62m) ──
// 특징: 두 발로 곧게 서고(몸통이 세로), 눈 둘레가 검고, 꼬리를 땅에 대 세 발처럼 버틴다. 앞발은 가슴 앞에 모은다.
static void DrawBabyMeerkat(const glm::mat4 &parent, bool happy, float time)
{
    const glm::vec3 fur(0.84f, 0.70f, 0.50f), light(0.95f, 0.87f, 0.72f), dark(0.36f, 0.26f, 0.18f);
    const float legLen = 0.12f, legThick = 0.06f;
    const BabyMotion m = ComputeBabyMotion(legLen + 0.16f, 0.14f, happy, time);
    const glm::mat4 body = BabyBodyModel(parent, m);

    BabyCube(body, {0.0f, 0.0f, 0.0f}, {0.17f, 0.30f, 0.15f}, fur);             // 세로 몸통(1)
    BabyCube(body, {0.0f, -0.01f, 0.076f}, {0.11f, 0.22f, 0.01f}, light);       // 밝은 배(2)
    for (float side : {-1.0f, 1.0f})                                            // 가슴 앞에 모은 앞발(3~4)
    {
        float wave = happy ? std::sin(time * 7.5f + side) * 0.02f : 0.0f;
        BabyCube(body, {side * 0.05f, 0.06f + wave, 0.095f}, {0.04f, 0.08f, 0.04f}, fur * 0.9f);
    }
    // 꼬리: 몸통 아래 뒤에서 뒤로 40도 눕혀 땅에 닿는다(5~6). 오른쪽부터 적용: 뒤로 눕히고(Rx) → 엉덩이로 이동(T).
    glm::mat4 tail = body * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.13f, -0.07f)) *
                     glm::rotate(glm::mat4(1.0f), glm::radians(40.0f), AXIS_X);
    BabyCube(tail, {0.0f, -0.10f, 0.0f}, {0.035f, 0.20f, 0.035f}, fur);
    BabyCube(tail, {0.0f, -0.205f, 0.0f}, {0.04f, 0.04f, 0.04f}, dark);

    // 머리(7) + 뾰족한 주둥이(8) + 코(9) + 눈 둘레 검은 반점(10~11) + 작은 귀(12~13)
    const glm::mat4 head = BabyHeadModel(body, {0.0f, 0.20f, 0.01f}, m);
    BabyCube(head, {0.0f, 0.05f, 0.0f}, {0.17f, 0.15f, 0.16f}, fur);
    BabyCube(head, {0.0f, 0.02f, 0.10f}, {0.08f, 0.07f, 0.08f}, light);
    BabyCube(head, {0.0f, 0.045f, 0.145f}, {0.04f, 0.03f, 0.02f}, EYE_DARK);
    for (float side : {-1.0f, 1.0f})
    {
        BabyCube(head, {side * 0.05f, 0.08f, 0.081f}, {0.065f, 0.055f, 0.012f}, dark);
        BabyCube(head, {side * 0.09f, 0.07f, -0.01f}, {0.03f, 0.05f, 0.04f}, dark);
    }
    DrawBabyFace(head, 0.05f, 0.08f, 0.089f, 0.0f, 0.142f, 0.05f, happy, time, true); // 표정(14~18)

    // 뒷다리 두 개로 선다(19~20).
    DrawBabyLeg(body, {-0.05f, -0.15f, 0.0f}, legLen, legThick, m.backLeg, fur);
    DrawBabyLeg(body, {0.05f, -0.15f, 0.0f}, legLen, legThick, happy ? -m.backLeg : m.backLeg, fur);
}

void DrawBaby(const glm::mat4 &parent, BabyKind kind, bool happy, float time)
{
    switch (kind)
    {
    case BabyKind::Gazelle: DrawBabyGazelle(parent, happy, time); break;
    case BabyKind::Bison: DrawBabyBison(parent, happy, time); break;
    case BabyKind::Elephant: DrawBabyElephant(parent, happy, time); break;
    case BabyKind::Hippo: DrawBabyHippo(parent, happy, time); break;
    case BabyKind::Lion: DrawBabyLion(parent, happy, time); break;
    case BabyKind::Zebra: DrawBabyZebra(parent, happy, time); break;
    case BabyKind::Giraffe: DrawBabyGiraffe(parent, happy, time); break;
    case BabyKind::Rhino: DrawBabyRhino(parent, happy, time); break;
    case BabyKind::Meerkat: DrawBabyMeerkat(parent, happy, time); break;
    }
}

// ── 말풍선(카메라를 향하는 판) ──
// 아기 얼굴 그림(render/Texture.h의 BabyFaceImage가 종류 → 그림 번호를 준다).
static GLuint BabyFaceTexture(BabyKind kind, bool happy)
{
    return uiTextures[BabyFaceImage(kind, happy)];
}

// 월드 좌표의 사각형 하나를 지금 구간 행렬의 규칙 좌표로 되돌려 DrawTransparentQuad에 넣는다.
// center·right·up은 월드 좌표, uvs는 (왼위, 왼아래, 오른아래, 오른위) 꼭짓점 순서.
static void BillboardQuad(const glm::mat4 &invBase, const glm::vec3 &center, const glm::vec3 &right, const glm::vec3 &up,
                          const glm::vec2 uvs[4], GLuint texture, const glm::vec3 &color, float alpha)
{
    const glm::vec3 world[4]{center - right + up, center - right - up, center + right - up, center + right + up};
    glm::vec3 corners[4];
    for (int i = 0; i < 4; ++i) { corners[i] = glm::vec3(invBase * glm::vec4(world[i], 1.0f)); }
    // 조명 없이 그림 색 그대로(밤에도 읽히게), 안개도 섞지 않는다(멀리서도 보여야 하는 표지).
    DrawTransparentQuad(corners, uvs, texture, color, alpha, false, false);
}

void DrawBabyBubble(const glm::vec3 &tipWorld, BabyKind kind, bool happy, float size, float alpha)
{
    if (size <= 0.0f || alpha <= 0.0f) { return; }
    // 카메라를 향하는 판: 보기 행렬(view)의 회전 부분의 행이 곧 카메라의 오른쪽·위·뒤 방향(월드 좌표)이다.
    // 판의 두 변을 이 방향으로 잡으면 카메라가 어디서 보든 판이 화면과 나란하다(월드 글자 대신 쓰는 빌보드).
    const glm::mat4 view = ViewMatrix();
    const glm::vec3 right(view[0][0], view[1][0], view[2][0]);
    const glm::vec3 up(view[0][1], view[1][1], view[2][1]);
    const glm::vec3 back(view[0][2], view[1][2], view[2][2]); // 카메라 쪽.
    // 넣는 쪽의 구간 행렬이 무엇이든 그대로 두도록, 월드 꼭짓점을 그 역행렬로 규칙 좌표에 되돌려 넣는다.
    const glm::mat4 invBase = glm::inverse(WorldBase());

    // 꼬리: 그림은 끝이 왼쪽(u = 0)을 가리키므로 UV를 90° 돌려 끝이 아래를 가리키게 한다. 몸통 테두리 뒤에 숨게 조금 뒤로.
    const float tailW = size * 0.30f, tailH = size * 0.34f;
    const glm::vec3 tailCenter = tipWorld + up * (tailH * 0.5f) - back * 0.06f;
    const glm::vec2 tailUv[4]{{1, 0}, {0, 0}, {0, 1}, {1, 1}};
    BillboardQuad(invBase, tailCenter, right * (tailW * 0.5f), up * (tailH * 0.5f), tailUv, UiTexture(UiImage::SpeechTail),
                  glm::vec3(1.13f, 1.16f, 1.2f), alpha); // 꼬리 그림이 몸통보다 조금 어두워 색을 맞춘다.

    // 몸통(둥근 네모)과 그 위의 아기 얼굴. 얼굴은 카메라 쪽으로 조금 띄워 몸통보다 나중에(위에) 그려지게 한다.
    const glm::vec3 bodyCenter = tipWorld + up * (tailH * 0.84f + size * 0.5f);
    const glm::vec2 uv[4]{{0, 0}, {0, 1}, {1, 1}, {1, 0}};
    BillboardQuad(invBase, bodyCenter, right * (size * 0.5f), up * (size * 0.5f), uv, UiTexture(UiImage::Bubble), glm::vec3(1.0f), alpha);
    BillboardQuad(invBase, bodyCenter + back * 0.06f, right * (size * 0.39f), up * (size * 0.39f), uv, BabyFaceTexture(kind, happy),
                  glm::vec3(1.0f), alpha);
}

// 길가 아기를 그릴 구간 행렬. 그 구간을 고른 길(turn 일치)이면 구간 행렬, 바로 앞 갈림길이 아직 정해지지 않았으면
// 그 갈림길에서 그쪽으로 꺾은 행렬(미리 보기). 그 밖(반대쪽 길이나 아직 보이지 않는 구간)은 false.
static bool RoadsideBase(const GameState &state, const Baby &baby, glm::mat4 &base)
{
    const int legCount = std::max(state.legCount, 1);
    if (baby.leg < 0 || baby.leg >= legCount) { return false; }
    if (LegDecided(state, baby.leg))
    {
        if (baby.leg >= 1 && state.legs[baby.leg].turn != baby.turn) { return false; }
        base = LegMatrix(state, baby.leg);
        return true;
    }
    if (baby.leg <= 0 || !LegDecided(state, baby.leg - 1)) { return false; }
    base = BranchMatrix(state, baby.leg, baby.turn);
    return true;
}

static constexpr float ROADSIDE_SCALE = 1.7f;    // 길가 아기 크기(플레이 카메라에서 읽히게 모델의 1.7배).
static constexpr float LEDGE_HEIGHT = 0.2f;      // 아기가 앉은 돌 턱의 높이(m).
static constexpr float BUBBLE_TIP_Y = 1.9f;      // 말풍선 꼬리 끝 높이(돌 턱 + 1.7배 아기 머리 위).
static constexpr float BUBBLE_SIZE = 1.45f;      // 가까이 왔을 때 말풍선 몸통 한 변(m).
static constexpr float BUBBLE_FAR = 22.0f;       // 이보다 멀면 작은 말풍선.
static constexpr float BUBBLE_NEAR = 10.0f;      // 이보다 가까우면 가장 큰 말풍선.
static constexpr float BUBBLE_FADE_TIME = 0.4f;  // 구한 뒤 웃는 얼굴로 바뀐 말풍선이 사라지는 시간(초).
static constexpr float RESCUE_HOP_TIME = 0.4f;   // 길가에서 등으로 폴짝 뛰어오르는 시간(초).
static constexpr float HEART_TIME = 0.6f;        // 등에 앉은 직후 머리 위로 하트가 튀어 오르는 시간(초).

// 길가 아기 자리의 낮은 돌 턱: 바닥과 구분되는 밝은 돌판 + 아래 어두운 단(2상자).
static void DrawBabyLedge(const glm::mat4 &model)
{
    BabyCube(model, {0.0f, LEDGE_HEIGHT * 0.35f, 0.0f}, {1.25f, LEDGE_HEIGHT * 0.7f, 1.15f}, glm::vec3(0.46f, 0.42f, 0.38f));
    BabyCube(model, {0.0f, LEDGE_HEIGHT * 0.85f, 0.02f}, {1.05f, LEDGE_HEIGHT * 0.3f, 0.95f}, glm::vec3(0.78f, 0.74f, 0.66f));
}

// 하트 조각 하나(스스로 빛남): 위쪽 둥근 두 덩이 + 45° 돌린 아래쪽 네모(3상자).
static void DrawGlowHeart(const glm::mat4 &parent, const glm::vec3 &position, float size)
{
    const glm::vec3 pink(1.0f, 0.36f, 0.52f);
    // 오른쪽부터 적용: 하트 크기(S) → 하트 자리로 이동(T) → 부모 좌표계.
    glm::mat4 heart = parent * glm::translate(glm::mat4(1.0f), position) * glm::scale(glm::mat4(1.0f), glm::vec3(size));
    BabyGlowCube(heart, {-0.26f, 0.22f, 0.0f}, {0.5f, 0.5f, 0.4f}, pink);
    BabyGlowCube(heart, {0.26f, 0.22f, 0.0f}, {0.5f, 0.5f, 0.4f}, pink);
    // 오른쪽부터 적용: Z축 45° 돌린 네모(R) → 아래쪽으로 이동(T) → 하트 좌표계.
    glm::mat4 tip = heart * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.06f, 0.0f)) *
                    glm::rotate(glm::mat4(1.0f), glm::radians(45.0f), AXIS_Z);
    BabyGlowCube(tip, glm::vec3(0.0f), {0.56f, 0.56f, 0.38f}, pink);
}

// 탄 동물 종류별 등 윗면(Models.cpp의 몸통 상자 값)과 그 안에 맞춘 마름모 자리.
// 등 윗면: 가젤 폭 0.55 × 길이 1.3, 들소 1.0 × 1.8(앞쪽 z > 0.09는 혹), 코끼리 1.4 × 2.3, 하마 덮개 1.1 × 1.8.
// 원숭이는 등 가운데(z = 0)에 앉으므로 아기 자리는 z < 0 쪽만 쓴다. 아기 발(크기 1에서 |x| ≤ 0.12, |z| ≤ 0.16)이 등 안에
// 들어오도록 간격을 정하고, 등이 좁고 짧은 가젤은 아기를 작게 한다(--tracktest가 네 동물 × 아기 네 종 × 세 자리를 검사).
BackSeats BackSeatsFor(AnimalType type)
{
    switch (type)
    {
    case AnimalType::Gazelle: return {0.14f, 0.32f, 0.50f, 0.54f, 0.275f, -0.65f};
    case AnimalType::Elephant: return {0.34f, 0.50f, 0.90f, 0.78f, 0.70f, -1.15f};
    case AnimalType::Hippo: return {0.28f, 0.42f, 0.70f, 0.72f, 0.55f, -0.90f};
    default: return {0.26f, 0.42f, 0.72f, 0.70f, 0.50f, -0.90f}; // 들소.
    }
}

glm::vec3 BackSeatOffset(const BackSeats &seats, int slot)
{
    if (slot == 0) { return {seats.sideX, 0.0f, -seats.midBack}; }  // 가운데 왼쪽(+X).
    if (slot == 1) { return {-seats.sideX, 0.0f, -seats.midBack}; } // 가운데 오른쪽(-X).
    return {0.0f, 0.0f, -seats.rearBack};                           // 뒤 꼭짓점.
}

void DrawBabies(const GameState &state, float time)
{
    const int count = std::clamp(state.babyCount, 0, BABIES_PER_STAGE);
    if (count <= 0) { return; }

    const PlayerState &player = state.player;
    const float focusZ = player.position.z;
    const int legCount = std::max(state.legCount, 1);

    // 1) 구하지 않은 아기: 길가의 낮은 돌 턱 위에서 1.7배 크기로 울고 있다(말풍선은 DrawBabyBubbles).
    int rescuedOrder[BABIES_PER_STAGE]{};
    int rescuedCount = 0;
    for (int i = 0; i < count; ++i)
    {
        const Baby &baby = state.babies[i];
        if (baby.rescued)
        {
            rescuedOrder[rescuedCount++] = i;
            continue;
        }
        if (baby.position.z < focusZ - 20.0f || baby.position.z > focusZ + 95.0f) { continue; }
        glm::mat4 base;
        if (!RoadsideBase(state, baby, base)) { continue; }
        SetWorldBase(base);

        // 길 안쪽과 다가오는 플레이어(-Z)를 향하도록 돌려 우는 얼굴과 눈물이 잘 보이게 한다.
        float yaw = baby.position.x < 0.0f ? 145.0f : -145.0f;
        // 오른쪽부터 적용: 플레이어 쪽으로 Y축 회전(R) → 길가 자리로 이동(T).
        glm::mat4 spot = glm::translate(glm::mat4(1.0f), baby.position) * glm::rotate(glm::mat4(1.0f), glm::radians(yaw), AXIS_Y);
        DrawBabyLedge(spot);
        // 오른쪽부터 적용: 아기 크기 1.7배(S) → 돌 턱 위로 올림(T) → 길가 자리 좌표계.
        glm::mat4 model = spot * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, LEDGE_HEIGHT, 0.0f)) *
                          glm::scale(glm::mat4(1.0f), glm::vec3(ROADSIDE_SCALE));
        DrawBaby(model, baby.kind, false, time + static_cast<float>(i) * 0.7f);
    }

    // 2) 구한 아기: 구한 순서대로 정렬해 탄 동물 등(원숭이·토끼 뒤)에 앉아 웃는다(최대 3마리).
    if (rescuedCount <= 0 || player.position.y <= -6.0f) { return; }
    for (int a = 0; a < rescuedCount; ++a)
    {
        for (int b = a + 1; b < rescuedCount; ++b)
        {
            if (state.babies[rescuedOrder[b]].rescueTime < state.babies[rescuedOrder[a]].rescueTime)
            {
                std::swap(rescuedOrder[a], rescuedOrder[b]);
            }
        }
    }

    const Animal *mount = player.isJumping ? nullptr : FindAnimal(state, player.mountedAnimalId);
    const glm::mat4 rideBase = mount ? AnimalDrawBase(state, *mount) : PlayerDrawBase(state);
    const glm::vec3 anchor = mount ? RiderPosition(*mount) : player.position;
    // 마름모 대형(사용자 지시 V5): 앞 꼭짓점 = 원숭이(토끼, 지금 자리), 가운데 왼쪽·오른쪽 = 첫째·둘째, 뒤 꼭짓점 = 셋째.
    // 점프 중에는 뛰어갈 동물의 대형 그대로 원숭이를 따라간다(착지 순간 자리가 튀지 않게).
    const Animal *formationAnimal = mount ? mount : FindAnimal(state, player.jumpTargetId);
    const BackSeats seats = BackSeatsFor(formationAnimal ? formationAnimal->type : AnimalType::Bison);
    // 들소 돌진은 몸을 앞으로 6° 숙여 그린다(Models.cpp AnimalModel). 등에 앉은 아기도 같은 기울기로 따라간다.
    glm::mat4 tilt(1.0f);
    if (mount && mount->type == AnimalType::Bison && player.abilityActive)
    {
        glm::vec3 pivot = mount->position + glm::vec3(0.0f, mount->yOffset, 0.0f);
        // 오른쪽부터 적용: 동물 중심으로 옮겨(T) → X축으로 6° 숙이고(R) → 제자리로(T).
        tilt = glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), glm::radians(6.0f), AXIS_X) *
               glm::translate(glm::mat4(1.0f), -pivot);
    }
    const float seatScale = seats.scale;

    SetWorldBase(rideBase);
    const glm::mat4 invRideBase = glm::inverse(rideBase);
    for (int slot = 0; slot < rescuedCount; ++slot)
    {
        const Baby &baby = state.babies[rescuedOrder[slot]];
        glm::vec3 seatPos = glm::vec3(tilt * glm::vec4(anchor + BackSeatOffset(seats, slot), 1.0f));

        float dtRescue = state.time - baby.rescueTime;
        bool justRescued = baby.rescueTime >= 0.0f && dtRescue >= 0.0f;
        float t = (justRescued && dtRescue < RESCUE_HOP_TIME) ? std::clamp(dtRescue / RESCUE_HOP_TIME, 0.0f, 1.0f) : 1.0f;

        glm::mat4 model(1.0f);
        if (t < 1.0f)
        {
            // 구한 순간 0.4초 동안 길가에서 등 자리로 포물선을 그리며 폴짝 뛰어오른다(길가 크기에서 등 크기로).
            int leg = std::clamp(baby.leg, 0, legCount - 1);
            glm::vec3 startLocal = glm::vec3(invRideBase * LegMatrix(state, leg) * glm::vec4(baby.position, 1.0f));
            startLocal.y += LEDGE_HEIGHT;
            glm::vec3 pos = glm::mix(startLocal, seatPos, t);
            pos.y += 4.0f * t * (1.0f - t) * 1.15f;
            float startYaw = baby.position.x < 0.0f ? 145.0f : -145.0f;
            float yaw = glm::mix(startYaw, 0.0f, t);
            float scale = glm::mix(ROADSIDE_SCALE, seatScale, t);
            // 오른쪽부터 적용: 탑승 크기 보간(S) → 진행 방향으로 회전 보간(R) → 포물선 위치로 이동(T).
            model = glm::translate(glm::mat4(1.0f), pos) * glm::rotate(glm::mat4(1.0f), glm::radians(yaw), AXIS_Y) *
                    glm::scale(glm::mat4(1.0f), glm::vec3(scale));
        }
        else
        {
            // 오른쪽부터 적용: 등에 앉는 크기(S) → 원숭이·토끼 뒤 자리로 이동(T).
            model = glm::translate(glm::mat4(1.0f), seatPos) * glm::scale(glm::mat4(1.0f), glm::vec3(seatScale));
        }
        DrawBaby(model, baby.kind, true, time + static_cast<float>(slot) * 0.55f);

        // 등에 앉은 직후 0.6초: 머리 위로 작은 하트 세 조각이 튀어 올라 퍼지며 작아진다.
        float heartAge = justRescued ? dtRescue - RESCUE_HOP_TIME : -1.0f;
        if (heartAge >= 0.0f && heartAge < HEART_TIME)
        {
            float h = heartAge / HEART_TIME;
            const float spread[3]{-1.0f, 0.0f, 1.0f};
            for (int k = 0; k < 3; ++k)
            {
                float rise = 0.7f + 1.0f * h - (k == 1 ? 0.0f : 0.15f);
                glm::vec3 p = seatPos + glm::vec3(spread[k] * (0.16f + 0.4f * h), rise, -0.05f * static_cast<float>(k));
                float s = 0.34f * (k == 1 ? 1.15f : 0.9f) * std::sin(3.14159265f * std::min(h * 1.6f, 1.0f) * 0.5f + 0.25f) * (1.0f - h * 0.6f);
                DrawGlowHeart(glm::mat4(1.0f), p, s);
            }
        }
    }
}

void DrawBabyBubbles(const GameState &state, float time)
{
    const int count = std::clamp(state.babyCount, 0, BABIES_PER_STAGE);
    const float focusZ = state.player.position.z;
    for (int i = 0; i < count; ++i)
    {
        const Baby &baby = state.babies[i];
        if (baby.missed) { continue; } // 지나친 아기의 말풍선은 내린다.
        // 구한 아기: 0.4초 동안 웃는 얼굴로 바뀌어 위로 떠오르며 작아지고 옅어진다.
        float fade = 1.0f;
        if (baby.rescued)
        {
            float dt = state.time - baby.rescueTime;
            if (baby.rescueTime < 0.0f || dt < 0.0f || dt >= BUBBLE_FADE_TIME) { continue; }
            fade = 1.0f - dt / BUBBLE_FADE_TIME;
        }
        float ahead = baby.position.z - focusZ;
        if (ahead < -6.0f || ahead > 60.0f) { continue; }
        glm::mat4 base;
        if (!RoadsideBase(state, baby, base)) { continue; }

        // 거리에 따른 크기: 22m 밖은 0.7배, 10m 안은 1배, 그 사이는 선형 보간. 둥실둥실 위아래로 떠오르내린다.
        float closeness = std::clamp((BUBBLE_FAR - ahead) / (BUBBLE_FAR - BUBBLE_NEAR), 0.0f, 1.0f);
        float size = BUBBLE_SIZE * (0.7f + 0.3f * closeness) * (0.55f + 0.45f * fade);
        float bob = 0.12f * std::sin(time * 3.0f + static_cast<float>(i) * 1.7f) + (1.0f - fade) * 0.6f;
        glm::vec3 tip = glm::vec3(base * glm::vec4(baby.position + glm::vec3(0.0f, BUBBLE_TIP_Y + bob, 0.0f), 1.0f));
        DrawBabyBubble(tip, baby.kind, baby.rescued, size, fade);
    }
}
