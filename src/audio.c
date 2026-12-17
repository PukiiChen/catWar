// audio.c - 音效＋背景音樂（美術音效分支）
// 使用 raylib 執行期產生佔位音效（正弦/方波嗶聲、掃頻、音符序列、噪音咬碎）
// 與 BGM（A 小調五聲音階循環、方波主旋律＋正弦低音），無需外部素材檔。
// 後續可替換為 LoadSound("assets/hit.wav") 等真實音效。
#include "raylib.h"
#include "game.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#define SAMPLE_RATE 22050

// 波形類型
typedef enum {
    WAVE_SINE,
    WAVE_SQUARE,
    WAVE_TRIANGLE,
    WAVE_SAW,
    WAVE_BASS
} WaveShape;

static Sound hitSound;     // 攻擊命中
static Sound spawnSound;   // 玩家出擊
static Sound deathSound;   // 單位死亡
static Sound deniedSound;  // 錢不夠
static Sound winSound;     // 勝利樂句
static Sound loseSound;    // 失敗樂句
static Music bgm;          // 背景音樂（串流）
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
        case WAVE_SAW:
        {
            // 疊加前 4 次泛音、振幅依 1/n 衰減 -> 溫暖鋸齒感（無刺耳高頻）
            float s = 0.0f;
            for (int h = 1; h <= 4; h++)
                s += sinf(2.0f * PI * h * phase) / (float)h;
            return s * 0.5f;   // 正規化，避免比其他波形大
        }
        case WAVE_BASS:
        {
            // 正弦基頻＋2、3 次泛音（35%/15%）：小型喇叭也推得動，低音清楚
            float s = sinf(2.0f * PI * phase)
                    + 0.35f * sinf(4.0f * PI * phase)
                    + 0.15f * sinf(6.0f * PI * phase);
            return s * 0.65f;   // 正規化（峰值約 0.98）
        }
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

// 咬碎聲：先「破裂」後「反覆咀嚼」——開頭一瞬間明亮噪音 crack（咬破硬物），
// 接著 3 下低通噪音咀嚼爆音、音量遞減，模擬咬碎東西的過程。
static Wave make_crush(float dur, float volume)
{
    int samples = (int)(SAMPLE_RATE * dur);
    Wave w = wave_alloc(samples);
    int16_t *data = (int16_t*)w.data;
    uint32_t rng = 0x12345678u;        // 固定種子 -> 可重現
    float lp = 0.0f;                   // 單極低通狀態（咀嚼肉體用）
    const float cutoff = 0.40f;        // 低通係數（粗 granularity 但不糊）

    int crackSamples = (int)(SAMPLE_RATE * 0.007f);   // crack ~7ms
    int crunchSamples = samples - crackSamples;
    const int numCrunches = 3;
    int perCrunch = crunchSamples / numCrunches;
    int attackCrack  = (int)(SAMPLE_RATE * 0.0005f);  // 0.5ms attack
    int attackCrunch = (int)(SAMPLE_RATE * 0.001f);   // 1ms attack

    for (int i = 0; i < samples; i++)
    {
        // xorshift32 偽隨機數
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        float noise = (float)((int32_t)rng) / 2147483648.0f;   // [-1, 1)

        float env;
        float sig;

        if (i < crackSamples)
        {
            // Crack：未濾亮噪音＋極快衰減（咬破的那一刻）
            float frac = (float)i / crackSamples;
            env = 1.0f - frac;
            env *= env;
            if (i < attackCrack) env *= (float)i / attackCrack;
            sig = noise;                       // 未濾 -> 明亮清脆
        }
        else
        {
            // Crunch：低通噪音咀嚼爆音，每下音量遞減
            int ci = i - crackSamples;
            int crunchIdx = ci / perCrunch;
            if (crunchIdx >= numCrunches) crunchIdx = numCrunches - 1;
            int pos = ci - crunchIdx * perCrunch;
            float cfrac = (float)pos / perCrunch;

            env = 1.0f - cfrac;
            env *= env;
            if (pos < attackCrunch) env *= (float)pos / attackCrunch;
            env *= 1.0f - 0.3f * crunchIdx;    // 1.0 / 0.7 / 0.4

            lp += cutoff * (noise - lp);
            sig = lp;                          // 低通 -> 粗糙咀嚼感
        }

        data[i] = (int16_t)(sig * env * volume * 32767.0f);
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

// ---------------------------------------------------------------------------
// 背景音樂：A 小調五聲音階循環（120 BPM、8 小節 ≈ 16 秒），三層編制：
// 方波主旋律（延伸包絡）＋鋸齒波琶音伴奏（分散和弦）＋正弦低音線，
// 和弦走向 Am-Am-F-F-G-G-E-E，樂句尾用 G#4 製造懸念再解決——緊張但輕快。
// ---------------------------------------------------------------------------

// 包絡模式
enum { BGM_ENV_LEAD = 0, BGM_ENV_BASS = 1, BGM_ENV_PAD = 2, BGM_ENV_ARP = 3 };

// 把一個音符合成進指定緩衝區（從 offset 開始，長度 noteSamples）
static void bgm_add_note(float *buf, float freq, int offset, int noteSamples,
                         float volume, WaveShape shape, int envMode)
{
    float phase = 0.0f;
    // Attack 時間：主旋律快（2ms）、低音稍慢（5ms）、琶音快（3ms）、Pad 中（20ms）
    float attackSec = (envMode == BGM_ENV_LEAD) ? 0.002f
                    : (envMode == BGM_ENV_BASS) ? 0.005f
                    : (envMode == BGM_ENV_ARP)  ? 0.003f : 0.020f;
    int attack = (int)(SAMPLE_RATE * attackSec);

    for (int i = 0; i < noteSamples; i++)
    {
        phase = fmodf(phase + freq / SAMPLE_RATE, 1.0f);
        float frac = (float)i / noteSamples;
        float env;
        if (envMode == BGM_ENV_LEAD)
        {
            // 延伸包絡：維持大部分時值（微衰減）再快速釋放，音符互相銜接不留縫
            if (frac < 0.85f) env = 1.0f - 0.15f * (frac / 0.85f);
            else              env = 0.85f * (1.0f - (frac - 0.85f) / 0.15f);
        }
        else if (envMode == BGM_ENV_BASS)
        {
            // 較平：維持約 75% 再釋放，撐住整小節
            if (frac < 0.75f) env = 1.0f - 0.10f * (frac / 0.75f);
            else              env = 0.90f * (1.0f - (frac - 0.75f) / 0.25f);
        }
        else if (envMode == BGM_ENV_ARP)
        {
            // 撥弦式：快 attack、快速衰減，尾端短釋放防爆音
            env = 1.0f - 0.75f * frac;
            if (frac > 0.85f) env *= 1.0f - (frac - 0.85f) / 0.15f;
        }
        else
        {
            // Pad：整個時值維持、最後慢釋放，填補音符間空隙製造和聲底
            env = (frac < 0.80f) ? 1.0f : 1.0f - (frac - 0.80f) / 0.20f;
        }
        if (i < attack) env *= (float)i / attack;
        buf[offset + i] += wave_sample(shape, phase) * env * volume;
    }
}

// 把 float 緩衝區限幅後匯出成 16-bit WAV（除錯用：各軌單獨聽）
static void export_float_wav(const float *buf, int samples, const char *path)
{
    Wave w = wave_alloc(samples);
    int16_t *d = (int16_t*)w.data;
    for (int i = 0; i < samples; i++)
    {
        float s = buf[i];
        if (s > 1.0f) s = 1.0f;
        if (s < -1.0f) s = -1.0f;
        d[i] = (int16_t)(s * 32767.0f);
    }
    ExportWave(w, path);
    UnloadWave(w);
}

static Wave make_bgm(void)
{
    const float beatDur = 0.5f;                       // 120 BPM
    const int numBars = 8;
    const int notesPerBar = 4;
    const int totalNotes = notesPerBar * numBars;     // 32 個四分音符
    int noteSamples = (int)(SAMPLE_RATE * beatDur);
    int totalSamples = noteSamples * totalNotes;

    // 主旋律：A 小調五聲（A4 C5 D5 E5 G5 A5），樂句尾用 G#4 製造張力
    const float melody[] = {
        440.00f, 523.25f, 659.25f, 523.25f,           // A4 C5 E5 C5
        587.33f, 523.25f, 440.00f, 392.00f,           // D5 C5 A4 G4
        440.00f, 523.25f, 659.25f, 783.99f,           // A4 C5 E5 G5
        659.25f, 587.33f, 523.25f, 415.30f,           // E5 D5 C5 G#4（懸念）
        440.00f, 523.25f, 659.25f, 523.25f,           // A4 C5 E5 C5
        587.33f, 659.25f, 783.99f, 659.25f,           // D5 E5 G5 E5
        880.00f, 783.99f, 659.25f, 587.33f,           // A5 G5 E5 D5
        523.25f, 440.00f, 415.30f, 440.00f            // C5 A4 G#4 A4（解決）
    };
    // 低音線：每小節「根音＋五度」兩段式（前半根音、後半上方五度），Am-Am-F-F-G-G-E-E
    // （根音拉高到 165-220Hz——一般喇叭發不出 100Hz 以下；五度也取上方音，維持在可聞域）
    const float bassRoots[] = {
        220.00f, 220.00f, 174.61f, 174.61f, 196.00f, 196.00f, 164.81f, 164.81f
    };
    const float bassFifths[] = {
        329.63f, 329.63f, 261.63f, 261.63f, 293.66f, 293.66f, 246.94f, 246.94f
    };
    // 伴奏琶音和弦：中低音域（165-390Hz）、在新低音之上，三音輪流撥奏
    const float chords[][3] = {
        { 220.00f, 261.63f, 329.63f },   // Am: A3 C4 E4
        { 220.00f, 261.63f, 329.63f },   // Am
        { 220.00f, 261.63f, 349.23f },   // F:  A3 C4 F4
        { 220.00f, 261.63f, 349.23f },   // F
        { 196.00f, 246.94f, 293.66f },   // G:  G3 B3 D4
        { 196.00f, 246.94f, 293.66f },   // G
        { 164.81f, 207.65f, 246.94f },   // E:  E3 G#3 B3（呼應 G#4 懸念）
        { 164.81f, 207.65f, 246.94f }    // E
    };

    // 三層各自獨立緩衝（混音＋除錯單軌輸出用）
    float *melBuf  = (float*)MemAlloc(totalSamples * sizeof(float));
    float *padBuf  = (float*)MemAlloc(totalSamples * sizeof(float));
    float *bassBuf = (float*)MemAlloc(totalSamples * sizeof(float));
    for (int i = 0; i < totalSamples; i++) { melBuf[i] = 0.0f; padBuf[i] = 0.0f; bassBuf[i] = 0.0f; }

    int barSamples = noteSamples * notesPerBar;

    // 主旋律（方波、延伸包絡，音符互相銜接）
    for (int n = 0; n < totalNotes; n++)
        bgm_add_note(melBuf, melody[n], n * noteSamples, noteSamples, 0.10f, WAVE_SQUARE, BGM_ENV_LEAD);

    // 伴奏琶音：每小節 8 個八分音符，音型 根-三-五-三-根-三-五-三
    // （撥弦式包絡、音與音留小縫，流動有推進感，不和主旋律糊在一起）
    const int arpPattern[8] = { 0, 1, 2, 1, 0, 1, 2, 1 };
    int eighthSamples = noteSamples / 2;                 // 八分音符 = 0.25 秒
    int arpNoteSamples = (int)(SAMPLE_RATE * 0.22f);     // 實際合成 0.22 秒，留縫隙
    for (int b = 0; b < numBars; b++)
        for (int s = 0; s < 8; s++)
            bgm_add_note(padBuf, chords[b][arpPattern[s]], b * barSamples + s * eighthSamples,
                         arpNoteSamples, 0.32f, WAVE_SAW, BGM_ENV_ARP);

    // 低音（正弦＋泛音、較平包絡）：每小節前半根音、後半上方五度，
    // 兩段式有貝斯推進感，不會整小節和琶音頭同音被蓋掉
    int halfBarSamples = barSamples / 2;
    for (int b = 0; b < numBars; b++)
    {
        bgm_add_note(bassBuf, bassRoots[b],  b * barSamples,                    halfBarSamples, 0.46f, WAVE_BASS, BGM_ENV_BASS);
        bgm_add_note(bassBuf, bassFifths[b], b * barSamples + halfBarSamples,   halfBarSamples, 0.46f, WAVE_BASS, BGM_ENV_BASS);
    }

    // 除錯輸出：各軌單獨 WAV，可直接開檔聽每層內容（驗證後可移除）
    export_float_wav(melBuf,  totalSamples, "debug_melody.wav");
    export_float_wav(padBuf,  totalSamples, "debug_pad.wav");
    export_float_wav(bassBuf, totalSamples, "debug_bass.wav");

    // 混音結果寫入 Wave（限幅防破音）
    Wave w = wave_alloc(totalSamples);
    int16_t *data = (int16_t*)w.data;
    for (int i = 0; i < totalSamples; i++)
    {
        float s = melBuf[i] + padBuf[i] + bassBuf[i];
        if (s > 1.0f) s = 1.0f;
        if (s < -1.0f) s = -1.0f;
        data[i] = (int16_t)(s * 32767.0f);
    }

    MemFree(melBuf);
    MemFree(padBuf);
    MemFree(bassBuf);
    return w;
}

void audio_init(void)
{
    hitSound    = load_wave(make_crush(0.13f, 0.45f));   // 咬碎聲（crack＋反覆咀嚼）
    // 玩家出擊＝金幣聲：B5→E6 方波兩音上揚（經典銅板拾取感）
    const float coinNotes[] = { 987.77f, 1318.51f };
    spawnSound  = load_wave(make_sequence(coinNotes, 2, 0.07f, 0.35f, WAVE_SQUARE));
    deathSound  = load_wave(make_sweep(600.0f, 200.0f, 0.15f, 0.35f, WAVE_SINE));
    deniedSound = load_wave(make_tone(150.0f, 0.10f, 0.30f, WAVE_SQUARE));

    const float winNotes[]  = { 523.25f, 659.25f, 784.0f, 1046.5f };   // C5 E5 G5 C6
    const float loseNotes[] = { 392.0f, 329.63f, 261.63f, 196.0f };    // G4 E4 C4 G3
    winSound  = load_wave(make_sequence(winNotes, 4, 0.12f, 0.35f, WAVE_SQUARE));
    loseSound = load_wave(make_sequence(loseNotes, 4, 0.15f, 0.35f, WAVE_SINE));

    // BGM：合成 WAV -> 寫入暫存檔 -> LoadMusicStream 載入（raylib 6.2 記憶體載入有 bug，改用檔案）
    // 自動循環、低音量不蓋過音效
    Wave bgmWave = make_bgm();
    const char *bgmPath = "bgm_tmp.wav";
    ExportWave(bgmWave, bgmPath);
    UnloadWave(bgmWave);
    bgm = LoadMusicStream(bgmPath);
    SetMusicVolume(bgm, 0.20f);
    bgm.looping = true;
    PlayMusicStream(bgm);

    audioReady = true;
}

// 每幀呼叫：更新音樂串流緩衝區（BGM 必須，否則會停頓）
void audio_update(void)
{
    if (audioReady) UpdateMusicStream(bgm);
}

void audio_shutdown(void)
{
    if (audioReady)
    {
        StopMusicStream(bgm);
        UnloadMusicStream(bgm);
        remove("bgm_tmp.wav");   // 清掉暫存 BGM 檔
        audioReady = false;
    }
}

void audio_play_hit(void)    { if (audioReady) PlaySound(hitSound); }
void audio_play_spawn(void)  { if (audioReady) PlaySound(spawnSound); }
void audio_play_death(void)  { if (audioReady) PlaySound(deathSound); }
void audio_play_denied(void) { if (audioReady) PlaySound(deniedSound); }
void audio_play_win(void)    { if (audioReady) PlaySound(winSound); }
void audio_play_lose(void)   { if (audioReady) PlaySound(loseSound); }
