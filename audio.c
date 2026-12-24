// audio.c - efeitos sonoros e radio da oficina (via audsrv)
// Tudo e sintetizado por codigo: as musicas do radio sao melodias aleatorias originais.
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <audsrv.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SFX_RATCHET, SFX_PHILIPS, SFX_WHEEL, SFX_OPEN, SFX_CLOSE, SFX_BUY, SFX_ERR, SFX_CLUNK, SFX_CLICK, SFX_BELL, SFX_BLIP, SFX_LIFT, SFX_STEP, NSFX };

extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;

#define RATE 22050
#define NVOICE 6

static int ok = 0, radioOn = 0, songNo = 0;

// ---------- Efeitos ----------
typedef struct { int id, t, len; } Voice;
static Voice V[NVOICE];

static const int SFXLEN[NSFX] = {
    RATE / 3, RATE / 5, RATE / 6, RATE / 4, RATE / 6, RATE / 3, RATE / 4, RATE / 5, RATE / 20, RATE / 2, RATE / 25,
    RATE * 6 / 5, RATE / 12
};

static float noise(void) { return (float)(rand() & 0xFFFF) / 32768.0f - 1.0f; }

static float sfxSample(int id, int t, int len) {
    float e = 1.0f - (float)t / (float)len;
    switch (id) {
    case SFX_RATCHET: { // tec-tec-tec da catraca
        int per = RATE / 16, k = t % per;
        float ee = 1.0f - (float)k / (float)(RATE / 40);
        if (ee < 0) ee = 0;
        return (noise() * 0.7f + (((k / 12) & 1) ? 0.3f : -0.3f)) * ee;
    }
    case SFX_PHILIPS:   return noise() * 0.35f * e + ((((t / 40) & 1) ? 0.1f : -0.1f) * e);
    case SFX_WHEEL:     return ((((t / 90) & 1) ? 0.5f : -0.5f) + noise() * 0.2f) * e;
    case SFX_OPEN:      return (((t / 150) & 1) ? 0.45f : -0.45f) * e;
    case SFX_CLOSE:     return (((t / 70) & 1) ? 0.45f : -0.45f) * e + noise() * 0.1f * e;
    case SFX_BUY:       return ((t < len / 2) ? (((t / 25) & 1) ? 0.35f : -0.35f) : (((t / 18) & 1) ? 0.35f : -0.35f)) * e;
    case SFX_ERR:       return (((t / 60) & 1) ? 0.4f : -0.4f) * e;
    case SFX_CLUNK:     return ((((t / 120) & 1) ? 0.5f : -0.5f) + noise() * 0.4f) * e;
    case SFX_CLICK:     return noise() * 0.5f * e;
    case SFX_BELL: {
        int seg = t / (len / 3);
        int per = seg == 0 ? 20 : seg == 1 ? 16 : 12;
        return (((t / per) & 1) ? 0.3f : -0.3f) * e;
    }
    case SFX_LIFT: { // motor do elevador
        float env = (t < 1500) ? t / 1500.0f : (e < 0.15f ? e / 0.15f : 1.0f);
        return ((((t / 130) & 1) ? 0.3f : -0.3f) + (((t / 7) & 1) ? 0.08f : -0.08f)) * env;
    }
    case SFX_STEP:      return (noise() * 0.3f + (((t / 200) & 1) ? 0.15f : -0.15f)) * e;
    default:            return (((t / 14) & 1) ? 0.25f : -0.25f) * e; // blip
    }
}

void sfx(int id) {
    if (!ok || id < 0 || id >= NSFX) return;
    for (int i = 0; i < NVOICE; i++)
        if (V[i].len == 0) { V[i].id = id; V[i].t = 0; V[i].len = SFXLEN[id]; return; }
    V[0].id = id; V[0].t = 0; V[0].len = SFXLEN[id]; // sem voz livre: reaproveita a primeira
}

// ---------- Radio: musicas aleatorias ----------
static int bpm, root, step, stepPos, stepLen, repeatN;
static int lead[16], bass[16];
static float fl = 0, fb = 0, pl = 0, pb = 0;

static float midi(int n) { return 440.0f * powf(2.0f, (float)(n - 69) / 12.0f); }

static void setNotes(void) {
    fl = lead[step] > 0 ? midi(lead[step]) : 0.0f;
    fb = bass[step] > 0 ? midi(bass[step]) : 0.0f;
}

static void newsong(void) {
    static const int pm[5] = {0, 3, 5, 7, 10}; // pentatonica menor
    static const int pM[5] = {0, 2, 4, 7, 9};  // pentatonica maior
    const int *sc = (rand() & 1) ? pm : pM;
    root = 45 + rand() % 10;
    bpm = 90 + rand() % 50;
    for (int i = 0; i < 16; i++) {
        lead[i] = (rand() % 4 == 0) ? -1 : root + 12 + sc[rand() % 5] + ((rand() % 4 == 0) ? 12 : 0);
        bass[i] = (i % 4 == 0) ? root - 12 + sc[rand() % 3] : ((i % 4 == 2 && rand() % 3 == 0) ? root - 12 + sc[rand() % 5] : -1);
    }
    stepLen = RATE * 60 / (bpm * 2);
    step = 0; stepPos = 0; repeatN = 0;
    songNo++;
    setNotes();
}

static float radioSample(void) {
    if (stepPos >= stepLen) {
        stepPos = 0;
        step++;
        if (step >= 16) {
            step = 0;
            repeatN++;
            if (repeatN >= 4) { newsong(); }
        }
        setNotes();
    }
    float t = (float)stepPos / (float)stepLen, v = 0.0f;
    if (fl > 0) {
        pl += fl / RATE; if (pl >= 1.0f) pl -= 1.0f;
        v += (pl < 0.5f ? 0.5f : -0.5f) * (1.0f - t) * 0.55f;
    }
    if (fb > 0) {
        pb += fb / RATE; if (pb >= 1.0f) pb -= 1.0f;
        float tri = (pb < 0.5f) ? (pb * 4.0f - 1.0f) : (3.0f - pb * 4.0f);
        v += tri * 0.45f * (1.0f - t * 0.5f);
    }
    if ((step & 1) == 0 && stepPos < RATE / 60) v += noise() * 0.12f * (1.0f - stepPos * 60.0f / RATE); // chimbal
    stepPos++;
    return v;
}

void radio_toggle(void) {
    radioOn = !radioOn;
    if (radioOn && songNo == 0) newsong();
}
void radio_next(void) { newsong(); radioOn = 1; }
int radio_state(void) { return radioOn; }
int radio_song(void) { return songNo; }

// ---------- Saida de audio ----------
void audio_init(void) {
    int ret;
    memset(V, 0, sizeof(V));
    SifLoadModule("rom0:LIBSD", 0, NULL);
    SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, NULL, &ret);
    if (audsrv_init() != 0) return;
    struct audsrv_fmt_t fmt;
    fmt.freq = RATE;
    fmt.bits = 16;
    fmt.channels = 1;
    if (audsrv_set_format(&fmt) != 0) return;
    audsrv_set_volume(MAX_VOLUME);
    ok = 1;
}

int audio_status(void) { return ok; }

static short nextSample(void) {
    float v = radioOn ? radioSample() * 0.35f : 0.0f;
    for (int k = 0; k < NVOICE; k++) {
        if (V[k].len == 0) continue;
        v += sfxSample(V[k].id, V[k].t, V[k].len) * 0.6f;
        if (++V[k].t >= V[k].len) V[k].len = 0;
    }
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return (short)(v * 20000.0f);
}

// guarda as amostras que o audsrv ainda nao aceitou e reenvia no proximo quadro
static short pend[4096];
static int pendN = 0;

void audio_update(void) {
    if (!ok) return;
    while (pendN < 2048) pend[pendN++] = nextSample();
    int sent = audsrv_play_audio((char *)pend, pendN * 2);
    if (sent > 0) {
        int ss = sent / 2;
        if (ss > pendN) ss = pendN;
        memmove(pend, pend + ss, (pendN - ss) * 2);
        pendN -= ss;
    }
}
