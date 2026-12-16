// audio.c - 音效（美術音效分支）
// 使用 raylib 執行期產生佔位音效（正弦波嗶聲），無需外部素材檔。
// 後續可替換為 LoadSound("assets/hit.wav") 等真實音效。
#include "raylib.h"
#include "game.h"
#include <math.h>
#include <stdint.h>

#define SAMPLE_RATE 22050

static Sound hitSound  = { 0 };
static Sound denySound = { 0 };
static bool audioReady = false;

// 產生一個短促的嗶聲 Wave（頻率 freq Hz，時長 dur 秒）。
// 配置失敗時回傳 frameCount=0 的空 Wave，呼叫端需檢查。
static Wave make_beep(float freq, float dur, float volume)
{
    Wave w = { 0 };
    int samples = (int)(SAMPLE_RATE * dur);
    int16_t *data = (int16_t *)MemAlloc(samples * sizeof(int16_t));
    if (data == NULL) {           // 配置失敗：回傳空 Wave，避免 NULL 解引用
        TraceLog(LOG_WARNING, "AUDIO: MemAlloc failed for beep");
        return w;
    }
    w.frameCount = samples;
    w.sampleRate = SAMPLE_RATE;
    w.sampleSize = 16;
    w.channels = 1;
    for (int i = 0; i < samples; i++)
    {
        float t = (float)i / SAMPLE_RATE;
        // 線性衰減包絡
        float env = 1.0f - (float)i / samples;
        float s = sinf(2.0f * PI * freq * t) * env * volume * 32767.0f;
        data[i] = (int16_t)s;
    }
    w.data = data;
    return w;
}

// 載入一個嗶聲並存入 Sound；Wave 資料複製後立即釋放。
// 回傳 true 表示載入成功。
static bool load_beep(Sound *out, float freq, float dur, float volume)
{
    Wave w = make_beep(freq, dur, volume);
    if (w.frameCount == 0) return false;   // 配置失敗
    *out = LoadSoundFromWave(w);
    UnloadWave(w);
    return true;
}

// 初始化所有音效。可重複呼叫（會先釋放舊音效），具冪等性。
void audio_init(void)
{
    if (audioReady)
    {
        UnloadSound(hitSound);
        UnloadSound(denySound);
    }
    load_beep(&hitSound, 440.0f, 0.08f, 0.4f);   // 命中：高音短嗶
    load_beep(&denySound, 160.0f, 0.15f, 0.4f);  // 拒絕（錢不夠）：低音
    audioReady = true;
}

void audio_play_hit(void)
{
    if (audioReady)
        PlaySound(hitSound);
}

// 玩家動作被拒絕（例如金錢不足）時的音效
void audio_play_deny(void)
{
    if (audioReady)
        PlaySound(denySound);
}