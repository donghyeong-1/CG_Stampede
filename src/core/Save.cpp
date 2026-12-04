#include "core/Save.h"
#include <atomic>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

static constexpr int SAVE_VERSION = 2;

static bool ReadFlag(std::istringstream &line, bool &value)
{
    int number = 0;
    if (!(line >> number) || number < 0 || number > 1) { return false; }
    value = number != 0;
    return true;
}

static bool ValidDistance(float value)
{
    return std::isfinite(value) && value >= 0.0f;
}

static bool ReadStageLine(std::istringstream &line, SaveData &save, bool seen[])
{
    int index = 0, stars = 0;
    float best = 0.0f;
    if (!(line >> index >> best >> stars) || index < 1 || index > PLAY_STAGE_COUNT ||
        !ValidDistance(best) || stars < 0 || stars > 3 || seen[index - 1])
    {
        return false;
    }
    save.bestTime[index - 1] = best;
    save.bestStars[index - 1] = stars;
    seen[index - 1] = true;
    return true;
}

static bool ReadRecordLine(std::istringstream &line, SaveData &save, bool seen[])
{
    int index = 0, lap = 0;
    float distance = 0.0f;
    if (!(line >> index >> distance >> lap) || index < 0 || index >= CHARACTER_COUNT ||
        !ValidDistance(distance) || lap < 0 || seen[index])
    {
        return false;
    }
    save.recordDistance[index] = distance;
    save.recordLap[index] = lap;
    seen[index] = true;
    return true;
}

bool ReadSaveFile(const std::filesystem::path &path, SaveData &save)
{
    std::ifstream file(path);
    if (!file) { return false; }

    SaveData loaded;
    int version = 1; // 판 번호가 없는 파일은 1판이다.
    bool versionSeen = false;
    bool tutorialSeen = false, unlockedSeen = false, rabbitSeen = false, characterSeen = false;
    bool stageSeen[PLAY_STAGE_COUNT]{}, recordSeen[CHARACTER_COUNT]{};
    std::string text;
    while (std::getline(file, text))
    {
        std::istringstream line(text);
        line.imbue(std::locale::classic());
        std::string key;
        if (!(line >> key) || key.front() == '#') { continue; }
        if (key == "version")
        {
            if (versionSeen || !(line >> version) || version < 1 || version > SAVE_VERSION) { return false; }
            versionSeen = true;
        }
        else if (key == "tutorialDone")
        {
            if (tutorialSeen || !ReadFlag(line, loaded.tutorialDone)) { return false; }
            tutorialSeen = true;
        }
        else if (key == "unlockedStages")
        {
            if (unlockedSeen || !(line >> loaded.unlockedStages) || loaded.unlockedStages < 1 || loaded.unlockedStages > PLAY_STAGE_COUNT)
            {
                return false;
            }
            unlockedSeen = true;
        }
        else if (key == "stage")
        {
            if (!ReadStageLine(line, loaded, stageSeen)) { return false; }
        }
        else if (key == "rabbitUnlocked")
        {
            if (rabbitSeen || !ReadFlag(line, loaded.rabbitUnlocked)) { return false; }
            rabbitSeen = true;
        }
        else if (key == "character")
        {
            int index = 0;
            if (characterSeen || !(line >> index) || index < 0 || index >= CHARACTER_COUNT) { return false; }
            loaded.character = static_cast<Character>(index);
            characterSeen = true;
        }
        else if (key == "record")
        {
            if (!ReadRecordLine(line, loaded, recordSeen)) { return false; }
        }
        else { continue; } // 모르는 줄은 전부 건너뛴다.
        std::string extra;
        if ((line >> extra) && extra.front() != '#') { return false; }
    }
    if (file.bad() || !file.eof()) { return false; }

    if (version == SAVE_VERSION)
    {
        // 2판 쓰기는 모든 항목을 남긴다. 줄 중간에서 잘린 파일은 읽어 둔 상태를 덮어쓰지 않는다.
        if (!tutorialSeen || !unlockedSeen || !rabbitSeen || !characterSeen) { return false; }
        for (bool seen : stageSeen) { if (!seen) { return false; } }
        for (bool seen : recordSeen) { if (!seen) { return false; } }
    }
    else
    {
        if (!versionSeen)
        {
            bool hasStage = false;
            for (bool seen : stageSeen) { hasStage = hasStage || seen; }
            if ((!hasStage && !tutorialSeen && !unlockedSeen) || rabbitSeen || characterSeen) { return false; }
            for (bool seen : recordSeen) { if (seen) { return false; } }
        }
        loaded.rabbitUnlocked = false;
        loaded.character = Character::Monkey;
        for (int i = 0; i < CHARACTER_COUNT; ++i)
        {
            loaded.recordDistance[i] = 0.0f;
            loaded.recordLap[i] = 0;
        }
    }
    loaded.version = SAVE_VERSION;
    save = loaded;
    return true;
}

static std::filesystem::path TempPrefix(const std::filesystem::path &path)
{
    std::filesystem::path prefix = path;
    prefix += ".tmp-";
    return prefix;
}

static bool WriteSaveText(const std::filesystem::path &path, const SaveData &save)
{
    std::ofstream file(path);
    if (!file) { return false; }
    file.imbue(std::locale::classic());
    file << std::setprecision(std::numeric_limits<float>::max_digits10);
    file << "# STAMPEDE save\n";
    file << "version " << SAVE_VERSION << '\n';
    file << "tutorialDone " << (save.tutorialDone ? 1 : 0) << '\n';
    file << "unlockedStages " << save.unlockedStages << '\n';
    for (int i = 0; i < PLAY_STAGE_COUNT; ++i)
    {
        file << "stage " << i + 1 << ' ' << save.bestTime[i] << ' ' << save.bestStars[i] << '\n';
    }
    file << "rabbitUnlocked " << (save.rabbitUnlocked ? 1 : 0) << '\n';
    file << "character " << static_cast<int>(save.character) << '\n';
    for (int i = 0; i < CHARACTER_COUNT; ++i)
    {
        file << "record " << i << ' ' << save.recordDistance[i] << ' ' << save.recordLap[i] << '\n';
    }
    file.close(); // 쓰기와 닫기가 모두 성공한 다음에만 기존 파일을 교체한다.
    return static_cast<bool>(file);
}

bool WriteSaveFile(const std::filesystem::path &path, const SaveData &save)
{
    // 동시에 저장하는 여러 창과 호출이 같은 임시 파일을 쓰지 않는다.
    static std::atomic<unsigned int> nextTemp{0};
    std::filesystem::path temp = TempPrefix(path);
    temp += std::to_string(GetCurrentProcessId()) + "-" + std::to_string(nextTemp++);
    std::error_code error;
    if (WriteSaveText(temp, save))
    {
        std::filesystem::rename(temp, path, error);
        if (!error) { return true; }
    }
    std::filesystem::remove(temp, error);
    return false;
}

static bool SameSave(const SaveData &a, const SaveData &b)
{
    if (a.version != b.version || a.tutorialDone != b.tutorialDone || a.unlockedStages != b.unlockedStages ||
        a.rabbitUnlocked != b.rabbitUnlocked || a.character != b.character) { return false; }
    for (int i = 0; i < PLAY_STAGE_COUNT; ++i)
    {
        if (a.bestTime[i] != b.bestTime[i] || a.bestStars[i] != b.bestStars[i]) { return false; }
    }
    for (int i = 0; i < CHARACTER_COUNT; ++i)
    {
        if (a.recordDistance[i] != b.recordDistance[i] || a.recordLap[i] != b.recordLap[i]) { return false; }
    }
    return true;
}

static bool HasTemporarySave(const std::filesystem::path &path)
{
    auto prefix = TempPrefix(path).filename().native();
    std::filesystem::path dir = path.has_parent_path() ? path.parent_path() : ".";
    for (const auto &entry : std::filesystem::directory_iterator(dir))
    {
        if (entry.path().filename().native().compare(0, prefix.size(), prefix) == 0) { return true; }
    }
    return false;
}

int RunSaveTest(const std::string &path)
{
    int failures = 0;
    auto check = [&failures](bool condition, const char *name)
    {
        std::cout << (condition ? "[PASS] " : "[FAIL] ") << name << '\n';
        if (!condition) { ++failures; }
    };
    // 사용자가 준 이름은 임시 경로의 기준으로만 쓴다. 기존 파일과 이름이 겹치면 그대로 둔다.
    std::filesystem::path file = TempPrefix(std::filesystem::u8path(path));
    file += "savetest-" + std::to_string(GetCurrentProcessId());
    HANDLE reserved = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (reserved == INVALID_HANDLE_VALUE)
    {
        std::cerr << "SAVETEST FAILED (검사용 임시 파일 생성 실패)\n";
        return 1;
    }
    CloseHandle(reserved);
    SaveData sample;
    sample.tutorialDone = true;
    sample.unlockedStages = 3;
    sample.bestTime[0] = 31.4f;
    sample.bestTime[1] = 47.25f;
    sample.bestStars[0] = 3;
    sample.bestStars[1] = 2;
    sample.rabbitUnlocked = true;
    sample.character = Character::Rabbit;
    sample.recordDistance[0] = 311.75f;
    sample.recordDistance[1] = 1050.235f;
    sample.recordLap[0] = 2;
    sample.recordLap[1] = 5;
    SaveData loaded;
    check(WriteSaveFile(file, sample) && ReadSaveFile(file, loaded) && SameSave(loaded, sample),
          "저장 2판: 캐릭터·기록을 포함한 모든 값 쓰기와 읽기");
    SaveData fresh;
    check(WriteSaveFile(file, fresh) && ReadSaveFile(file, loaded) && SameSave(loaded, fresh),
          "저장 2판: 기존 파일 교체와 기본값 왕복");
    {
        std::ofstream legacy(file);
        legacy << "tutorialDone 1\nunlockedStages 2\nstage 1 31.4 3\nfutureKey 무시할 값\n";
    }
    SaveData migrated;
    migrated.tutorialDone = true;
    migrated.unlockedStages = 2;
    migrated.bestTime[0] = 31.4f;
    migrated.bestStars[0] = 3;
    check(ReadSaveFile(file, loaded) && SameSave(loaded, migrated), "저장 1판: 기록 보존, 새 항목 기본값, 모르는 줄 무시");

    for (const char *text : {"tutorialDone 1\nunlockedStages two\n", "version 2\nrecord 1 -10 2\n",
                            "stage 1 22.0 4\n", "version 3\n", "unlockedStages 1.5\n",
                            "version 2\ntutorialDone 1\nunlockedStages 3\nstage 1 31.4 3\nstage 2 47.25 2\nstage 3 0 0\n"
                            "rabbitUnlocked 1\ncharacter 1\nrecord 0 311.75 2\n",
                            "stage 1 31.4 3\nstage 1 0 0\n", "character 1\nrecord 0 311.75 2\n", ""})
    {
        { std::ofstream broken(file); broken << text; }
        SaveData kept = sample;
        check(!ReadSaveFile(file, kept) && SameSave(kept, sample), "저장 거부: 손상·범위 밖 값·지원하지 않는 판");
    }
    bool originalWritten = WriteSaveFile(file, sample);
    // 다른 창이 파일을 삭제 공유 없이 열었다고 가정해 교체 실패를 재현한다.
    HANDLE locked = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    bool replaceFailed = locked != INVALID_HANDLE_VALUE && !WriteSaveFile(file, fresh);
    if (locked != INVALID_HANDLE_VALUE) { CloseHandle(locked); }
    check(originalWritten && replaceFailed && ReadSaveFile(file, loaded) && SameSave(loaded, sample),
          "저장 2판: 교체 실패 시 기존 파일 보존");
    check(!HasTemporarySave(file), "저장 2판: 교체 후 남은 임시 파일 없음");
    std::filesystem::remove(file);
    check(!ReadSaveFile(file, loaded), "저장: 파일이 없으면 false");
    std::cout << (failures == 0 ? "SAVETEST OK" : "SAVETEST FAILED") << " (" << failures << " failed)\n";
    return failures;
}
