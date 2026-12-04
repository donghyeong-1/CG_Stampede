// 효과음. 소리는 assets/sounds/<이름>.wav(16비트 PCM)에서 읽고, 파일이 없으면 코드로 만든 파형(사인파·잡음)으로 대신한다.
// 여러 소리가 겹쳐 나도록 Windows의 waveOut으로 작은 섞개(mixer)를 돌린다: 버퍼 몇 개를 돌려 가며 채워 장치에 넘기고,
// 채울 때 지금 나는 소리(최대 MAX_VOICES개)를 더한 뒤 넘치는 부분을 부드럽게 눌러 깨지지 않게 한다(docs/IMPLEMENTATION_NOTES.md).
#pragma once

// 순서는 Sound.cpp의 SOUND_FILES(파일 이름)·크기 표와 같다.
enum class Sfx
{
    Start, Jump, Land, Leap, Charge, RockBreak, LogBreak, Hurt, Clear, Fail, Pause, Spray, Splash,
    Hoof1, Hoof2, Hoof3, Fork, Rescue, BabyCry, Oncoming, TrickStart, TrickDone, Score,
    MenuMove, MenuSelect, MenuLocked, Lap, NewRecord, FireOut, RiverCross, Ambience, LeapLand, Countdown,
    Count
};

// 소리 하나를 낸다. gain은 소리별 크기 표에 곱하는 배율, pitch는 재생 속도(1 = 그대로, 높이면 높고 짧아진다).
void PlaySfx(Sfx sfx, float gain = 1.0f, float pitch = 1.0f);
// 발굽 소리 한 번: 파일 3개를 돌려 가며, 낼 때마다 높낮이 ±1반음·크기 ±2dB를 바꾼다. animal은 AnimalType 번호(종류마다 음색이 조금 다르다).
void PlayHoof(int animal);
// 주변음(불 타는 소리 + 바람, 반복)의 크기: 0이면 멈춘다(일시정지), 1이면 플레이 중의 크기. 섞개가 부드럽게 옮겨 간다.
void SetAmbienceLevel(float level);
void SetSoundMuted(bool muted);
// 프로그램을 끝낼 때 한 번: 섞개 스레드를 멈추고 장치를 닫는다.
void ShutdownSound();
// --soundtest: 창 없이 모든 소리를 불러(파일 / 합성 / 없음) 길이·최대 진폭을 출력하고, 섞개를 소리 없이 2초 돌려 닫는다. 실패 수를 반환.
int RunSoundTest();
