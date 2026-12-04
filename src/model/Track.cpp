#include "model/Track.h"

int LegOf(const GameState &state, float z)
{
    for (int leg = 0; leg < state.legCount; ++leg)
    {
        if (z < state.legs[leg].zEnd) { return leg; }
    }
    return std::max(state.legCount - 1, 0);
}

glm::mat4 LegMatrix(const GameState &state, int leg)
{
    glm::mat4 matrix(1.0f);
    int last = std::clamp(leg, 0, std::max(state.legCount - 1, 0));
    for (int k = 1; k <= last; ++k)
    {
        // 화면 오른쪽이 -X이므로, 오른쪽(turn = +1)으로 꺾으면 +Z가 -X를 향하게 y축으로 -90° 돈다.
        float angle = glm::radians(-90.0f * static_cast<float>(state.legs[k].turn));
        glm::vec3 pivot(0.0f, 0.0f, state.legs[k].zStart); // 갈림길 지점(규칙 좌표).
        // 오른쪽부터 적용: 갈림길을 원점으로 옮기고(T(-p)) → 돌리고(R) → 되돌리고(T(p)) → 앞 구간들의 행렬에 붙인다.
        matrix = matrix * glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0.0f, 1.0f, 0.0f)) *
                 glm::translate(glm::mat4(1.0f), -pivot);
    }
    return matrix;
}

glm::vec3 TrackToWorld(const GameState &state, const glm::vec3 &trackPosition)
{
    return glm::vec3(LegMatrix(state, LegOf(state, trackPosition.z)) * glm::vec4(trackPosition, 1.0f));
}

glm::vec3 LegForward(const GameState &state, int leg)
{
    return glm::normalize(glm::vec3(LegMatrix(state, leg) * glm::vec4(0.0f, 0.0f, 1.0f, 0.0f)));
}
