// 효과음. 소리는 assets/sounds/<이름>.wav(16비트 PCM)에서 읽고, 파일이 없으면 코드로 만든 파형(사인파·잡음)으로 대신한다.
// 여러 소리가 겹쳐 나도록 Windows의 waveOut으로 작은 섞개(mixer)를 돌린다: 버퍼 몇 개를 돌려 가며 채워 장치에 넘기고,
// 채울 때 지금 나는 소리(최대 MAX_VOICES개)를 더한 뒤 넘치는 부분을 부드럽게 눌러 깨지지 않게 한다(docs/IMPLEMENTATION_NOTES.md).
#pragma once
#include <vector>

// 순서는 Sound.cpp의 SOUND_FILES(파일 이름)·크기 표와 같다.
enum class Sfx
{
    Start, Jump, Land, Leap, Charge, RockBreak, LogBreak, Hurt, Clear, Fail, Pause, Spray, Splash,
    Hoof1, Hoof2, Hoof3, Fork, Rescue, BabyCry, Oncoming, TrickStart, TrickDone, Score,
    MenuMove, MenuSelect, MenuLocked, Lap, NewRecord, FireOut, RiverCross, Ambience, LeapLand, Countdown,
    HippoRush, // V7: 하마 가속(파일이 없으면 들소의 charge를 낸다).
    Count
};

// 소리 하나를 낸다. gain은 소리별 크기 표에 곱하는 배율, pitch는 재생 속도(1 = 그대로, 높이면 높고 짧아진다).
void PlaySfx(Sfx sfx, float gain = 1.0f, float pitch = 1.0f);
// 발굽 소리 한 번: 파일 3개를 돌려 가며, 낼 때마다 높낮이 ±1반음·크기 ±2dB를 바꾼다. animal은 AnimalType 번호(종류마다 음색이 조금 다르다).
void PlayHoof(int animal);
// 아기 동물 소리(V7): kind는 BabyKind 번호(0~8). happy면 구한 순간의 기쁜 소리(baby_<종류>_happy.wav, 없으면 내지 않는다),
// 아니면 울음(baby_<종류>_cry.wav, 없으면 공통 baby_cry). gain은 기본 크기(울음 0.5, 기쁜 소리 0.6)에 곱하는 배율.
void PlayBabyVoice(int kind, bool happy, float gain = 1.0f, float pitch = 1.0f);
// 주변음(불 타는 소리 + 바람, 반복)의 크기: 0이면 멈춘다(일시정지), 1이면 플레이 중의 크기. 섞개가 부드럽게 옮겨 간다.
void SetAmbienceLevel(float level);

// 배경 음악(assets/sounds/music_<이름>.wav, 끝에서 처음으로 이어 반복). 순서는 Sound.cpp의 MUSIC_FILES와 같다.
// Record(V8)는 기록 모드 곡(바퀴가 바뀌어도 끊지 않고 이어 간다).
enum class Music { Menu, Stage1, Stage2, Stage3, Record, Count };
// 곡을 바꾼다(같은 곡이면 그대로 이어 간다). 바뀌면 약 0.6초 동안 앞 곡은 줄고 새 곡은 처음부터 커진다(크로스페이드).
// 파일이 없으면 음악 없이 조용히 넘어간다. 한 곡은 부분 넷까지(music_<이름>.wav, _b, _c, _d): 지금 부분이 끝나기 0.6초 전부터
// 있는 다음 부분으로 겹쳐 넘어가고, 마지막 부분 다음은 첫째로 돌아간다(A → B → C → D → A …, 없는 부분은 건너뛴다).
// 첫째만 있으면 첫째만 되풀이한다.
void PlayMusic(Music music);
// 음악 크기 배율(1 = 기본, 일시정지·안내 종이·결과 화면에서는 낮춘다). 섞개가 약 0.3초에 걸쳐 부드럽게 옮겨 간다.
void SetMusicLevel(float level);
void SetSoundMuted(bool muted);
// 전체 소리 크기(0 ~ 1). 섞개의 마지막 단계(누르기 뒤, 장치로 보내기 직전)에 곱해 음악·주변음·효과음이 함께 줄어든다.
// 섞개가 약 0.05초에 걸쳐 부드럽게 옮겨 가 바꾸는 순간 딸깍 소리가 나지 않는다.
void SetMasterVolume(float volume);
// 프로그램을 끝낼 때 한 번: 섞개 스레드를 멈추고 장치를 닫는다.
void ShutdownSound();
// 영상 캡처(V8, --capture): 켜면 소리 장치를 열지 않고(스피커로 내지 않는다), 섞개는 MixOffline을 부를 때만 돈다.
void SetSoundOffline(bool offline);
// 영상 캡처: 섞개로 표본 count개(22,050Hz, 16비트 모노)를 만들어 out 뒤에 붙인다. 프레임마다 22050 / fps개씩 부른다.
void MixOffline(std::vector<short> &out, int count);
constexpr int SOUND_SAMPLE_RATE = 22050; // 섞개 표본율(Hz). Sound.cpp의 SAMPLE_RATE와 같다.
// --soundtest: 창 없이 모든 소리와 음악을 불러(파일 / 합성 / 없음) 길이·최대 진폭을 출력하고, 효과음 전부 + 주변음 + 음악
// (곡을 바꾸는 크로스페이드 포함)을 함께 섞어 넘치지 않는지 본 뒤, 섞개를 소리 없이 2초 돌려 닫는다. 실패 수를 반환.
int RunSoundTest();
