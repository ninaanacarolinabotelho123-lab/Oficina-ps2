// Oficina PS2 - versao basica (PS2SDK + gsKit, 3D em wireframe)
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <libpad.h>
#include <math.h>
#include <stdlib.h>

#define W 640
#define H 448
#define FOC 320.0f
#define NEAR 0.2f
#define COL(r,g,b) GS_SETREG_RGBAQ(r,g,b,0x80,0x00)

static GSGLOBAL *gs;
static char padBuf[256] __attribute__((aligned(64)));
static float camx = 0, camz = -2, yaw = 0;

// ---------- 3D ----------
static void tr(float x, float y, float z, float *s, float *u, float *d) {
    float dx = x - camx, dz = z - camz, dy = y - 1.6f;
    float fx = sinf(yaw), fz = cosf(yaw);
    *d = dx * fx + dz * fz;
    *s = dx * fz - dz * fx;
    *u = dy;
}

static void line3(float ax, float ay, float az, float bx, float by, float bz, u64 c) {
    float s1, u1, d1, s2, u2, d2;
    tr(ax, ay, az, &s1, &u1, &d1);
    tr(bx, by, bz, &s2, &u2, &d2);
    if (d1 < NEAR && d2 < NEAR) return;
    if (d1 < NEAR) { float t = (NEAR - d1) / (d2 - d1); s1 += (s2 - s1) * t; u1 += (u2 - u1) * t; d1 = NEAR; }
    if (d2 < NEAR) { float t = (NEAR - d2) / (d1 - d2); s2 += (s1 - s2) * t; u2 += (u1 - u2) * t; d2 = NEAR; }
    gsKit_prim_line(gs, W / 2 + s1 / d1 * FOC, H / 2 - u1 / d1 * FOC,
                        W / 2 + s2 / d2 * FOC, H / 2 - u2 / d2 * FOC, 1, c);
}

static void box(float cx, float cy, float cz, float sx, float sy, float sz, u64 c) {
    float v[8][3];
    for (int i = 0; i < 8; i++) {
        v[i][0] = cx + ((i & 1) ? sx : -sx);
        v[i][1] = cy + ((i & 2) ? sy : -sy);
        v[i][2] = cz + ((i & 4) ? sz : -sz);
    }
    static const int e[12][2] = {{0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7}};
    for (int i = 0; i < 12; i++)
        line3(v[e[i][0]][0], v[e[i][0]][1], v[e[i][0]][2],
              v[e[i][1]][0], v[e[i][1]][1], v[e[i][1]][2], c);
}

// ---------- Carro ----------
// st: 0 = instalada boa, 1 = instalada quebrada, 2 = removida
typedef struct { float x, y, z, sx, sy, sz; int price; int st; int old; } Part;
static Part P[] = {
    {-1.05f, 0.35f, 4.6f, 0.10f, 0.35f, 0.35f, 120, 0, 0}, // roda
    { 1.05f, 0.35f, 4.6f, 0.10f, 0.35f, 0.35f, 120, 0, 0}, // roda
    {-1.05f, 0.35f, 7.4f, 0.10f, 0.35f, 0.35f, 120, 0, 0}, // roda
    { 1.05f, 0.35f, 7.4f, 0.10f, 0.35f, 0.35f, 120, 0, 0}, // roda
    { 0.00f, 1.00f, 6.9f, 0.80f, 0.06f, 0.70f, 200, 0, 0}, // capo
    {-0.95f, 0.85f, 6.0f, 0.05f, 0.30f, 0.50f, 150, 0, 0}, // porta
    { 0.95f, 0.85f, 6.0f, 0.05f, 0.30f, 0.50f, 150, 0, 0}, // porta
    { 0.00f, 0.60f, 8.1f, 0.80f, 0.15f, 0.08f, 100, 0, 0}, // parachoque
    { 0.00f, 0.60f, 3.9f, 0.80f, 0.15f, 0.08f, 100, 0, 0}, // parachoque
    { 0.00f, 0.80f, 7.0f, 0.40f, 0.20f, 0.40f, 500, 0, 0}, // motor
    { 0.50f, 0.80f, 7.5f, 0.15f, 0.12f, 0.15f,  80, 0, 0}, // bateria
};
#define NP ((int)(sizeof(P) / sizeof(P[0])))

static void newcar(void) {
    for (int i = 0; i < NP; i++) {
        P[i].st = (rand() % 3 == 0) ? 1 : 0;
        P[i].old = 0;
    }
    P[rand() % NP].st = 1; // pelo menos uma peca quebrada
}

// ---------- HUD ----------
static void rect(int x1, int y1, int x2, int y2, u64 c) { gsKit_prim_sprite(gs, x1, y1, x2, y2, 1, c); }

static void digit(int x, int y, int n, u64 c) {
    static const unsigned char SEG[10] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
    int s = SEG[n], w = 10, t = 3;
    if (s & 1)  rect(x, y, x + w, y + t, c);
    if (s & 2)  rect(x + w - t, y, x + w, y + w, c);
    if (s & 4)  rect(x + w - t, y + w, x + w, y + 2 * w, c);
    if (s & 8)  rect(x, y + 2 * w - t, x + w, y + 2 * w, c);
    if (s & 16) rect(x, y + w, x + t, y + 2 * w, c);
    if (s & 32) rect(x, y, x + t, y + w, c);
    if (s & 64) rect(x, y + w - 1, x + w, y + w + 2, c);
}

static void number(int x, int y, int v, u64 c) {
    char b[12]; int n = 0;
    if (v < 0) v = 0;
    do { b[n++] = v % 10; v /= 10; } while (v);
    for (int i = n - 1; i >= 0; i--, x += 14) digit(x, y, b[i], c);
}

// ---------- Main ----------
int main(void) {
    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);
    while (padGetState(0, 0) != PAD_STATE_STABLE && padGetState(0, 0) != PAD_STATE_FINDCTP1) {}

    gs = gsKit_init_global();
    gs->PSM = GS_PSM_CT24;
    gs->ZBuffering = GS_SETTING_OFF;
    gs->DoubleBuffering = GS_SETTING_ON;
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC, D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);

    int money = 300, sel = 0, level = 0, blocked = 0;
    unsigned prev = 0, frame = 0;
    srand(1234);
    newcar();

    for (;;) {
        frame++;
        struct padButtonStatus b;
        unsigned pr = 0;
        if (padGetState(0, 0) == PAD_STATE_STABLE && padRead(0, 0, &b)) pr = 0xffff ^ b.btns;
        unsigned hit = pr & ~prev;
        prev = pr;

        // Movimento: cima/baixo anda, esq/dir gira, L2/R2 andam de lado
        float ox = camx, oz = camz;
        if (pr & PAD_R2) { camx += cosf(yaw) * 0.08f; camz -= sinf(yaw) * 0.08f; }
        if (pr & PAD_L2) { camx -= cosf(yaw) * 0.08f; camz += sinf(yaw) * 0.08f; }
        if (pr & PAD_LEFT)  yaw -= 0.04f;
        if (pr & PAD_RIGHT) yaw += 0.04f;
        if (pr & PAD_UP)    { camx += sinf(yaw) * 0.08f; camz += cosf(yaw) * 0.08f; }
        if (pr & PAD_DOWN)  { camx -= sinf(yaw) * 0.08f; camz -= cosf(yaw) * 0.08f; }
        if (camx < -7.5f) camx = -7.5f; if (camx > 7.5f) camx = 7.5f;
        if (camz < -3.5f) camz = -3.5f; if (camz > 11.5f) camz = 11.5f;
        // nao atravessa o carro (desliza pelas laterais)
        #define HITCAR(x, z) ((x) > -1.3f && (x) < 1.3f && (z) > 3.6f && (z) < 8.4f)
        if (HITCAR(camx, camz)) {
            if (!HITCAR(camx, oz)) camz = oz;
            else if (!HITCAR(ox, camz)) camx = ox;
            else { camx = ox; camz = oz; }
        }

        // Pecas
        if (hit & PAD_R1) sel = (sel + 1) % NP;
        if (hit & PAD_L1) sel = (sel + NP - 1) % NP;
        Part *p = &P[sel];
        int price = p->price * (10 - level) / 10;     // oficina melhor = pecas mais baratas
        int under = (sel == 9 || sel == 10);          // motor e bateria ficam embaixo do capo
        if (blocked > 0) blocked--;
        if ((hit & PAD_CROSS) && p->st != 2) {        // remover
            if (under && P[4].st != 2) blocked = 30;  // tire o capo primeiro
            else { p->old = p->st; p->st = 2; }
        }
        if ((hit & PAD_SQUARE) && p->st == 2) p->st = p->old;                       // reinstalar a velha
        if ((hit & PAD_CIRCLE) && p->st == 2 && money >= price) { money -= price; p->st = 0; } // comprar nova
        if ((hit & PAD_TRIANGLE) && level < 3 && money >= 300 * (level + 1)) {      // melhorar oficina
            money -= 300 * (level + 1);
            level++;
        }

        // Carro pronto: paga e chega outro
        int ok = 1;
        for (int i = 0; i < NP; i++) if (P[i].st != 0) ok = 0;
        if (ok) { money += 400 + 200 * level; newcar(); }

        // ---- Desenho ----
        gsKit_clear(gs, COL(10, 10, 20));
        box(0, 2, 4, 8, 2, 8, COL(90, 90, 110));                       // paredes
        for (int i = -8; i <= 8; i += 2) {                             // piso
            line3(i, 0, -4, i, 0, 12, COL(40, 40, 60));
            line3(-8, 0, i + 4, 8, 0, i + 4, COL(40, 40, 60));
        }
        box(0, 0.7f, 6, 0.9f, 0.25f, 2.0f, COL(160, 160, 180));        // carroceria
        for (int i = 0; i < NP; i++) {
            u64 c = P[i].st == 0 ? COL(60, 220, 80) : P[i].st == 1 ? COL(230, 50, 50) : COL(70, 70, 70);
            if (i == sel && (frame / 15) % 2) c = COL(255, 230, 0);
            box(P[i].x, P[i].y, P[i].z, P[i].sx, P[i].sy, P[i].sz, c);
        }

        // HUD: dinheiro (cima-esq), preco da peca selecionada (cima-dir) e estado
        number(16, 16, money, COL(255, 230, 0));
        // melhorias visiveis da oficina
        if (level >= 1) { // elevador
            box(-1.6f, 0.1f, 6, 0.1f, 0.1f, 2.2f, COL(200, 160, 40));
            box( 1.6f, 0.1f, 6, 0.1f, 0.1f, 2.2f, COL(200, 160, 40));
        }
        if (level >= 2) box(-6.5f, 0.6f, 10.5f, 1.2f, 0.6f, 0.5f, COL(200, 120, 40)); // bancada
        if (level >= 3) { // armario e caixa de ferramentas
            box(6.5f, 1.0f, 10.5f, 1.0f, 1.0f, 0.5f, COL(200, 120, 40));
            box(6.5f, 0.4f, 2.0f, 0.8f, 0.4f, 0.8f, COL(200, 120, 40));
        }

        number(520, 16, price, COL(255, 255, 255));
        for (int i = 0; i < 3; i++)                                   // nivel da oficina
            rect(16 + i * 20, 50, 32 + i * 20, 62, i < level ? COL(255, 230, 0) : COL(70, 70, 70));
        if (level < 3) number(16, 72, 300 * (level + 1), COL(120, 200, 255)); // custo da proxima melhoria
        if (blocked > 0) rect(220, 400, 420, 416, COL(230, 50, 50));  // aviso: tire o capo primeiro
        rect(600, 50, 624, 62, p->st == 0 ? COL(60, 220, 80) : p->st == 1 ? COL(230, 50, 50) : COL(70, 70, 70));

        gsKit_queue_exec(gs);
        gsKit_sync_flip(gs);
    }
    return 0;
}
