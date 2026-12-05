#include "audio/Sound.h"
#include "core/Platform.h"
#include <mmsystem.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>

// ── 섞개 설정 ──
static constexpr int SAMPLE_RATE = 22050;        // 표본율(Hz). 파일이 다르면 불러올 때 맞춘다.
static constexpr float RATE = 22050.0f;
static constexpr int BUFFER_SAMPLES = 512;       // 버퍼 하나 = 약 23ms.
static constexpr int BUFFER_COUNT = 4;           // 4개를 돌려 가며 채운다(지연 약 0.1초).
static constexpr int MAX_VOICES = 12;            // 동시에 나는 소리 수(주변음 제외). 넘치면 가장 오래 난 소리를 끊는다.
static constexpr int MAX_HOOVES = 3;             // 발굽은 이만큼만 겹친다(넘치면 가장 오래된 발굽을 끊어 다른 소리 자리를 뺏지 않는다).
static constexpr float MASTER = 0.8f;            // 전체 음량. 소리 몇 개가 겹쳐도 넘치지 않게 여유를 둔다.
static constexpr float KNEE = 0.7f;              // 합친 값이 이보다 크면 tanh로 부드럽게 눌러 1을 넘지 않게 한다.
static constexpr float TWO_PI = 6.2831853f;

// 파일 이름(assets/sounds/<이름>.wav). 순서는 enum class Sfx와 같다.
static const char *SOUND_FILES[static_cast<int>(Sfx::Count)]{
    "start", "jump", "land", "leap", "charge", "rock_break", "log_break", "hurt", "clear", "fail", "pause", "spray", "splash",
    "hoof_1", "hoof_2", "hoof_3", "fork", "rescue", "baby_cry", "oncoming", "trick_start", "trick_done", "score",
    "menu_move", "menu_select", "menu_locked", "lap", "new_record", "fire_out", "river_cross", "ambience", "leap_land", "countdown",
    "hippo_rush",
};

// 소리별 크기(파일은 최대 진폭을 비슷하게 맞춰 들어오므로 균형은 이 표 한 곳에서 잡는다).
// 발굽·주변음은 작게, 메뉴는 중간, 피해·경고·실패는 또렷하게.
static const float SOUND_GAINS[static_cast<int>(Sfx::Count)]{
    0.6f /*start*/,   0.6f /*jump*/,    0.6f /*land*/,       0.7f /*leap*/,       0.7f /*charge*/,    0.7f /*rock_break*/,
    0.7f /*log_break*/, 0.85f /*hurt*/, 0.8f /*clear*/,      0.85f /*fail*/,      0.5f /*pause*/,     0.7f /*spray*/,
    0.6f /*splash*/,  0.25f /*hoof_1*/, 0.25f /*hoof_2*/,    0.25f /*hoof_3*/,    0.6f /*fork*/,      0.7f /*rescue*/,
    0.5f /*baby_cry*/, 0.85f /*oncoming*/, 0.6f /*trick_start*/, 0.7f /*trick_done*/, 0.7f /*score*/,
    0.5f /*menu_move*/, 0.5f /*menu_select*/, 0.5f /*menu_locked*/, 0.7f /*lap*/, 0.8f /*new_record*/, 0.7f /*fire_out*/,
    0.7f /*river_cross*/, 0.18f /*ambience*/, 0.6f /*leap_land*/, 0.5f /*countdown*/,
    0.7f /*hippo_rush*/,
};

// 파일이 없을 때 대신 낼 소리(Count면 없음). 하마 가속은 들소 돌진 소리로 대신한다.
static Sfx FallbackSfx(Sfx sfx)
{
    return sfx == Sfx::HippoRush ? Sfx::Charge : Sfx::Count;
}

// 불러온 소리 하나. 한 번 불러오면 프로그램이 끝날 때까지 그대로 둔다(섞개 스레드가 가리키는 동안 바뀌지 않게).
enum class SoundSource { None, File, Synth };
struct Clip
{
    std::vector<float> samples; // -1 ~ 1, 모노, SAMPLE_RATE.
    SoundSource source = SoundSource::None;
    bool loaded = false;
};
static Clip clips[static_cast<int>(Sfx::Count)];

// ── 아기 동물 소리(V7) ──
// 종류별 울음·기쁜 소리. 파일만 쓴다(합성 대신 없음). 순서는 enum class BabyKind와 같다.
static constexpr int BABY_VOICE_KINDS = 9;
static const char *BABY_VOICE_NAMES[BABY_VOICE_KINDS]{"gazelle", "bison", "elephant", "hippo", "lion", "zebra", "giraffe", "rhino", "meerkat"};
static constexpr float BABY_CRY_GAIN = 0.5f;   // 공통 울음(baby_cry)과 같은 크기.
static constexpr float BABY_HAPPY_GAIN = 0.6f; // rescue(0.7)와 함께 나므로 조금 작게.
static Clip babyCryClips[BABY_VOICE_KINDS], babyHappyClips[BABY_VOICE_KINDS];

// ── 배경 음악 ──
// 파일 이름(assets/sounds/music_<이름>.wav). 순서는 enum class Music과 같다. 합성 대신은 없다(없으면 조용히).
static const char *MUSIC_FILES[static_cast<int>(Music::Count)]{"music_menu", "music_stage1", "music_stage2", "music_stage3", "music_record"};
static constexpr float MUSIC_GAIN = 0.22f;     // 음악의 기본 크기(효과음 0.5~0.85보다 낮게, 파일 최대 진폭 0.8 × 0.22 ≈ 0.18).
static constexpr float MUSIC_FADE_TIME = 0.6f; // 곡을 바꿀 때 겹쳐 넘어가는 시간(초).
// 한 곡의 부분(V8): A = music_<이름>.wav, B·C·D = music_<이름>_b/_c/_d.wav. 있는 부분만 A → B → C → D → A … 순서로 잇는다.
static constexpr int MUSIC_PARTS = 4;
static const char *MUSIC_PART_SUFFIX[MUSIC_PARTS]{"", "_b", "_c", "_d"};
static Clip musicClips[static_cast<int>(Music::Count)][MUSIC_PARTS]; // [곡][부분]. 없는 부분은 비어 있다.

// 음악 자리 하나(덱). 곡을 바꾸면 지금 덱은 줄이고(fadeTarget 0) 다른 덱에 새 곡을 처음부터 올린다(fadeTarget 1).
struct MusicDeck
{
    const Clip *clip = nullptr;
    double position = 0.0; // 표본 위치(끝에 닿으면 처음으로).
    float fade = 0.0f;     // 0 ~ 1. 표본마다 1 / (MUSIC_FADE_TIME × 표본율)씩 fadeTarget 쪽으로 옮긴다.
    float fadeTarget = 0.0f;
    int music = -1;        // 어느 곡(Music 번호)의 몇째 부분인가.
    int part = 0;
    bool chain = false;    // 이 부분이 끝날 때 다음 부분으로 잇는다(줄어드는 덱은 false). 다음 부분이 없으면 같은 부분을 되풀이한다.
};
static MusicDeck musicDecks[2];
static int currentMusic = -1;               // 지금 커지고 있거나 나고 있는 곡(Music 번호), 없으면 -1.
static float musicTarget = 1.0f, musicLevel = 1.0f; // 음악 크기 배율(SetMusicLevel)과 섞개가 따라가는 값.

// 지금 나는 소리 하나.
struct Voice
{
    const Clip *clip = nullptr;
    double position = 0.0; // 표본 위치(재생 속도가 1이 아니면 소수).
    float step = 1.0f;     // 표본 하나마다 나아가는 양 = 재생 속도.
    float gain = 1.0f;
    bool active = false;
    bool hoof = false;      // 발굽 소리(MAX_HOOVES로 따로 센다).
    unsigned int order = 0; // 시작 순서(가장 오래된 소리를 고를 때).
};

// ── 섞개 상태(섞개 스레드와 주 스레드가 함께 쓰는 것은 mixLock으로 잠근다) ──
static std::mutex mixLock;
static Voice voices[MAX_VOICES];
static unsigned int voiceOrder = 0;
static const Clip *ambienceClip = nullptr;
static double ambiencePosition = 0.0;
static float ambienceTarget = 0.0f, ambienceLevel = 0.0f;
static float outputGain = 1.0f;            // --soundtest는 0(소리 없이 섞기만 한다).
static float volumeTarget = 1.0f, volumeLevel = 1.0f; // 전체 소리 크기(SetMasterVolume)와 섞개가 따라가는 값.
static float peakBeforeClip = 0.0f;        // 검사용: 누르기 전 합친 값의 최대 절댓값.
static float peakOutput = 0.0f;            // 검사용: 장치로 나간 값의 최대 절댓값.
static unsigned long long overflowSamples = 0; // 검사용: 누르기 전 1을 넘은 표본 수.

static HWAVEOUT device = nullptr;
static WAVEHDR headers[BUFFER_COUNT];
static short buffers[BUFFER_COUNT][BUFFER_SAMPLES];
static HANDLE bufferDone = nullptr;        // 장치가 버퍼 하나를 다 내보내면 켜지는 이벤트(CALLBACK_EVENT).
static std::thread mixThread;
static std::atomic<bool> mixRunning{false};
static bool deviceFailed = false;          // 장치를 열지 못했다(다시 시도하지 않는다).
static bool muted = false;

static unsigned int noiseSeed = 12345u;
static float Noise() // -1 ~ 1.
{
    noiseSeed = noiseSeed * 1664525u + 1013904223u;
    return static_cast<float>((noiseSeed >> 8) & 0xFFFFu) / 32767.5f - 1.0f;
}

// ── 합성(파일이 없을 때 대신하는 소리) ──
// 한 음: 주파수가 from → to로 미끄러지고, 소리 크기는 점점 줄어든다. noise는 잡음 비율(0~1).
static void AddTone(std::vector<float> &samples, float start, float duration, float from, float to, float volume, float noise = 0.0f)
{
    size_t first = static_cast<size_t>(start * RATE), count = static_cast<size_t>(duration * RATE);
    if (samples.size() < first + count) { samples.resize(first + count, 0.0f); }
    float phase = 0.0f;
    for (size_t i = 0; i < count; ++i)
    {
        float t = static_cast<float>(i) / static_cast<float>(count);
        phase += TWO_PI * (from + (to - from) * t) / RATE;
        float envelope = (1.0f - t) * std::min(1.0f, t * 40.0f); // 딱 소리(클릭) 방지용 짧은 시작 구간.
        float wave = std::sin(phase) * (1.0f - noise) + Noise() * noise;
        samples[first + i] += wave * envelope * volume;
    }
}

// 4차 확장 전부터 있던 소리와, 예전에 그 소리를 빌려 쓰던 새 이름(메뉴·카운트다운·새 바퀴 등)만 합성한다.
// 나머지 새 소리(발굽·구조·울음·경고·묘기·점수·주변음 등)는 파일이 없으면 조용히 건너뛴다.
static std::vector<float> Synthesize(Sfx sfx)
{
    std::vector<float> s;
    switch (sfx)
    {
    case Sfx::Start: case Sfx::Lap: AddTone(s, 0.0f, 0.1f, 520, 520, 0.5f); AddTone(s, 0.09f, 0.18f, 780, 780, 0.5f); break;
    case Sfx::Jump: case Sfx::MenuSelect: AddTone(s, 0.0f, 0.18f, 380, 820, 0.5f); break;
    case Sfx::Land: case Sfx::MenuLocked: case Sfx::Fork: AddTone(s, 0.0f, 0.14f, 150, 60, 0.8f, 0.3f); break;
    case Sfx::Leap: AddTone(s, 0.0f, 0.35f, 300, 950, 0.45f); AddTone(s, 0.0f, 0.3f, 600, 1200, 0.15f, 0.6f); break;
    case Sfx::Charge: AddTone(s, 0.0f, 0.45f, 70, 130, 0.8f, 0.35f); break;
    case Sfx::RockBreak: AddTone(s, 0.0f, 0.6f, 90, 40, 0.9f, 0.75f); AddTone(s, 0.05f, 0.3f, 200, 80, 0.4f, 0.5f); break;
    case Sfx::LogBreak: AddTone(s, 0.0f, 0.3f, 220, 90, 0.7f, 0.6f); break;
    case Sfx::Hurt: AddTone(s, 0.0f, 0.16f, 520, 300, 0.6f, 0.15f); AddTone(s, 0.14f, 0.28f, 300, 120, 0.6f, 0.15f); break;
    case Sfx::Clear: case Sfx::NewRecord: // 도-미-솔-높은 도.
        AddTone(s, 0.0f, 0.16f, 523, 523, 0.45f); AddTone(s, 0.14f, 0.16f, 659, 659, 0.45f);
        AddTone(s, 0.28f, 0.16f, 784, 784, 0.45f); AddTone(s, 0.42f, 0.5f, 1047, 1047, 0.5f);
        break;
    case Sfx::Fail: AddTone(s, 0.0f, 0.25f, 392, 370, 0.5f); AddTone(s, 0.22f, 0.25f, 330, 311, 0.5f); AddTone(s, 0.44f, 0.6f, 262, 196, 0.55f); break;
    case Sfx::Pause: case Sfx::MenuMove: case Sfx::Countdown: AddTone(s, 0.0f, 0.08f, 660, 660, 0.4f); break;
    case Sfx::Spray: case Sfx::FireOut: AddTone(s, 0.0f, 0.5f, 1800, 900, 0.45f, 0.9f); break; // 쉭 소리(잡음 위주).
    case Sfx::Splash: AddTone(s, 0.0f, 0.12f, 400, 150, 0.6f, 0.7f); AddTone(s, 0.08f, 0.3f, 900, 300, 0.35f, 0.85f); break; // 물 첨벙.
    default: break;
    }
    return s;
}

// ── WAV 파일 읽기 ──
static unsigned int ReadLe(const std::vector<unsigned char> &bytes, size_t at, int count)
{
    unsigned int value = 0;
    for (int i = 0; i < count; ++i) { value |= static_cast<unsigned int>(bytes[at + static_cast<size_t>(i)]) << (8 * i); }
    return value;
}

// 표준 RIFF WAV(16비트 PCM, 모노 또는 스테레오)를 읽어 -1 ~ 1의 모노 표본으로 바꾼다. 스테레오는 두 채널의 평균,
// 표본율이 다르면 가장 가까운 표본을 골라 SAMPLE_RATE로 맞춘다. 형식이 맞지 않으면 false.
static bool LoadWav(const std::filesystem::path &path, std::vector<float> &out)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) { return false; }
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (bytes.size() < 12 || std::string(bytes.begin(), bytes.begin() + 4) != "RIFF" || std::string(bytes.begin() + 8, bytes.begin() + 12) != "WAVE")
    {
        return false;
    }
    int channels = 0, rate = 0, bits = 0, format = 0;
    size_t dataAt = 0, dataSize = 0;
    // 청크: 이름 4바이트 + 크기 4바이트 + 내용(크기가 홀수면 1바이트 채움). fmt와 data만 쓰고 나머지(LIST 등)는 건너뛴다.
    for (size_t at = 12; at + 8 <= bytes.size();)
    {
        std::string id(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.begin() + static_cast<std::ptrdiff_t>(at + 4));
        size_t size = ReadLe(bytes, at + 4, 4), body = at + 8;
        if (body + size > bytes.size()) { size = bytes.size() - body; }
        if (id == "fmt " && size >= 16)
        {
            format = static_cast<int>(ReadLe(bytes, body, 2));
            channels = static_cast<int>(ReadLe(bytes, body + 2, 2));
            rate = static_cast<int>(ReadLe(bytes, body + 4, 4));
            bits = static_cast<int>(ReadLe(bytes, body + 14, 2));
        }
        if (id == "data")
        {
            dataAt = body;
            dataSize = size;
        }
        at = body + size + (size & 1u);
    }
    bool pcm = format == 1 || format == 0xFFFE; // 0xFFFE(확장 형식)도 16비트면 같은 PCM 배열이다.
    if (!pcm || bits != 16 || (channels != 1 && channels != 2) || rate < 4000 || dataSize == 0) { return false; }
    size_t frames = dataSize / (2u * static_cast<size_t>(channels));
    std::vector<float> mono(frames);
    for (size_t i = 0; i < frames; ++i)
    {
        float sum = 0.0f;
        for (int c = 0; c < channels; ++c)
        {
            auto value = static_cast<short>(ReadLe(bytes, dataAt + (i * static_cast<size_t>(channels) + static_cast<size_t>(c)) * 2, 2));
            sum += static_cast<float>(value) / 32768.0f;
        }
        mono[i] = sum / static_cast<float>(channels);
    }
    if (rate == SAMPLE_RATE)
    {
        out = std::move(mono);
        return !out.empty();
    }
    size_t count = static_cast<size_t>(static_cast<double>(frames) * SAMPLE_RATE / rate);
    out.resize(count);
    for (size_t i = 0; i < count; ++i)
    {
        size_t from = static_cast<size_t>(std::lround(static_cast<double>(i) * rate / SAMPLE_RATE));
        out[i] = mono[std::min(from, frames - 1)];
    }
    return !out.empty();
}

// 실행 파일 폴더(텍스처와 같은 방식) 또는 작업 폴더의 assets/sounds/<이름>.wav. 없으면 빈 경로(알림 없이).
static std::filesystem::path SoundPath(const char *name)
{
    std::string relative = std::string("assets/sounds/") + name + ".wav";
    const std::filesystem::path paths[]{ExecutableFolder() / relative, std::filesystem::path(relative)};
    for (const auto &path : paths)
    {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error)) { return path; }
    }
    return {};
}

// 처음 쓸 때 한 번 불러온다: 파일 → 합성 → 없음 순서. 주 스레드에서만 부른다.
static const Clip &GetClip(Sfx sfx)
{
    Clip &clip = clips[static_cast<int>(sfx)];
    if (clip.loaded) { return clip; }
    clip.loaded = true;
    std::filesystem::path path = SoundPath(SOUND_FILES[static_cast<int>(sfx)]);
    if (!path.empty() && LoadWav(path, clip.samples)) { clip.source = SoundSource::File; }
    else
    {
        if (!path.empty()) { std::cerr << "sound: " << path.string() << " 형식이 맞지 않아 합성 소리로 대신한다\n"; }
        clip.samples = Synthesize(sfx);
        clip.source = clip.samples.empty() ? SoundSource::None : SoundSource::Synth;
    }
    return clip;
}

// 파일 하나만 읽는 소리(아기 소리·음악 둘째 부분)를 처음 쓸 때 한 번 불러온다(주 스레드에서만). 없으면 빈 소리.
static const Clip &GetFileClip(Clip &clip, const std::string &name)
{
    if (clip.loaded) { return clip; }
    clip.loaded = true;
    std::filesystem::path path = SoundPath(name.c_str());
    if (!path.empty() && LoadWav(path, clip.samples)) { clip.source = SoundSource::File; }
    else { clip.samples.clear(); }
    return clip;
}

static const Clip &GetBabyClip(int kind, bool happy)
{
    int k = std::clamp(kind, 0, BABY_VOICE_KINDS - 1);
    std::string name = std::string("baby_") + BABY_VOICE_NAMES[k] + (happy ? "_happy" : "_cry");
    return GetFileClip(happy ? babyHappyClips[k] : babyCryClips[k], name);
}

// 음악 한 부분을 처음 쓸 때 한 번 불러온다(주 스레드에서만). 없거나 형식이 맞지 않으면 빈 소리(그 부분은 건너뛴다).
static const Clip &GetMusicPart(Music music, int part)
{
    int m = static_cast<int>(music);
    Clip &clip = musicClips[m][part];
    bool first = !clip.loaded;
    std::string name = std::string(MUSIC_FILES[m]) + MUSIC_PART_SUFFIX[part];
    GetFileClip(clip, name);
    if (first && part == 0 && clip.source != SoundSource::File && !SoundPath(name.c_str()).empty())
    {
        std::cerr << "sound: " << name << ".wav 형식이 맞지 않아 음악 없이 진행한다\n";
    }
    return clip;
}

static const Clip &GetMusicClip(Music music)
{
    return GetMusicPart(music, 0);
}

// 이을 수 있는 부분인가: 겹쳐 넘어가는 시간의 두 배보다 길어야 한다(짧으면 넘어가는 중에 또 넘어가게 된다).
static bool MusicPartUsable(int music, int part)
{
    const Clip &clip = musicClips[music][part];
    return clip.loaded && clip.samples.size() > static_cast<size_t>(MUSIC_FADE_TIME * RATE) * 2;
}

// part 다음에 이을 부분(있는 부분만 차례로 돌고, 다른 부분이 없으면 part 자신). 섞개 스레드에서도 부르므로
// 부분들은 PlayMusic이 주 스레드에서 미리 모두 불러 둔다(불러온 뒤에는 바뀌지 않는다).
static int NextMusicPart(int music, int part)
{
    for (int step = 1; step < MUSIC_PARTS; ++step)
    {
        int candidate = (part + step) % MUSIC_PARTS;
        if (MusicPartUsable(music, candidate)) { return candidate; }
    }
    return part;
}

// ── 섞기 ──
// 합친 값 x를 장치로 보낼 값으로: KNEE까지는 그대로, 넘으면 tanh로 부드럽게 눌러 1에 다가가기만 한다(깨지는 소리 없음).
static float SoftClip(float x)
{
    float a = std::abs(x);
    if (a <= KNEE) { return x; }
    float pressed = KNEE + (1.0f - KNEE) * std::tanh((a - KNEE) / (1.0f - KNEE));
    return x < 0.0f ? -pressed : pressed;
}

// 표본 count개를 섞어 out에 쓴다(mixLock을 잡은 채로 부른다). 소리마다 재생 속도만큼 나아가며 이웃한 두 표본을 선형 보간한다.
static void MixBlock(short *out, int count)
{
    for (int i = 0; i < count; ++i)
    {
        float sum = 0.0f;
        for (Voice &voice : voices)
        {
            if (!voice.active) { continue; }
            const std::vector<float> &s = voice.clip->samples;
            size_t at = static_cast<size_t>(voice.position);
            if (at + 1 >= s.size())
            {
                voice.active = false;
                continue;
            }
            float f = static_cast<float>(voice.position - static_cast<double>(at));
            sum += (s[at] + (s[at + 1] - s[at]) * f) * voice.gain;
            voice.position += voice.step;
        }
        // 주변음: 크기를 목표 쪽으로 천천히(약 0.2초) 옮긴다. 0이면 위치도 멈춘다(일시정지에서 이어 간다). 끝에 닿으면 처음으로.
        ambienceLevel += (ambienceTarget - ambienceLevel) * 0.0003f;
        if (ambienceClip && ambienceLevel > 0.0005f)
        {
            const std::vector<float> &s = ambienceClip->samples;
            size_t at = static_cast<size_t>(ambiencePosition) % s.size();
            sum += s[at] * ambienceLevel * SOUND_GAINS[static_cast<int>(Sfx::Ambience)];
            ambiencePosition = static_cast<double>((at + 1) % s.size());
        }
        // 음악: 크기 배율을 목표 쪽으로 천천히(약 0.3초) 옮기고, 덱마다 겹쳐 넘어가는 비율(fade)을 일정하게 옮긴다.
        // 두 곡은 서로 다른 소리라 겹치는 동안 크기 합이 줄지 않도록 sin(fade × 90°)로 더한다(같은 힘 크로스페이드).
        musicLevel += (musicTarget - musicLevel) * 0.00015f;
        const float fadeStep = 1.0f / (MUSIC_FADE_TIME * RATE);
        for (MusicDeck &deck : musicDecks)
        {
            if (!deck.clip) { continue; }
            if (deck.fade < deck.fadeTarget) { deck.fade = std::min(deck.fadeTarget, deck.fade + fadeStep); }
            else if (deck.fade > deck.fadeTarget) { deck.fade = std::max(deck.fadeTarget, deck.fade - fadeStep); }
            if (deck.fade <= 0.0f && deck.fadeTarget <= 0.0f)
            {
                deck.clip = nullptr; // 다 줄어든 곡은 내려놓는다.
                continue;
            }
            const std::vector<float> &s = deck.clip->samples;
            size_t at = static_cast<size_t>(deck.position) % s.size();
            sum += s[at] * std::sin(deck.fade * 1.5707963f) * musicLevel * MUSIC_GAIN;
            deck.position = static_cast<double>((at + 1) % s.size());
            // 부분 잇기(A → B → C → D → A …, 있는 부분만): 지금 커져 있는 부분이 끝나기 MUSIC_FADE_TIME 전에 다른 덱에서
            // 다음 부분을 처음부터 올리고 이 덱은 줄인다(곡 바꾸기와 같은 크로스페이드). 다음 부분이 없으면 위의 % 로 같은 부분을 되풀이한다.
            if (deck.chain && deck.fadeTarget >= 1.0f && at + 1 == s.size() - static_cast<size_t>(MUSIC_FADE_TIME * RATE))
            {
                int nextPart = NextMusicPart(deck.music, deck.part);
                if (nextPart != deck.part)
                {
                    MusicDeck &other = &deck == &musicDecks[0] ? musicDecks[1] : musicDecks[0];
                    other = MusicDeck{&musicClips[deck.music][nextPart], 0.0, 0.0f, 1.0f, deck.music, nextPart, true};
                    deck.fadeTarget = 0.0f;
                    deck.chain = false; // 줄어드는 동안 끝에 닿아도 다시 잇지 않는다.
                }
            }
        }
        float mixed = sum * MASTER;
        peakBeforeClip = std::max(peakBeforeClip, std::abs(mixed));
        if (std::abs(mixed) > 1.0f) { ++overflowSamples; }
        // 전체 소리 크기: 마지막 단계에서 곱한다(누르기 전 값은 그대로라 넘침 검사는 크기와 상관없다).
        volumeLevel += (volumeTarget - volumeLevel) * 0.001f;
        float value = SoftClip(mixed) * volumeLevel * outputGain;
        peakOutput = std::max(peakOutput, std::abs(value));
        out[i] = static_cast<short>(std::lround(std::clamp(value, -1.0f, 1.0f) * 32767.0f));
    }
}

// 섞개 스레드: 장치가 버퍼를 다 내보냈다는 이벤트를 기다렸다가, 끝난 버퍼(WHDR_DONE)를 다시 채워 넘긴다.
static void MixThreadMain()
{
    while (mixRunning.load())
    {
        WaitForSingleObject(bufferDone, 50);
        for (WAVEHDR &header : headers)
        {
            if (!mixRunning.load()) { break; }
            if ((header.dwFlags & WHDR_DONE) == 0) { continue; }
            {
                std::lock_guard<std::mutex> guard(mixLock);
                MixBlock(reinterpret_cast<short *>(header.lpData), BUFFER_SAMPLES);
            }
            header.dwFlags &= ~static_cast<DWORD>(WHDR_DONE);
            waveOutWrite(device, &header, sizeof(WAVEHDR));
        }
    }
}

// 장치를 열고(22050Hz, 16비트, 모노) 버퍼를 모두 채워 넘긴 뒤 섞개 스레드를 띄운다. 이미 열었거나 실패했으면 그대로.
static bool offlineMix = false; // 영상 캡처: 장치 없이 MixOffline으로만 섞는다.

static bool OpenDevice()
{
    if (device || offlineMix) { return true; }
    if (deviceFailed) { return false; }
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = SAMPLE_RATE;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 2;
    format.nAvgBytesPerSec = SAMPLE_RATE * 2;
    bufferDone = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!bufferDone || waveOutOpen(&device, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(bufferDone), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR)
    {
        std::cerr << "sound: 소리 장치를 열지 못해 효과음 없이 진행한다\n";
        device = nullptr;
        if (bufferDone) { CloseHandle(bufferDone); }
        bufferDone = nullptr;
        deviceFailed = true;
        return false;
    }
    for (int i = 0; i < BUFFER_COUNT; ++i)
    {
        headers[i] = WAVEHDR{};
        headers[i].lpData = reinterpret_cast<LPSTR>(buffers[i]);
        headers[i].dwBufferLength = sizeof(buffers[i]);
        waveOutPrepareHeader(device, &headers[i], sizeof(WAVEHDR));
        {
            std::lock_guard<std::mutex> guard(mixLock);
            MixBlock(buffers[i], BUFFER_SAMPLES);
        }
        waveOutWrite(device, &headers[i], sizeof(WAVEHDR));
    }
    mixRunning = true;
    mixThread = std::thread(MixThreadMain);
    return true;
}

// 스레드를 멈추고, 장치에 넘긴 버퍼를 모두 돌려받은 뒤(waveOutReset) 머리말을 풀고 닫는다. 성공하면 true.
static bool CloseDevice()
{
    if (!device) { return true; }
    mixRunning = false;
    SetEvent(bufferDone);
    if (mixThread.joinable()) { mixThread.join(); }
    bool ok = waveOutReset(device) == MMSYSERR_NOERROR;
    for (WAVEHDR &header : headers) { ok = waveOutUnprepareHeader(device, &header, sizeof(WAVEHDR)) == MMSYSERR_NOERROR && ok; }
    ok = waveOutClose(device) == MMSYSERR_NOERROR && ok;
    device = nullptr;
    CloseHandle(bufferDone);
    bufferDone = nullptr;
    return ok;
}

// 빈 자리에 소리를 넣는다. 자리가 없으면 가장 먼저 시작한 소리를 끊고 그 자리에 넣는다(mixLock을 잡은 채로 부른다).
// 발굽은 이미 MAX_HOOVES개가 나고 있으면 가장 오래된 발굽 자리를 쓴다.
static void StartVoice(const Clip &clip, float gain, float pitch, bool hoof = false)
{
    Voice *slot = nullptr, *oldestHoof = nullptr;
    int hooves = 0;
    for (Voice &voice : voices)
    {
        if (voice.active && voice.hoof)
        {
            ++hooves;
            if (!oldestHoof || voice.order < oldestHoof->order) { oldestHoof = &voice; }
        }
    }
    if (hoof && hooves >= MAX_HOOVES) { slot = oldestHoof; }
    else
    {
        for (Voice &voice : voices)
        {
            if (!voice.active) { slot = &voice; break; }
            if (!slot || voice.order < slot->order) { slot = &voice; }
        }
    }
    *slot = Voice{&clip, 0.0, std::clamp(pitch, 0.25f, 4.0f), gain, true, hoof, ++voiceOrder};
}

void PlaySfx(Sfx sfx, float gain, float pitch)
{
    if (muted || sfx == Sfx::Count || sfx == Sfx::Ambience) { return; }
    const Clip &clip = GetClip(sfx);
    if (clip.samples.size() < 2 && FallbackSfx(sfx) != Sfx::Count)
    {
        PlaySfx(FallbackSfx(sfx), gain, pitch); // 파일이 없는 새 소리: 예전에 쓰던 소리로 대신한다.
        return;
    }
    if (clip.samples.size() < 2 || !OpenDevice()) { return; }
    std::lock_guard<std::mutex> guard(mixLock);
    bool hoof = sfx == Sfx::Hoof1 || sfx == Sfx::Hoof2 || sfx == Sfx::Hoof3;
    StartVoice(clip, gain * SOUND_GAINS[static_cast<int>(sfx)], pitch, hoof);
}

void PlayBabyVoice(int kind, bool happy, float gain, float pitch)
{
    if (muted) { return; }
    const Clip &clip = GetBabyClip(kind, happy);
    if (clip.samples.size() < 2)
    {
        // 종류별 파일이 없으면: 울음은 공통 울음으로, 기쁜 소리는 내지 않는다(구한 순간에는 rescue가 따로 난다).
        if (!happy) { PlaySfx(Sfx::BabyCry, gain, pitch); }
        return;
    }
    if (!OpenDevice()) { return; }
    std::lock_guard<std::mutex> guard(mixLock);
    StartVoice(clip, gain * (happy ? BABY_HAPPY_GAIN : BABY_CRY_GAIN), pitch);
}

// 0 ~ 1의 고른 난수(발굽 변화용).
static float Random01()
{
    return Noise() * 0.5f + 0.5f;
}

void PlayHoof(int animal)
{
    // 종류마다 음색: 가젤은 가볍고 높게, 들소는 묵직하게, 코끼리는 낮고 크게, 하마는 둔하게(재생 속도와 크기).
    static const float BASE_PITCH[4]{1.18f, 0.95f, 0.78f, 0.88f};
    static const float BASE_GAIN[4]{0.8f, 1.0f, 1.15f, 0.95f};
    static int next = 0;
    int type = std::clamp(animal, 0, 3);
    Sfx hoof = static_cast<Sfx>(static_cast<int>(Sfx::Hoof1) + next);
    next = (next + 1) % 3;
    float semitone = Random01() * 2.0f - 1.0f;           // -1 ~ +1반음
    float decibel = Random01() * 4.0f - 2.0f;            // -2 ~ +2dB
    PlaySfx(hoof, BASE_GAIN[type] * std::pow(10.0f, decibel / 20.0f), BASE_PITCH[type] * std::pow(2.0f, semitone / 12.0f));
}

void SetAmbienceLevel(float level)
{
    if (muted) { return; }
    const Clip &clip = GetClip(Sfx::Ambience);
    if (clip.samples.size() < 2) { return; } // 주변음 파일이 없으면(합성도 없다) 아무것도 하지 않는다.
    if (level > 0.0f && !OpenDevice()) { return; }
    std::lock_guard<std::mutex> guard(mixLock);
    ambienceClip = &clip;
    ambienceTarget = std::clamp(level, 0.0f, 1.0f);
}

// 곡 바꾸기(mixLock을 잡은 채로 부른다): 지금 곡이 있는 덱은 줄이고, 다른 덱(비었거나 줄어드는 중인 덱)에 새 곡을 처음부터 올린다.
// 새 곡이 이미 줄어드는 중인 덱에 있으면(되돌아온 경우) 그 덱(둘이면 더 큰 덱)을 다시 올려 하던 부분부터 이어 간다.
// clip은 그 곡의 첫째 부분(없으면 nullptr = 앞 곡만 줄이고 조용히).
static void SwitchMusic(int music, const Clip *clip)
{
    if (music == currentMusic) { return; }
    currentMusic = music;
    MusicDeck *rising = nullptr;
    for (MusicDeck &deck : musicDecks)
    {
        if (clip && deck.clip && deck.music == music && (!rising || deck.fade > rising->fade)) { rising = &deck; }
    }
    for (MusicDeck &deck : musicDecks)
    {
        if (&deck != rising) { deck.fadeTarget = 0.0f; }
        if (&deck != rising) { deck.chain = false; }
    }
    if (!clip) { return; }
    if (!rising)
    {
        // 빈 덱을 쓰고, 둘 다 차 있으면 더 작은(더 많이 줄어든) 덱을 끊고 쓴다.
        rising = !musicDecks[0].clip ? &musicDecks[0] : !musicDecks[1].clip ? &musicDecks[1]
                 : (musicDecks[0].fade <= musicDecks[1].fade ? &musicDecks[0] : &musicDecks[1]);
        *rising = MusicDeck{clip, 0.0, 0.0f, 0.0f, music, 0, true};
    }
    rising->fadeTarget = 1.0f;
    rising->chain = true; // 되돌아온 부분도 다시 다음 부분으로 이어 가게.
}

void PlayMusic(Music music)
{
    if (muted || music == Music::Count) { return; }
    const Clip &clip = GetMusicClip(music);
    if (clip.samples.size() < 2)
    {
        std::lock_guard<std::mutex> guard(mixLock);
        SwitchMusic(static_cast<int>(music), nullptr); // 파일이 없는 곡: 앞 곡만 줄이고 조용히.
        return;
    }
    for (int part = 1; part < MUSIC_PARTS; ++part) { GetMusicPart(music, part); } // 이을 부분을 미리 모두 불러 둔다(없으면 빈 소리).
    if (!OpenDevice()) { return; }
    std::lock_guard<std::mutex> guard(mixLock);
    SwitchMusic(static_cast<int>(music), &clip);
}

void SetMusicLevel(float level)
{
    if (muted) { return; }
    std::lock_guard<std::mutex> guard(mixLock);
    musicTarget = std::clamp(level, 0.0f, 1.0f);
}

void SetMasterVolume(float volume)
{
    std::lock_guard<std::mutex> guard(mixLock);
    volumeTarget = std::clamp(volume, 0.0f, 1.0f);
}

void SetSoundMuted(bool value)
{
    muted = value;
    if (!muted) { return; }
    std::lock_guard<std::mutex> guard(mixLock);
    for (Voice &voice : voices) { voice.active = false; }
    ambienceTarget = 0.0f;
    for (MusicDeck &deck : musicDecks) { deck = MusicDeck{}; }
    currentMusic = -1;
}

void ShutdownSound()
{
    CloseDevice();
}

void SetSoundOffline(bool offline)
{
    offlineMix = offline;
}

void MixOffline(std::vector<short> &out, int count)
{
    if (count <= 0) { return; }
    size_t at = out.size();
    out.resize(at + static_cast<size_t>(count));
    std::lock_guard<std::mutex> guard(mixLock);
    MixBlock(out.data() + at, count);
}

// ── --soundtest ──
static const char *SourceName(SoundSource source)
{
    switch (source)
    {
    case SoundSource::File: return "파일";
    case SoundSource::Synth: return "합성";
    default: return "없음";
    }
}

int RunSoundTest()
{
    int failures = 0, files = 0, synths = 0, missing = 0;
    std::printf("%-12s %-4s %7s %7s %7s\n", "소리", "출처", "길이(s)", "최대", "x크기");
    for (int i = 0; i < static_cast<int>(Sfx::Count); ++i)
    {
        const Clip &clip = GetClip(static_cast<Sfx>(i));
        float peak = 0.0f;
        bool finite = true;
        for (float sample : clip.samples)
        {
            finite = finite && std::isfinite(sample);
            peak = std::max(peak, std::abs(sample));
        }
        float scaled = peak * SOUND_GAINS[i] * MASTER;
        std::printf("%-12s %-4s %7.2f %7.3f %7.3f%s\n", SOUND_FILES[i], SourceName(clip.source),
                    static_cast<double>(clip.samples.size()) / RATE, static_cast<double>(peak), static_cast<double>(scaled),
                    scaled > 1.0f ? "  넘침" : "");
        if (!finite || scaled > 1.0f) { ++failures; } // 한 소리만으로 넘치거나 값이 깨졌으면 실패.
        files += clip.source == SoundSource::File ? 1 : 0;
        synths += clip.source == SoundSource::Synth ? 1 : 0;
        missing += clip.source == SoundSource::None ? 1 : 0;
    }
    std::printf("파일 %d, 합성 %d, 없음 %d (없음은 알림이며 실패가 아니다)\n", files, synths, missing);

    // 배경 음악: 파일에서 읽었는지, 길이·최대 진폭, 기본 크기(MUSIC_GAIN)를 곱한 값, 반복 이음매(끝 → 처음)의 표본 차.
    int musicFiles = 0;
    for (int i = 0; i < static_cast<int>(Music::Count); ++i)
    {
        const Clip &clip = GetMusicClip(static_cast<Music>(i));
        float peak = 0.0f;
        bool finite = true;
        for (float sample : clip.samples)
        {
            finite = finite && std::isfinite(sample);
            peak = std::max(peak, std::abs(sample));
        }
        float seam = clip.samples.size() >= 2 ? std::abs(clip.samples.back() - clip.samples.front()) : 0.0f;
        float scaled = peak * MUSIC_GAIN * MASTER;
        std::printf("%-12s %-4s %7.2f %7.3f %7.3f  이음매 차 %.3f\n", MUSIC_FILES[i], SourceName(clip.source),
                    static_cast<double>(clip.samples.size()) / RATE, static_cast<double>(peak), static_cast<double>(scaled),
                    static_cast<double>(seam));
        if (!finite || scaled > 1.0f) { ++failures; }
        musicFiles += clip.source == SoundSource::File ? 1 : 0;
    }
    std::printf("음악 파일 %d / %d (없는 곡은 음악 없이 넘어간다)\n", musicFiles, static_cast<int>(Music::Count));

    // V7 새 이름: 음악 둘째 부분, 아기 종류별 울음·기쁜 소리. "파일 / 없음"만 알린다(없음은 실패가 아니다. 대신하는 소리가 난다).
    int newFiles = 0, newCount = 0;
    auto reportFile = [&](const std::string &name, const Clip &clip, float gain) {
        float peak = 0.0f;
        bool finite = true;
        for (float sample : clip.samples)
        {
            finite = finite && std::isfinite(sample);
            peak = std::max(peak, std::abs(sample));
        }
        float scaled = peak * gain * MASTER;
        std::printf("%-20s %-4s %7.2f %7.3f %7.3f\n", name.c_str(), SourceName(clip.source), static_cast<double>(clip.samples.size()) / RATE,
                    static_cast<double>(peak), static_cast<double>(scaled));
        if (!finite || scaled > 1.0f) { ++failures; }
        newFiles += clip.source == SoundSource::File ? 1 : 0;
        ++newCount;
    };
    for (int i = 0; i < static_cast<int>(Music::Count); ++i)
    {
        for (int part = 1; part < MUSIC_PARTS; ++part)
        {
            reportFile(std::string(MUSIC_FILES[i]) + MUSIC_PART_SUFFIX[part], GetMusicPart(static_cast<Music>(i), part), MUSIC_GAIN);
        }
    }
    for (int k = 0; k < BABY_VOICE_KINDS; ++k)
    {
        reportFile(std::string("baby_") + BABY_VOICE_NAMES[k] + "_cry", GetBabyClip(k, false), BABY_CRY_GAIN);
        reportFile(std::string("baby_") + BABY_VOICE_NAMES[k] + "_happy", GetBabyClip(k, true), BABY_HAPPY_GAIN);
    }
    std::printf("새 소리 파일 %d / %d (hippo_rush는 위 표. 없으면 charge로 대신)\n", newFiles, newCount);

    // 1) 장치 없이 섞기만: 있는 소리를 모두 한꺼번에(가장 나쁜 겹침) + 주변음 + 음악, 2초 분량.
    //    음악은 스테이지 1 곡으로 시작해 0.7초에 메뉴 곡으로 바꿔, 두 곡이 겹쳐 넘어가는 동안까지 함께 섞는다.
    int crossfadeBlocks = 0;
    {
        std::lock_guard<std::mutex> guard(mixLock);
        for (int i = 0; i < static_cast<int>(Sfx::Count); ++i)
        {
            if (i != static_cast<int>(Sfx::Ambience) && clips[i].samples.size() >= 2) { StartVoice(clips[i], SOUND_GAINS[i], 1.0f); }
        }
        if (clips[static_cast<int>(Sfx::Ambience)].samples.size() >= 2)
        {
            ambienceClip = &clips[static_cast<int>(Sfx::Ambience)];
            ambienceTarget = ambienceLevel = 1.0f;
        }
        const Clip &first = musicClips[static_cast<int>(Music::Stage1)][0], &second = musicClips[static_cast<int>(Music::Menu)][0];
        musicTarget = musicLevel = 1.0f;
        if (first.samples.size() >= 2) { SwitchMusic(static_cast<int>(Music::Stage1), &first); }
        short block[BUFFER_SAMPLES];
        const int blocks = SAMPLE_RATE * 2 / BUFFER_SAMPLES, switchAt = static_cast<int>(0.7f * RATE) / BUFFER_SAMPLES;
        for (int n = 0; n < blocks; ++n)
        {
            if (n == switchAt && second.samples.size() >= 2) { SwitchMusic(static_cast<int>(Music::Menu), &second); }
            MixBlock(block, BUFFER_SAMPLES);
            if (musicDecks[0].clip && musicDecks[1].clip) { ++crossfadeBlocks; } // 두 곡이 함께 나는 블록.
        }
        for (MusicDeck &deck : musicDecks) { deck = MusicDeck{}; }
        currentMusic = -1;
    }
    std::printf("섞기(동시 %d개 + 주변음 + 음악, 2초): 누르기 전 최대 %.3f, 1을 넘은 표본 %llu개, 내보낸 최대 %.3f\n", MAX_VOICES,
                static_cast<double>(peakBeforeClip), overflowSamples, static_cast<double>(peakOutput));
    std::printf("음악 크로스페이드: 두 곡이 함께 난 시간 %.2f초(목표 %.1f초)\n",
                static_cast<double>(crossfadeBlocks * BUFFER_SAMPLES) / RATE, static_cast<double>(MUSIC_FADE_TIME));
    if (peakOutput > 1.0f) { ++failures; }
    if (musicFiles >= 2 && std::abs(static_cast<float>(crossfadeBlocks * BUFFER_SAMPLES) / RATE - MUSIC_FADE_TIME) > 0.05f) { ++failures; }

    // 음악 부분 잇기(V8): 곡마다 지금 부분의 끝 1초 전에서 시작해 2초 섞기를 되풀이하면, 끝나기 0.6초 전에 다음 부분이 처음부터
    // 올라오고 겹치는 시간이 MUSIC_FADE_TIME이며, 넘어간 부분이 있는 부분의 차례(A → B → C → D → A, 없는 부분은 건너뜀)와 같아야 한다.
    // 첫째 부분만 있는 곡은 건너뛴다.
    for (int m = 0; m < static_cast<int>(Music::Count); ++m)
    {
        std::lock_guard<std::mutex> guard(mixLock);
        std::vector<int> parts; // 있는 부분 번호(차례대로).
        for (int part = 0; part < MUSIC_PARTS; ++part)
        {
            if (MusicPartUsable(m, part)) { parts.push_back(part); }
        }
        if (parts.size() < 2 || parts[0] != 0)
        {
            std::printf("음악 잇기 %-14s 부분 %zu개, 잇기 검사는 건너뛴다(알림)\n", MUSIC_FILES[m], parts.size());
            continue;
        }
        for (Voice &voice : voices) { voice.active = false; }
        const Clip &partA = musicClips[m][0];
        musicDecks[0] = MusicDeck{&partA, static_cast<double>(partA.samples.size() - static_cast<size_t>(RATE)), 1.0f, 1.0f, m, 0, true};
        musicDecks[1] = MusicDeck{};
        currentMusic = m;
        std::string order = "A";
        bool ok = true;
        float worstOverlap = 0.0f;
        for (size_t k = 1; k <= parts.size(); ++k) // 마지막 한 번은 처음 부분(A)으로 돌아오는지.
        {
            short block[BUFFER_SAMPLES];
            int together = 0;
            for (int n = 0; n < SAMPLE_RATE * 2 / BUFFER_SAMPLES; ++n)
            {
                MixBlock(block, BUFFER_SAMPLES);
                if (musicDecks[0].clip && musicDecks[1].clip) { ++together; }
            }
            MusicDeck &left = musicDecks[0].clip ? musicDecks[0] : musicDecks[1];
            int expected = parts[k % parts.size()];
            bool single = !(musicDecks[0].clip && musicDecks[1].clip) && left.clip && left.part == expected && left.chain;
            float overlap = static_cast<float>(together * BUFFER_SAMPLES) / RATE;
            worstOverlap = std::max(worstOverlap, std::abs(overlap - MUSIC_FADE_TIME));
            order += " → ";
            order += static_cast<char>('A' + (left.clip ? left.part : 0));
            if (!single || std::abs(overlap - MUSIC_FADE_TIME) > 0.05f)
            {
                ok = false;
                break;
            }
            left.position = static_cast<double>(left.clip->samples.size() - static_cast<size_t>(RATE)); // 다음 넘김 1초 전으로.
        }
        std::printf("음악 잇기 %-14s %s, 겹친 시간 오차 최대 %.2f초 %s\n", MUSIC_FILES[m], order.c_str(), static_cast<double>(worstOverlap),
                    ok ? "통과" : "실패");
        if (!ok) { ++failures; }
        for (MusicDeck &deck : musicDecks) { deck = MusicDeck{}; }
        currentMusic = -1;
    }

    // 발굽 10번을 한꺼번에: 발굽 자리는 MAX_HOOVES개를 넘지 않는다.
    {
        std::lock_guard<std::mutex> guard(mixLock);
        for (Voice &voice : voices) { voice.active = false; }
        const Clip &hoof = clips[static_cast<int>(Sfx::Hoof1)];
        int hooves = 0;
        if (hoof.samples.size() >= 2)
        {
            for (int i = 0; i < 10; ++i) { StartVoice(hoof, 1.0f, 1.0f, true); }
            for (const Voice &voice : voices) { hooves += voice.active && voice.hoof ? 1 : 0; }
            std::printf("발굽 10번 동시: 발굽 자리 %d개(최대 %d)\n", hooves, MAX_HOOVES);
            if (hooves > MAX_HOOVES) { ++failures; }
        }
    }

    // 2) 실제 장치로 2초(출력 크기 0이라 소리는 나지 않는다): 열고, 스레드가 버퍼를 돌리고, 깨끗이 닫히는지.
    outputGain = 0.0f;
    {
        std::lock_guard<std::mutex> guard(mixLock);
        for (int i = 0; i < static_cast<int>(Sfx::Count); ++i)
        {
            if (i != static_cast<int>(Sfx::Ambience) && clips[i].samples.size() >= 2) { StartVoice(clips[i], SOUND_GAINS[i], 1.0f); }
        }
        const Clip &music = musicClips[static_cast<int>(Music::Stage2)][0];
        if (music.samples.size() >= 2) { SwitchMusic(static_cast<int>(Music::Stage2), &music); }
    }
    if (OpenDevice())
    {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        bool closed = CloseDevice();
        std::printf("장치: 2초 동안 섞개 스레드 실행, 닫기 %s\n", closed ? "성공" : "실패");
        if (!closed) { ++failures; }
    }
    else { std::printf("장치: 소리 장치를 열 수 없어 장치 검사는 건너뛴다(알림)\n"); }
    std::printf(failures == 0 ? "SOUNDTEST OK (0 failed)\n" : "SOUNDTEST FAILED (%d failed)\n", failures);
    return failures;
}
