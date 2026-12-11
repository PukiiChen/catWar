// audio.c - 音效（美術音效分支）
// 使用 raylib 執行期產生佔位音效（正弦波嗶聲），無需外部素材檔。
// 後續可替換為 LoadSound("assets/hit.wav") 等真實音效。
#include "raylib.h"
#include "game.h"
#include <math.h>
#include <stdint.h>

#define SAMPLE_RATE 22050

static Sound hitSound;
static bool audioReady = false;

// 產生一個短促的嗶聲 Wave（頻率 freq Hz，時長 dur 秒）
static Wave make_beep(float freq, float dur, float volume)
{
    int samples = (int)(SAMPLE_RATE * dur);
    Wave w = { 0 };
    w.frameCount = samples;
    w.sampleRate = SAMPLE_RATE;
    w.sampleSize = 16;
    w.channels = 1;
    int16_t *data = (int16_t*)MemAlloc(samples * sizeof(int16_t));
    for (int i = 0; i < samples; i++)
    {
        float t = (float)i / SAMPLE_RATE;
        // 線性衰減 envelopes
        float env = 1.0f - (float)i / samples;
        float s = sinf(2.0f * PI * freq * t) * env * volume * 32767.0f;
        data[i] = (int16_t)s;
    }
    w.data = data;
    return w;
}

void audio_init(void)
{
    Wave w = make_beep(440.0f, 0.08f, 0.4f);
    hitSound = LoadSoundFromWave(w);
    UnloadWave(w);
    audioReady = true;
}

void audio_play_hit(void)
{
    if (audioReady)
        PlaySound(hitSound);
}