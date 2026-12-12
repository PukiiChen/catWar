// audio.c - 音效（美術音效分支）
// 使用 raylib 執行期產生佔位音效（正弦/方波嗶聲、掃頻、音符序列），無需外部素材檔。
// 後續可替換為 LoadSound("assets/hit.wav") 等真實音效。
#include "raylib.h"
#include "game.h"
#include <math.h>
#include <stdint.h>

#define SAMPLE_RATE 22050

// 波形類型
typedef enum {
    WAVE_SINE,
    WAVE_SQUARE,
    WAVE_TRIANGLE
} WaveShape;

static Sound hitSound;     // 攻擊命中
static Sound spawnSound;   // 玩家出擊
static Sound deathSound;   // 單位死亡
static Sound deniedSound;  // 錢不夠
static Sound winSound;     // 勝利樂句
static Sound loseSound;    // 失敗樂句
static bool audioReady = false;

// 產生單個取樣值（phase 為 [0,1) 的相位）
static float wave_sample(WaveShape shape, float phase)
{
    switch (shape)
    {
        case WAVE_SQUARE:
            return (phase < 0.5f) ? 1.0f : -1.0f;
        case WAVE_TRIANGLE:
            if (phase < 0.25f) return 4.0f * phase;
            if (phase < 0.75f) return 2.0f - 4.0f * phase;
            return 4.0f * phase - 4.0f;
        case WAVE_SINE:
        default:
            return sinf(2.0f * PI * phase);
    }
}

// 配置一個 16-bit 單聲道 Wave
static Wave wave_alloc(int samples)
{
    Wave w = { 0 };
    w.frameCount = samples;
    w.sampleRate = SAMPLE_RATE;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = MemAlloc(samples * sizeof(int16_t));
    return w;
}

// 產生單音嗶聲（頻率 freq Hz、時長 dur 秒，線性衰減信封）
static Wave make_tone(float freq, float dur, float volume, WaveShape shape)
{
    int samples = (int)(SAMPLE_RATE * dur);
    Wave w = wave_alloc(samples);
    int16_t *data = (int16_t*)w.data;
    float phase = 0.0f;
    for (int i = 0; i < samples; i++)
    {
        phase = fmodf(phase + freq / SAMPLE_RATE, 1.0f);
        float env = 1.0f - (float)i / samples;   // 線性衰減
        data[i] = (int16_t)(wave_sample(shape, phase) * env * volume * 32767.0f);
    }
    return w;
}

// 產生掃頻（頻率由 freqStart 線性變化到 freqEnd）
static Wave make_sweep(float freqStart, float freqEnd, float dur, float volume, WaveShape shape)
{
    int samples = (int)(SAMPLE_RATE * dur);
    Wave w = wave_alloc(samples);
    int16_t *data = (int16_t*)w.data;
    float phase = 0.0f;
    for (int i = 0; i < samples; i++)
    {
        float frac = (float)i / samples;
        float freq = freqStart + (freqEnd - freqStart) * frac;
        phase = fmodf(phase + freq / SAMPLE_RATE, 1.0f);
        float env = 1.0f - frac;
        data[i] = (int16_t)(wave_sample(shape, phase) * env * volume * 32767.0f);
    }
    return w;
}

// 串接多個音符成一個 Wave（勝利/失敗樂句用），每個音符開頭加短 attack 避免爆音
static Wave make_sequence(const float *freqs, int noteCount, float noteDur, float volume, WaveShape shape)
{
    int noteSamples = (int)(SAMPLE_RATE * noteDur);
    Wave w = wave_alloc(noteSamples * noteCount);
    int16_t *data = (int16_t*)w.data;
    int attackSamples = (int)(SAMPLE_RATE * 0.005f);   // 5ms attack
    for (int n = 0; n < noteCount; n++)
    {
        float freq = freqs[n];
        float phase = 0.0f;
        int16_t *note = data + n * noteSamples;
        for (int i = 0; i < noteSamples; i++)
        {
            phase = fmodf(phase + freq / SAMPLE_RATE, 1.0f);
            float env = 1.0f - (float)i / noteSamples;  // 線性衰減
            if (i < attackSamples) env *= (float)i / attackSamples;
            note[i] = (int16_t)(wave_sample(shape, phase) * env * volume * 32767.0f);
        }
    }
    return w;
}

// 把合成好的 Wave 載入為 Sound
static Sound load_wave(Wave w)
{
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

void audio_init(void)
{
    hitSound    = load_wave(make_tone(440.0f, 0.08f, 0.40f, WAVE_SINE));
    spawnSound  = load_wave(make_tone(880.0f, 0.06f, 0.35f, WAVE_SINE));
    deathSound  = load_wave(make_sweep(600.0f, 200.0f, 0.15f, 0.35f, WAVE_SINE));
    deniedSound = load_wave(make_tone(150.0f, 0.10f, 0.30f, WAVE_SQUARE));

    const float winNotes[]  = { 523.25f, 659.25f, 784.0f, 1046.5f };   // C5 E5 G5 C6
    const float loseNotes[] = { 392.0f, 329.63f, 261.63f, 196.0f };    // G4 E4 C4 G3
    winSound  = load_wave(make_sequence(winNotes, 4, 0.12f, 0.35f, WAVE_SQUARE));
    loseSound = load_wave(make_sequence(loseNotes, 4, 0.15f, 0.35f, WAVE_SINE));

    audioReady = true;
}

void audio_play_hit(void)    { if (audioReady) PlaySound(hitSound); }
void audio_play_spawn(void)  { if (audioReady) PlaySound(spawnSound); }
void audio_play_death(void)  { if (audioReady) PlaySound(deathSound); }
void audio_play_denied(void) { if (audioReady) PlaySound(deniedSound); }
void audio_play_win(void)    { if (audioReady) PlaySound(winSound); }
void audio_play_lose(void)   { if (audioReady) PlaySound(loseSound); }
