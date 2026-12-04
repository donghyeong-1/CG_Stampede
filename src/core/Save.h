// 진행 기록 파일(글자 파일, 줄마다 이름과 값).
#pragma once
#include "core/GameState.h"

// 읽기에 실패하면 save를 바꾸지 않고 false를 반환한다.
bool ReadSaveFile(const std::filesystem::path &path, SaveData &save);

// 같은 폴더의 임시 파일을 완성한 뒤 저장 파일을 교체한다.
bool WriteSaveFile(const std::filesystem::path &path, const SaveData &save);

// 검증용(--savetest). 실패한 항목 수를 반환한다.
int RunSaveTest(const std::string &path);
