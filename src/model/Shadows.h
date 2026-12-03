// 바닥의 둥근 그림자: 동물·원숭이(점프 중)·훈련장 토끼·바위 장벽·불붙은 통나무 아래에 둥근 그림자 텍스처를 입힌
// 반투명 사각형을 바닥 바로 위에 깐다(텍스처 매핑 + 알파 블렌딩, 실습30·31). 떠오르면 작아지고 옅어진다.
// 모델 모양은 보지 않고 GameState의 위치·반크기·yOffset만으로 크기를 정한다. 균열·강 위와 추락·헤엄 중에는 그리지 않는다.
#pragma once
#include "core/GameState.h"

// 불투명 월드 그리기 중에 부른다(그림자는 반투명 목록에 들어간다). time은 실행 시간(토끼 뜀 높이를 맞춘다).
void DrawShadows(const GameState &state, float time);
