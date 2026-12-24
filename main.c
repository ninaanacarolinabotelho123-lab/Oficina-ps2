// Oficina PS2 v4 (PS2SDK + gsKit, 3D em software)
// Veiculos variados, dialogo com clientes, chaves especificas, abrir capo/portas,
// radio, tutorial, loja por veiculo e interface com dicas de botoes.
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <libpad.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

// ---- modulos externos ----
int x360_init(void);
int x360_read(unsigned *pad, int *lx, int *ly, int *rx, int *ry);
int x360_status(void);
void audio_init(void);
void audio_update(void);
void sfx(int id);
void radio_toggle(void);
void radio_next(void);
int radio_state(void);
int radio_song(void);
int audio_status(void);
enum { SFX_RATCHET, SFX_PHILIPS, SFX_WHEEL, SFX_OPEN, SFX_CLOSE, SFX_BUY, SFX_ERR, SFX_CLUNK, SFX_CLICK, SFX_BELL, SFX_BLIP, SFX_LIFT, SFX_STEP };

#include "save.h"

#define W 640
#define H 448
#define FOC 320.0f
#define NEAR 0.15f
#define EYE 1.6f
#define GA 2.25f
#define GB 1.95f
#define MAXF 3200
#define COL(r, g, b) GS_SETREG_RGBAQ((r), (g), (b), 0x80, 0x00)
#define MORT COL(200, 185, 165)
#define WHITE COL(255, 255, 255)
#define PI2 6.28318f

enum { S_TITLE, S_TUTO, S_LIST, S_TALK, S_GAME, S_SHOP, S_TEST, S_PAUSE, S_DELIVER, S_DEALER, S_GARAGE };
enum { V_CAR, V_FUSCA, V_PICKUP, V_BUS, V_TRUCK, V_MOTO, NV };
enum { K_WHEEL, K_HOOD, K_DOOR, K_TRUNK, K_BUMPER, K_ENGINE, K_BATT, K_SUSP, K_EXH, K_RAD, K_LIGHT,
       K_TAILL, K_MIRR, K_ALT, K_AIRF, K_BRAKE, K_TANK, K_GEAR, NK };

static const char *VN[NV] = {"CARRO", "FUSCA", "CAMINHONETE", "ONIBUS", "CAMINHAO", "MOTO"};
static const int KBASE[NK] = {120, 200, 150, 160, 100, 500, 80, 140, 130, 170, 90, 90, 70, 220, 60, 130, 180, 400};
static const int KBOLTS[NK] = {4, 2, 2, 2, 2, 4, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4};
static const int KTOOL[NK] = {1, 0, 0, 0, 0, 2, 2, 3, 3, 0, 0, 0, 0, 2, 0, 3, 3, 2};
static const char *TN[4] = {"PHILIPS", "CHAVE DE RODA", "CATRACA", "CHAVE DE BOCA"};
static const float VMUL[NV] = {1.0f, 0.8f, 1.3f, 2.0f, 2.2f, 0.6f};
static const int VCOL[NV][3] = {{60, 170, 90}, {110, 160, 220}, {230, 230, 235}, {240, 190, 40}, {60, 90, 200}, {200, 50, 45}};

static GSGLOBAL *gs;
static char padBuf[256] __attribute__((aligned(64)));
static float camx = 0, camz = -2, yaw = 0, pitch = 0;
static float gfx = 0, gfz = 1, gsp = 0, gcp = 1;
static int prims = 0;
static float yoff = 0, liftY = 0, liftTarget = 0;
#define LIFTMAX 1.1f
static int CR = 60, CG = 90, CB = 200;

// ================= Primitivas =================
static int zon = -1, zlines = 1;
static void zset(int on) { // liga/desliga o teste de profundidade (desligado para interface 2D)
    if (on == zon) return;
    gsKit_set_test(gs, on ? GS_ZTEST_ON : GS_ZTEST_OFF);
    zon = on;
}
static void tick(void) {
    if (++prims >= 250) { gsKit_queue_exec(gs); prims = 0; }
}
static void rect(int x1, int y1, int x2, int y2, u64 c) { zset(0); gsKit_prim_sprite(gs, x1, y1, x2, y2, 1, c); tick(); }
static void clear3d(u64 c) { zset(0); gsKit_prim_sprite(gs, 0, 0, W, H, 0, c); tick(); } // limpa cor e profundidade
static void tri2(int x1, int y1, int x2, int y2, int x3, int y3, u64 c) { zset(0); gsKit_prim_triangle(gs, x1, y1, x2, y2, x3, y3, 1, c); tick(); }

// ================= Fonte 5x7 =================
static const char FCH[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:-./>+!$?, ";
static const unsigned char FONT[48][7] = {
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, {0x11,0x11,0x11,0x1F,0x11,0x11,0x11},
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, {0x07,0x02,0x02,0x02,0x02,0x12,0x0C},
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, {0x11,0x11,0x19,0x15,0x13,0x11,0x11},
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x11,0x11,0x11,0x11,0x11,0x0A,0x04},
    {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    {0x00,0x04,0x00,0x00,0x04,0x00,0x00}, {0x00,0x00,0x00,0x1F,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, {0x01,0x01,0x02,0x04,0x08,0x10,0x10},
    {0x08,0x04,0x02,0x01,0x02,0x04,0x08}, {0x00,0x04,0x04,0x1F,0x04,0x04,0x00},
    {0x04,0x04,0x04,0x04,0x04,0x00,0x04}, {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04},
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, {0x00,0x00,0x00,0x00,0x0C,0x04,0x08},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}
};

static void text(int x, int y, const char *s, int sc, u64 c) {
    for (; *s; s++, x += 6 * sc) {
        int ch = toupper((unsigned char)*s);
        const char *p = strchr(FCH, ch);
        if (!p || ch == 0) continue;
        const unsigned char *g = FONT[p - FCH];
        for (int r = 0; r < 7; r++) {
            int c0 = 0;
            while (c0 < 5) {
                if (g[r] & (0x10 >> c0)) {
                    int e = c0;
                    while (e < 5 && (g[r] & (0x10 >> e))) e++;
                    rect(x + c0 * sc, y + r * sc, x + e * sc, y + (r + 1) * sc, c);
                    c0 = e;
                } else c0++;
            }
        }
    }
}
static void ptext(int x, int y, const char *s, int sc, u64 c) {
    text(x + sc, y + sc, s, sc, COL(0, 0, 0));
    text(x, y, s, sc, c);
}
static void ctext(int y, const char *s, int sc, u64 c) { ptext((W - (int)strlen(s) * 6 * sc) / 2, y, s, sc, c); }

// ================= Camera =================
static void setcam(void) { gfx = sinf(yaw); gfz = cosf(yaw); gsp = sinf(pitch); gcp = cosf(pitch); }

static void tr(float x, float y, float z, float *s, float *u, float *d) {
    float dx = x - camx, dz = z - camz, dy = y + yoff - EYE;
    float d0 = dx * gfx + dz * gfz;
    *s = dx * gfz - dz * gfx;
    *u = dy * gcp - d0 * gsp;
    *d = d0 * gcp + dy * gsp;
}

// ================= Faces preenchidas =================
static int outl = 0;
typedef struct { float x[10], y[10]; int z[10]; int n; float d; u64 c; int ol; u64 oc; } Face;
static Face F[MAXF];
static Face *ord[MAXF];
static int nf = 0;

static int clipp(float in[][3], int n, float out[][3], float pa, float pb, float pc, float po) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        float *a = in[i], *c = in[(i + 1) % n];
        float da = pa * a[0] + pb * a[1] + pc * a[2] + po;
        float dc = pa * c[0] + pb * c[1] + pc * c[2] + po;
        if (da >= 0) { out[m][0] = a[0]; out[m][1] = a[1]; out[m][2] = a[2]; m++; }
        if ((da >= 0) != (dc >= 0)) {
            float t = da / (da - dc);
            out[m][0] = a[0] + (c[0] - a[0]) * t;
            out[m][1] = a[1] + (c[1] - a[1]) * t;
            out[m][2] = a[2] + (c[2] - a[2]) * t;
            m++;
        }
    }
    return m;
}

static void poly(float v[][3], int r, int g, int b, const float nn[3], int cull, int cs) {
    if (nf >= MAXF) return;
    float in[4][3];
    for (int i = 0; i < 4; i++) {
        if (cs) { in[i][0] = v[i][0]; in[i][1] = v[i][1]; in[i][2] = v[i][2]; }
        else tr(v[i][0], v[i][1], v[i][2], &in[i][0], &in[i][1], &in[i][2]);
    }
    float ns, nu, nd;
    if (cs) { ns = nn[0]; nu = nn[1]; nd = nn[2]; }
    else {
        float s0 = nn[0] * gfz - nn[2] * gfx, u0 = nn[1], d0 = nn[0] * gfx + nn[2] * gfz;
        ns = s0; nu = u0 * gcp - d0 * gsp; nd = d0 * gcp + u0 * gsp;
    }
    if (cull && (ns * in[0][0] + nu * in[0][1] + nd * in[0][2] >= 0)) return;
    float l = 0.85f;
    if (nn[0] != 0 || nn[1] != 0 || nn[2] != 0) {
        l = 0.65f + 0.35f * (nn[0] * 0.35f + nn[1] * 0.80f - nn[2] * 0.50f);
        if (l < 0.35f) l = 0.35f;
        if (l > 1.0f) l = 1.0f;
    }
    float t1[12][3], t2[12][3];
    int m = clipp(in, 4, t1, 0, 0, 1, -NEAR); if (m < 3) return;
    m = clipp(t1, m, t2,  1, 0, GA, 0); if (m < 3) return;
    m = clipp(t2, m, t1, -1, 0, GA, 0); if (m < 3) return;
    m = clipp(t1, m, t2, 0,  1, GB, 0); if (m < 3) return;
    m = clipp(t2, m, t1, 0, -1, GB, 0); if (m < 3) return;
    if (m > 10) m = 10;
    Face *f = &F[nf++];
    float dsum = 0, dmin = 1e9f, dmax = 0;
    for (int i = 0; i < m; i++) {
        f->x[i] = W / 2 + t1[i][0] / t1[i][2] * FOC;
        f->y[i] = H / 2 - t1[i][1] / t1[i][2] * FOC;
        int iz = (int)(2000000.0f / t1[i][2]); // 1/d e linear na tela: serve de profundidade
        if (iz > 16000000) iz = 16000000;
        f->z[i] = iz;
        dsum += t1[i][2];
        if (t1[i][2] < dmin) dmin = t1[i][2];
        if (t1[i][2] > dmax) dmax = t1[i][2];
    }
    f->n = m;
    f->d = dsum / m;
    int R = (int)(r * l), G = (int)(g * l), B = (int)(b * l);
    if (R < 0) R = 0; if (G < 0) G = 0; if (B < 0) B = 0;
    if (R > 255) R = 255; if (G > 255) G = 255; if (B > 255) B = 255;
    f->c = COL(R, G, B);
    f->ol = outl && (dmax < dmin * 1.3f); // contorno so em faces de pouca profundidade
    f->oc = COL(R * 5 / 10, G * 5 / 10, B * 5 / 10);
}

static int cmp(const void *a, const void *b) {
    float da = (*(Face *const *)a)->d, db = (*(Face *const *)b)->d;
    return (da < db) - (da > db);
}

static void flush(int sort) {
    (void)sort; // com z-buffer nao precisa ordenar as faces
    zset(1);
    for (int i = 0; i < nf; i++) {
        Face *f = &F[i];
        for (int k = 1; k + 1 < f->n; k++) {
            gsKit_prim_triangle_3d(gs, f->x[0], f->y[0], f->z[0], f->x[k], f->y[k], f->z[k],
                                   f->x[k + 1], f->y[k + 1], f->z[k + 1], f->c);
            tick();
        }
        if (f->ol)
            for (int k = 0; k < f->n; k++) {
                int k2 = (k + 1) % f->n;
                gsKit_prim_line(gs, f->x[k], f->y[k], f->x[k2], f->y[k2], (f->z[k] + f->z[k2]) / 2 + 400, f->oc);
                tick();
            }
    }
    nf = 0;
}

static void boxf(float cx, float cy, float cz, float hx, float hy, float hz, int r, int g, int b, int cs) {
    float c[3] = {cx, cy, cz}, h[3] = {hx, hy, hz};
    static const int q[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (int a = 0; a < 3; a++)
        for (int s = -1; s <= 1; s += 2) {
            int u = (a + 1) % 3, w = (a + 2) % 3;
            float v[4][3], nn[3] = {0, 0, 0};
            for (int i = 0; i < 4; i++) {
                v[i][a] = c[a] + s * h[a];
                v[i][u] = c[u] + q[i][0] * h[u];
                v[i][w] = c[w] + q[i][1] * h[w];
            }
            nn[a] = (float)s;
            poly(v, r, g, b, nn, 1, cs);
        }
}
#define BX(cx, cy, cz, hx, hy, hz, r, g, b) boxf(cx, cy, cz, hx, hy, hz, r, g, b, 0)
#define BC(cx, cy, cz, hx, hy, hz, r, g, b) boxf(cx, cy, cz, hx, hy, hz, r, g, b, 1)

static void quad(float a0, float a1, float a2, float b0, float b1, float b2,
                 float c0, float c1, float c2, float d0, float d1, float d2, int r, int g, int b) {
    float v[4][3] = {{a0, a1, a2}, {b0, b1, b2}, {c0, c1, c2}, {d0, d1, d2}};
    float nn[3] = {0, 0, 0};
    poly(v, r, g, b, nn, 0, 0);
}

// poligono com normal calculada pela geometria, apontando para fora do ponto de referencia
static void polyO(float v[4][3], int r, int g, int b, float rx, float ry, float rz) {
    float d1[3] = {v[2][0] - v[0][0], v[2][1] - v[0][1], v[2][2] - v[0][2]};
    float d2[3] = {v[3][0] - v[1][0], v[3][1] - v[1][1], v[3][2] - v[1][2]};
    float n[3] = {d1[1] * d2[2] - d1[2] * d2[1], d1[2] * d2[0] - d1[0] * d2[2], d1[0] * d2[1] - d1[1] * d2[0]};
    float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l < 1e-7f) return;
    n[0] /= l; n[1] /= l; n[2] /= l;
    float cxm = (v[0][0] + v[1][0] + v[2][0] + v[3][0]) * 0.25f - rx;
    float cym = (v[0][1] + v[1][1] + v[2][1] + v[3][1]) * 0.25f - ry;
    float czm = (v[0][2] + v[1][2] + v[2][2] + v[3][2]) * 0.25f - rz;
    if (n[0] * cxm + n[1] * cym + n[2] * czm < 0) { n[0] = -n[0]; n[1] = -n[1]; n[2] = -n[2]; }
    poly(v, r, g, b, n, 1, 0);
}

static float spw(float a, float e) {
    float m = powf(fabsf(a), e);
    return a < 0 ? -m : m;
}

// caixa arredondada (superelipsoide): e pequeno = quase caixa, e perto de 1 = bem redonda
static void sbox(float cx, float cy, float cz, float hx, float hy, float hz, int r, int g, int b, float e) {
    int so = outl;
    outl = 0;
    float mx = fmaxf(hx, fmaxf(hy, hz));
    int nu = mx < 0.2f ? 2 : 4, nv = mx < 0.2f ? 8 : 12;
    float pt[5][12][3];
    for (int i = 0; i <= nu; i++) {
        float ph = -1.5708f + 3.14159f * i / nu;
        float cp = spw(cosf(ph), e), sp = spw(sinf(ph), e);
        for (int k = 0; k < nv; k++) {
            float th = k * PI2 / nv;
            pt[i][k][0] = cx + hx * cp * spw(cosf(th), e);
            pt[i][k][1] = cy + hy * sp;
            pt[i][k][2] = cz + hz * cp * spw(sinf(th), e);
        }
    }
    for (int i = 0; i < nu; i++)
        for (int k = 0; k < nv; k++) {
            int k2 = (k + 1) % nv;
            float v[4][3];
            memcpy(v[0], pt[i][k], sizeof(float) * 3);
            memcpy(v[1], pt[i][k2], sizeof(float) * 3);
            memcpy(v[2], pt[i + 1][k2], sizeof(float) * 3);
            memcpy(v[3], pt[i + 1][k], sizeof(float) * 3);
            polyO(v, r, g, b, cx, cy, cz);
        }
    outl = so;
}
#define RB(cx, cy, cz, hx, hy, hz, r, g, b) sbox(cx, cy, cz, hx, hy, hz, r, g, b, 0.2f)
#define RR(cx, cy, cz, hx, hy, hz, r, g, b) sbox(cx, cy, cz, hx, hy, hz, r, g, b, 0.4f)

// caixa orientada: L[0], L[1], L[2] sao os semi-eixos (ja multiplicados pelo tamanho)
static void obox(float cx, float cy, float cz, const float L[3][3], int r, int g, int b) {
    static const int q[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (int a = 0; a < 3; a++)
        for (int s = -1; s <= 1; s += 2) {
            int u = (a + 1) % 3, w = (a + 2) % 3;
            float v[4][3];
            for (int i = 0; i < 4; i++) {
                v[i][0] = cx + s * L[a][0] + q[i][0] * L[u][0] + q[i][1] * L[w][0];
                v[i][1] = cy + s * L[a][1] + q[i][0] * L[u][1] + q[i][1] * L[w][1];
                v[i][2] = cz + s * L[a][2] + q[i][0] * L[u][2] + q[i][1] * L[w][2];
            }
            polyO(v, r, g, b, cx, cy, cz);
        }
}

#define LID_ANGLE 1.05f /* cerca de 60 graus */
// tampa aberta: gira em torno da dobradica (px,py,pz); hg = lado da dobradica em z
static void openLid(float px, float py, float pz, float hx, float hy, float hl, float hg, int r, int g, int b) {
    float ca = cosf(LID_ANGLE), sa = sinf(LID_ANGLE);
    float U[3] = {0, sa, -hg * ca}, Wv[3] = {0, ca, hg * sa};
    float L[3][3] = {{hx, 0, 0}, {Wv[0] * hy, Wv[1] * hy, Wv[2] * hy}, {U[0] * hl, U[1] * hl, U[2] * hl}};
    obox(px, py + U[1] * hl, pz + U[2] * hl, L, r, g, b);
}

static void line3(float ax, float ay, float az, float bx, float by, float bz, u64 c) {
    float p[2][3];
    tr(ax, ay, az, &p[0][0], &p[0][1], &p[0][2]);
    tr(bx, by, bz, &p[1][0], &p[1][1], &p[1][2]);
    static const float pl[5][4] = {{0, 0, 1, -NEAR}, {1, 0, GA, 0}, {-1, 0, GA, 0}, {0, 1, GB, 0}, {0, -1, GB, 0}};
    for (int k = 0; k < 5; k++) {
        float d0 = pl[k][0] * p[0][0] + pl[k][1] * p[0][1] + pl[k][2] * p[0][2] + pl[k][3];
        float d1 = pl[k][0] * p[1][0] + pl[k][1] * p[1][1] + pl[k][2] * p[1][2] + pl[k][3];
        if (d0 < 0 && d1 < 0) return;
        if (d0 < 0) { float t = d0 / (d0 - d1); for (int j = 0; j < 3; j++) p[0][j] += (p[1][j] - p[0][j]) * t; }
        else if (d1 < 0) { float t = d1 / (d1 - d0); for (int j = 0; j < 3; j++) p[1][j] += (p[0][j] - p[1][j]) * t; }
    }
    zset(zlines);
    int iz = (int)(2000000.0f / (0.5f * (p[0][2] + p[1][2]))) + 300;
    if (iz > 16000000) iz = 16000000;
    gsKit_prim_line(gs, W / 2 + p[0][0] / p[0][2] * FOC, H / 2 - p[0][1] / p[0][2] * FOC,
                        W / 2 + p[1][0] / p[1][2] * FOC, H / 2 - p[1][1] / p[1][2] * FOC, iz, c);
    tick();
}

static void wirebox(float cx, float cy, float cz, float hx, float hy, float hz, u64 c) {
    float v[8][3];
    for (int i = 0; i < 8; i++) {
        v[i][0] = cx + ((i & 1) ? hx : -hx);
        v[i][1] = cy + ((i & 2) ? hy : -hy);
        v[i][2] = cz + ((i & 4) ? hz : -hz);
    }
    static const int e[12][2] = {{0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7}};
    for (int i = 0; i < 12; i++)
        line3(v[e[i][0]][0], v[e[i][0]][1], v[e[i][0]][2], v[e[i][1]][0], v[e[i][1]][1], v[e[i][1]][2], c);
}

// ================= Oficina (sala) =================
static void wall(float x0, float z0, float x1, float z1) {
    float dx = x1 - x0, dz = z1 - z0;
    float ln = sqrtf(dx * dx + dz * dz);
    float nx = -dz / ln, nz = dx / ln; // normal da parede, apontando para dentro da sala
    float mx = (x0 + x1) * 0.5f, mz = (z0 + z1) * 0.5f;
    if (nx * (0.0f - mx) + nz * (6.0f - mz) < 0) { nx = -nx; nz = -nz; }
    for (int k = 0; k < 10; k++) {
        float y0 = k * 0.4f, y1 = y0 + 0.4f;
        int sh = (k & 1) ? -12 : 0;
        quad(x0, y0, z0, x1, y0, z1, x1, y1, z1, x0, y1, z0, 150 + sh, 70 + sh / 2, 50 + sh / 2);
    }
    float o = 0.02f; // argamassa e rodape um pouco a frente da parede
    for (int k = 1; k <= 10; k++) {
        float y = k * 0.4f;
        quad(x0 + nx * o, y - 0.012f, z0 + nz * o, x1 + nx * o, y - 0.012f, z1 + nz * o,
             x1 + nx * o, y + 0.012f, z1 + nz * o, x0 + nx * o, y + 0.012f, z0 + nz * o, 200, 185, 165);
    }
    quad(x0 + nx * 0.03f, 0, z0 + nz * 0.03f, x1 + nx * 0.03f, 0, z1 + nz * 0.03f,
         x1 + nx * 0.03f, 0.25f, z1 + nz * 0.03f, x0 + nx * 0.03f, 0.25f, z0 + nz * 0.03f, 50, 50, 56);
}

static void room(void) {
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++) {
            float x0 = -8 + i * 2, z0 = -4 + j * 2;
            int v = ((i + j) & 1) ? 100 : 114;
            quad(x0, 0, z0, x0 + 2, 0, z0, x0 + 2, 0, z0 + 2, x0, 0, z0 + 2, v, v, v + 6);
        }
    quad(-2.0f, 0.02f, 1.4f, 2.0f, 0.02f, 1.4f, 2.0f, 0.02f, 10.6f, -2.0f, 0.02f, 10.6f, 62, 62, 70);
    quad(-2.0f, 0.03f, 1.4f, 2.0f, 0.03f, 1.4f, 2.0f, 0.03f, 1.48f, -2.0f, 0.03f, 1.48f, 230, 190, 30);   // faixa amarela da vaga
    quad(-2.0f, 0.03f, 10.52f, 2.0f, 0.03f, 10.52f, 2.0f, 0.03f, 10.6f, -2.0f, 0.03f, 10.6f, 230, 190, 30);
    quad(-2.0f, 0.03f, 1.4f, -1.92f, 0.03f, 1.4f, -1.92f, 0.03f, 10.6f, -2.0f, 0.03f, 10.6f, 230, 190, 30);
    quad(1.92f, 0.03f, 1.4f, 2.0f, 0.03f, 1.4f, 2.0f, 0.03f, 10.6f, 1.92f, 0.03f, 10.6f, 230, 190, 30);
    quad(-8, 4, -4, 8, 4, -4, 8, 4, 12, -8, 4, 12, 70, 70, 80);
    wall(-8, 12, 8, 12);
    wall(-8, -4, -8, 12);
    wall(8, -4, 8, 12);
    wall(-8, -4, 8, -4);
    for (int k = 0; k < 4; k++) {
        float y0 = k * 0.8f, y1 = y0 + 0.8f;
        int v = (k & 1) ? 176 : 192;
        quad(-2.5f, y0, 11.97f, 2.5f, y0, 11.97f, 2.5f, y1, 11.97f, -2.5f, y1, 11.97f, v, v, v + 10);
    }
    for (int i = 0; i < 4; i++) {
        float x0 = -2.1f + i * 1.1f;
        quad(x0, 2.45f, 11.96f, x0 + 0.9f, 2.45f, 11.96f, x0 + 0.9f, 2.95f, 11.96f, x0, 2.95f, 11.96f, 40, 60, 90);
    }
    quad(-2.6f, 0, 11.965f, -2.5f, 0, 11.965f, -2.5f, 3.3f, 11.965f, -2.6f, 3.3f, 11.965f, 60, 60, 70); // moldura do portao
    quad(2.5f, 0, 11.965f, 2.6f, 0, 11.965f, 2.6f, 3.3f, 11.965f, 2.5f, 3.3f, 11.965f, 60, 60, 70);
    quad(-2.6f, 3.2f, 11.965f, 2.6f, 3.2f, 11.965f, 2.6f, 3.3f, 11.965f, -2.6f, 3.3f, 11.965f, 60, 60, 70);
}

static void bricks(float x0, float z0, float x1, float z1, int door) {
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    float dx = (x1 - x0) / len, dz = (z1 - z0) / len;
    for (int k = 1; k <= 10; k++) {
        float y = k * 0.4f;
        for (float t = (k % 2) * 0.5f; t < len; t += 1.0f) {
            float x = x0 + dx * t, z = z0 + dz * t;
            if (door && y - 0.4f < 3.2f && fabsf(x) < 2.5f) continue;
            line3(x, y - 0.4f, z, x, y, z, MORT);
        }
    }
}

static void roomLines(void) {
    bricks(-8, 11.99f, 8, 11.99f, 1);
    bricks(-8, -3.99f, 8, -3.99f, 0);
    bricks(-7.99f, -4, -7.99f, 12, 0);
    bricks(7.99f, -4, 7.99f, 12, 0);
}

static void drawUpgrades(int level) {
    for (int k = 0; k < 3; k++) BX(0, 3.9f, 2.0f + k * 4.0f, 1.2f, 0.04f, 0.12f, 255, 255, 230);
    for (int k = 0; k < 3; k++) RR(6.7f, 0.12f + k * 0.24f, 2.6f, 0.36f, 0.12f, 0.36f, 30, 30, 34);   // pilha de pneus
    RR(-6.8f, 0.5f, 8.2f, 0.3f, 0.5f, 0.3f, 40, 90, 170);                                            // tambores de oleo
    RR(-6.2f, 0.5f, 8.7f, 0.3f, 0.5f, 0.3f, 190, 60, 40);
    BX(-6.8f, 1.02f, 8.2f, 0.28f, 0.02f, 0.28f, 25, 25, 30);
    for (int k = 0; k < 3; k++) BX(7.7f, 0.5f + k * 0.5f, 7.0f, 0.25f, 0.02f, 1.3f, 120, 90, 60);   // prateleiras
    BX(7.6f, 0.62f, 6.2f, 0.18f, 0.1f, 0.25f, 150, 120, 70);
    BX(7.6f, 1.12f, 7.6f, 0.18f, 0.1f, 0.3f, 90, 110, 140);
    BX(7.6f, 1.62f, 6.8f, 0.18f, 0.1f, 0.25f, 200, 160, 60);
    BX(-7.6f, 1.2f, 1.0f, 0.1f, 0.3f, 0.1f, 200, 40, 40);                                            // extintor
    BX(-7.6f, 1.55f, 1.0f, 0.05f, 0.05f, 0.05f, 30, 30, 35);
    if (level >= 1) { // painel de ferramentas na parede
        BX(-7.85f, 1.8f, 6, 0.03f, 0.6f, 1.2f, 120, 90, 60);
        BX(-7.8f, 1.9f, 5.3f, 0.02f, 0.3f, 0.04f, 170, 170, 180);
        BX(-7.8f, 1.9f, 6.0f, 0.02f, 0.25f, 0.06f, 200, 50, 40);
        BX(-7.8f, 1.8f, 6.7f, 0.02f, 0.3f, 0.03f, 170, 170, 180);
    }
    if (level >= 2) {
        BX(-6.5f, 0.9f, 10.8f, 1.5f, 0.05f, 0.5f, 150, 110, 60);
        BX(-7.8f, 0.45f, 10.8f, 0.1f, 0.45f, 0.45f, 110, 80, 40);
        BX(-5.2f, 0.45f, 10.8f, 0.1f, 0.45f, 0.45f, 110, 80, 40);
        BX(-7.0f, 0.98f, 10.8f, 0.3f, 0.03f, 0.05f, 170, 170, 180);
        BX(-6.2f, 0.98f, 10.7f, 0.1f, 0.03f, 0.1f, 200, 50, 40);
    }
    if (level >= 3) {
        BX(6.5f, 1.0f, 11.4f, 1.0f, 1.0f, 0.5f, 200, 40, 40);
        for (int k = 0; k < 3; k++) {
            BX(6.5f, 0.5f + k * 0.6f, 10.89f, 0.95f, 0.02f, 0.01f, 30, 30, 30);
            BX(6.5f, 0.7f + k * 0.6f, 10.88f, 0.3f, 0.03f, 0.02f, 220, 220, 230);
        }
        BX(6.5f, 0.4f, 2.0f, 0.8f, 0.4f, 0.8f, 200, 40, 40);
    }
}

// ================= Veiculos e pecas =================
#define MAXP 40
typedef struct {
    float x, y, z, sx, sy, sz;
    int kind, price, st, old, nb, tight, open, cover, b0;
    float hinge;
    char name[24];
} Part;
static Part P[MAXP], SP[MAXP];
static int NP = 0, SN = 0;
static int vtype = V_CAR;
static float VX0 = -1.3f, VX1 = 1.3f, VZ0 = 3.6f, VZ1 = 8.4f;
static int inv[NV][MAXP];

static Part *BA;
static int *BN;
static int BT;

static int addPart(int kind, float x, float y, float z, float sx, float sy, float sz, int cover, float hinge, const char *nm) {
    Part *p = &BA[*BN];
    p->x = x; p->y = y; p->z = z; p->sx = sx; p->sy = sy; p->sz = sz;
    p->kind = kind;
    p->price = ((int)(KBASE[kind] * VMUL[BT])) / 10 * 10;
    if (p->price < 10) p->price = 10;
    p->st = 0; p->old = 0; p->nb = KBOLTS[kind]; p->tight = p->nb; p->open = 0;
    p->cover = cover; p->hinge = hinge; p->b0 = 0;
    strncpy(p->name, nm, 23); p->name[23] = 0;
    return (*BN)++;
}

// ---------- carrocerias com paineis retos e bem encaixados ----------
typedef struct {
    float w;                      // meia largura da carroceria
    float zr, zf;                 // traseira e frente
    float zl0, zl1;               // porta-malas (tampa): inicio e fim
    float zd0, zd1;               // porta: inicio e fim
    float zh0, zh1;               // capo: inicio e fim
    float yb, yt, yr;             // topo da porta, topo do capo, teto
    float zrw, zws, zrt, zft;     // vidro traseiro e para-brisa (base e topo)
    float dlow, ylid;             // base da porta, altura da tampa traseira
    float wz0, wz1, wr;           // rodas: z de tras, z da frente, raio
    int bed;                      // 1 = caminhonete (cacamba)
} Sedan;
static const Sedan SDN[3] = {
    {0.92f, 3.95f, 8.1f, 3.92f, 4.68f, 5.26f, 6.38f, 6.42f, 7.98f, 1.02f, 0.97f, 1.6f, 4.72f, 6.5f, 5.19f, 6.17f, 0.52f, 0.98f, 4.6f, 7.4f, 0.35f, 0},
    {0.84f, 4.0f, 8.0f, 4.0f, 5.1f, 5.5f, 6.4f, 6.75f, 7.95f, 0.98f, 0.93f, 1.48f, 5.15f, 6.72f, 5.5f, 6.25f, 0.5f, 0.94f, 4.7f, 7.3f, 0.33f, 0},
    {0.97f, 3.2f, 8.8f, 3.4f, 5.25f, 5.55f, 6.75f, 6.85f, 8.55f, 1.38f, 1.12f, 1.95f, 5.3f, 7.05f, 5.45f, 6.5f, 0.62f, 1.3f, 4.4f, 7.6f, 0.4f, 1},
};

static void sedanParts(const Sedan *d, int pickup, int fusca) {
    float w = d->w, wx = w + 0.07f, wr = d->wr;
    addPart(K_WHEEL, -wx, wr, d->wz0, 0.09f, wr, wr, -1, 0, "RODA TRAS ESQ");
    addPart(K_WHEEL,  wx, wr, d->wz0, 0.09f, wr, wr, -1, 0, "RODA TRAS DIR");
    addPart(K_WHEEL, -wx, wr, d->wz1, 0.09f, wr, wr, -1, 0, "RODA FRENTE ESQ");
    addPart(K_WHEEL,  wx, wr, d->wz1, 0.09f, wr, wr, -1, 0, "RODA FRENTE DIR");
    float hc = (d->zh0 + d->zh1) * 0.5f, hhz = (d->zh1 - d->zh0) * 0.5f - 0.01f;
    int h = addPart(K_HOOD, 0, d->yt, hc, w - 0.02f, 0.025f, hhz, -1, -1, fusca ? "CAPO DIANTEIRO" : "CAPO");
    float dz = (d->zd0 + d->zd1) * 0.5f, dhz = (d->zd1 - d->zd0) * 0.5f - 0.01f;
    float dy = (d->yb + d->dlow) * 0.5f, dhy = (d->yb - d->dlow) * 0.5f - 0.005f;
    addPart(K_DOOR, -w, dy, dz, 0.03f, dhy, dhz, -1, 0, "PORTA ESQ");
    addPart(K_DOOR,  w, dy, dz, 0.03f, dhy, dhz, -1, 0, "PORTA DIR");
    float lc = (d->zl0 + d->zl1) * 0.5f, lhz = (d->zl1 - d->zl0) * 0.5f - 0.01f;
    int lid = addPart(K_TRUNK, 0, d->ylid, lc, w - 0.02f, 0.025f, lhz, -1, 1,
                      pickup ? "TAMPA CACAMBA" : fusca ? "TAMPA TRASEIRA" : "PORTA-MALA");
    addPart(K_BUMPER, 0, 0.55f, d->zf + 0.02f, w, 0.13f, 0.08f, -1, 0, "PARACHOQUE FRENTE");
    addPart(K_BUMPER, 0, 0.55f, d->zr - 0.07f, w, 0.13f, 0.08f, -1, 0, "PARACHOQUE TRAS");
    float ey = d->yt - 0.27f;
    if (fusca) addPart(K_ENGINE, 0, ey, lc, w * 0.42f, 0.2f, 0.3f, lid, 0, "MOTOR");
    else addPart(K_ENGINE, 0, ey, hc, w * 0.42f, 0.2f, (d->zh1 - d->zh0) * 0.25f, h, 0, "MOTOR");
    addPart(K_BATT, w * 0.6f, ey - 0.04f, d->zh1 - 0.4f, 0.15f, 0.12f, 0.15f, h, 0, "BATERIA");
    float sy = wr * 0.62f, shy = wr * 0.58f, sx = w - 0.12f;
    addPart(K_SUSP, -sx, sy, d->wz0, 0.06f, shy, 0.06f, -1, 0, "AMORTECEDOR TRAS ESQ");
    addPart(K_SUSP,  sx, sy, d->wz0, 0.06f, shy, 0.06f, -1, 0, "AMORTECEDOR TRAS DIR");
    addPart(K_SUSP, -sx, sy, d->wz1, 0.06f, shy, 0.06f, -1, 0, "AMORTECEDOR FRENTE ESQ");
    addPart(K_SUSP,  sx, sy, d->wz1, 0.06f, shy, 0.06f, -1, 0, "AMORTECEDOR FRENTE DIR");
    float ez0 = d->zr + 0.3f, ez1 = fusca ? d->zd0 : d->zd1;
    addPart(K_EXH, w * 0.45f, pickup ? 0.27f : 0.22f, (ez0 + ez1) * 0.5f, 0.07f, 0.08f, (ez1 - ez0) * 0.5f, -1, 0, "ESCAPAMENTO");
    if (!fusca) addPart(K_RAD, 0, ey + 0.02f, d->zf - 0.12f, w * 0.48f, 0.22f, 0.03f, h, 0, "RADIADOR");
    float ly = (0.42f + d->yt) * 0.5f + 0.06f;
    addPart(K_LIGHT, -w * 0.7f, ly, d->zf + 0.01f, 0.15f, 0.08f, 0.04f, -1, 0, "FAROL ESQ");
    addPart(K_LIGHT,  w * 0.7f, ly, d->zf + 0.01f, 0.15f, 0.08f, 0.04f, -1, 0, "FAROL DIR");
    // freios (atras das rodas), lanternas, retrovisores, alternador, filtro de ar, tanque e cambio
    static const char *BRN[4] = {"FREIO TRAS ESQ", "FREIO TRAS DIR", "FREIO FRENTE ESQ", "FREIO FRENTE DIR"};
    for (int k = 0; k < 4; k++) {
        float sg = (BA[k].x > 0) ? 1.0f : -1.0f;
        addPart(K_BRAKE, BA[k].x - sg * (BA[k].sx + 0.03f), wr, BA[k].z, 0.03f, wr * 0.62f, wr * 0.62f, k, 0, BRN[k]);
    }
    float ymm = (0.42f + d->yt) * 0.5f;
    addPart(K_TAILL, -w * 0.72f, ymm + 0.05f, d->zr - 0.005f, 0.15f, 0.07f, 0.04f, -1, 0, "LANTERNA ESQ");
    addPart(K_TAILL,  w * 0.72f, ymm + 0.05f, d->zr - 0.005f, 0.15f, 0.07f, 0.04f, -1, 0, "LANTERNA DIR");
    addPart(K_MIRR, -(w + 0.09f), d->yb + 0.06f, d->zd1 - 0.05f, 0.05f, 0.06f, 0.08f, -1, 0, "RETROVISOR ESQ");
    addPart(K_MIRR,  (w + 0.09f), d->yb + 0.06f, d->zd1 - 0.05f, 0.05f, 0.06f, 0.08f, -1, 0, "RETROVISOR DIR");
    int bc = fusca ? lid : h;
    float az = fusca ? lc : hc;
    addPart(K_ALT, -w * 0.6f, ey - 0.05f, az + 0.1f, 0.09f, 0.09f, 0.09f, bc, 0, "ALTERNADOR");
    addPart(K_AIRF, -w * 0.72f, ey + 0.1f, az - 0.3f, 0.13f, 0.09f, 0.12f, bc, 0, "FILTRO DE AR");
    addPart(K_TANK, 0, 0.28f, d->zr + 0.9f, w * 0.38f, 0.1f, 0.45f, -1, 0, "TANQUE DE COMBUSTIVEL");
    addPart(K_GEAR, 0, 0.28f, dz, 0.16f, 0.1f, 0.5f, -1, 0, "CAMBIO");
}

static void wheelBrakes(float wr) {
    static const char *BRN[4] = {"FREIO TRAS ESQ", "FREIO TRAS DIR", "FREIO FRENTE ESQ", "FREIO FRENTE DIR"};
    for (int k = 0; k < 4; k++) {
        float sg = (BA[k].x > 0) ? 1.0f : -1.0f;
        addPart(K_BRAKE, BA[k].x - sg * (BA[k].sx + 0.03f), wr, BA[k].z, 0.03f, wr * 0.62f, wr * 0.62f, k, 0, BRN[k]);
    }
}

// onibus: o motor fica embaixo do piso, no fundo; abra a tampa por dentro
static void busParts(void) {
    addPart(K_WHEEL, -1.25f, 0.5f, 4.0f, 0.13f, 0.5f, 0.5f, -1, 0, "RODA TRAS ESQ");
    addPart(K_WHEEL,  1.25f, 0.5f, 4.0f, 0.13f, 0.5f, 0.5f, -1, 0, "RODA TRAS DIR");
    addPart(K_WHEEL, -1.25f, 0.5f, 8.0f, 0.13f, 0.5f, 0.5f, -1, 0, "RODA FRENTE ESQ");
    addPart(K_WHEEL,  1.25f, 0.5f, 8.0f, 0.13f, 0.5f, 0.5f, -1, 0, "RODA FRENTE DIR");
    int h = addPart(K_HOOD, 0, 0.84f, 3.4f, 0.9f, 0.03f, 0.8f, -1, 1, "TAMPA DO MOTOR");
    addPart(K_DOOR, -1.4f, 1.2f, 8.2f, 0.05f, 0.6f, 0.4f, -1, 0, "PORTA MOTORISTA");
    addPart(K_DOOR,  1.4f, 1.2f, 8.2f, 0.05f, 0.6f, 0.4f, -1, 0, "PORTA FRENTE");
    addPart(K_DOOR,  1.4f, 1.2f, 5.4f, 0.05f, 0.6f, 0.4f, -1, 0, "PORTA MEIO");
    addPart(K_BUMPER, 0, 0.6f, 9.7f, 1.1f, 0.15f, 0.08f, -1, 0, "PARACHOQUE FRENTE");
    addPart(K_BUMPER, 0, 0.6f, 2.3f, 1.1f, 0.15f, 0.08f, -1, 0, "PARACHOQUE TRAS");
    addPart(K_ENGINE, 0, 0.58f, 3.4f, 0.5f, 0.2f, 0.5f, h, 0, "MOTOR");
    addPart(K_BATT, 0.7f, 0.55f, 3.0f, 0.14f, 0.12f, 0.14f, h, 0, "BATERIA");
    addPart(K_RAD, 0, 0.55f, 2.62f, 0.5f, 0.2f, 0.03f, h, 0, "RADIADOR");
    addPart(K_ALT, -0.7f, 0.55f, 3.7f, 0.1f, 0.1f, 0.1f, h, 0, "ALTERNADOR");
    addPart(K_AIRF, -0.68f, 0.62f, 3.0f, 0.14f, 0.09f, 0.12f, h, 0, "FILTRO DE AR");
    addPart(K_SUSP, -0.95f, 0.3f, 4.0f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR TRAS ESQ");
    addPart(K_SUSP,  0.95f, 0.3f, 4.0f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR TRAS DIR");
    addPart(K_SUSP, -0.95f, 0.3f, 8.0f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR FRENTE ESQ");
    addPart(K_SUSP,  0.95f, 0.3f, 8.0f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR FRENTE DIR");
    addPart(K_EXH, 0.8f, 0.3f, 3.0f, 0.09f, 0.1f, 0.7f, -1, 0, "ESCAPAMENTO");
    addPart(K_LIGHT, -0.8f, 0.8f, 9.66f, 0.14f, 0.08f, 0.04f, -1, 0, "FAROL ESQ");
    addPart(K_LIGHT,  0.8f, 0.8f, 9.66f, 0.14f, 0.08f, 0.04f, -1, 0, "FAROL DIR");
    wheelBrakes(0.5f);
    addPart(K_TAILL, -1.0f, 0.95f, 2.41f, 0.2f, 0.1f, 0.04f, -1, 0, "LANTERNA ESQ");
    addPart(K_TAILL,  1.0f, 0.95f, 2.41f, 0.2f, 0.1f, 0.04f, -1, 0, "LANTERNA DIR");
    addPart(K_MIRR, -1.55f, 1.75f, 9.3f, 0.06f, 0.15f, 0.08f, -1, 0, "RETROVISOR ESQ");
    addPart(K_MIRR,  1.55f, 1.75f, 9.3f, 0.06f, 0.15f, 0.08f, -1, 0, "RETROVISOR DIR");
    addPart(K_TANK, -0.7f, 0.3f, 6.3f, 0.45f, 0.12f, 0.7f, -1, 0, "TANQUE DE COMBUSTIVEL");
    addPart(K_GEAR, 0, 0.3f, 4.9f, 0.18f, 0.1f, 0.5f, -1, 0, "CAMBIO");
}

static void truckParts(void) {
    addPart(K_WHEEL, -1.2f, 0.55f, 3.2f, 0.13f, 0.55f, 0.55f, -1, 0, "RODA TRAS ESQ");
    addPart(K_WHEEL,  1.2f, 0.55f, 3.2f, 0.13f, 0.55f, 0.55f, -1, 0, "RODA TRAS DIR");
    addPart(K_WHEEL, -1.2f, 0.55f, 8.6f, 0.13f, 0.55f, 0.55f, -1, 0, "RODA FRENTE ESQ");
    addPart(K_WHEEL,  1.2f, 0.55f, 8.6f, 0.13f, 0.55f, 0.55f, -1, 0, "RODA FRENTE DIR");
    int h = addPart(K_HOOD, 0, 1.5f, 9.6f, 0.95f, 0.06f, 0.55f, -1, -1, "CAPO");
    addPart(K_DOOR, -1.1f, 1.5f, 8.2f, 0.05f, 0.5f, 0.5f, -1, 0, "PORTA ESQ");
    addPart(K_DOOR,  1.1f, 1.5f, 8.2f, 0.05f, 0.5f, 0.5f, -1, 0, "PORTA DIR");
    addPart(K_TRUNK, 0, 1.7f, 2.0f, 1.1f, 0.7f, 0.04f, -1, 0, "PORTA DA CARGA");
    addPart(K_BUMPER, 0, 0.65f, 10.3f, 1.0f, 0.15f, 0.08f, -1, 0, "PARACHOQUE FRENTE");
    addPart(K_BUMPER, 0, 0.65f, 1.7f, 1.0f, 0.15f, 0.08f, -1, 0, "PARACHOQUE TRAS");
    addPart(K_ENGINE, 0, 1.15f, 9.6f, 0.45f, 0.25f, 0.4f, h, 0, "MOTOR");
    addPart(K_BATT, 0.6f, 1.15f, 10.0f, 0.15f, 0.12f, 0.15f, h, 0, "BATERIA");
    addPart(K_RAD, 0, 1.2f, 10.12f, 0.5f, 0.3f, 0.04f, h, 0, "RADIADOR");
    addPart(K_ALT, -0.6f, 1.1f, 9.4f, 0.1f, 0.1f, 0.1f, h, 0, "ALTERNADOR");
    addPart(K_AIRF, -0.7f, 1.3f, 9.8f, 0.14f, 0.1f, 0.12f, h, 0, "FILTRO DE AR");
    addPart(K_SUSP, -0.9f, 0.3f, 3.2f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR TRAS ESQ");
    addPart(K_SUSP,  0.9f, 0.3f, 3.2f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR TRAS DIR");
    addPart(K_SUSP, -0.9f, 0.3f, 8.6f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR FRENTE ESQ");
    addPart(K_SUSP,  0.9f, 0.3f, 8.6f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR FRENTE DIR");
    addPart(K_EXH, 0.9f, 0.35f, 6.0f, 0.1f, 0.1f, 2.2f, -1, 0, "ESCAPAMENTO");
    addPart(K_LIGHT, -0.7f, 1.0f, 10.24f, 0.14f, 0.08f, 0.04f, -1, 0, "FAROL ESQ");
    addPart(K_LIGHT,  0.7f, 1.0f, 10.24f, 0.14f, 0.08f, 0.04f, -1, 0, "FAROL DIR");
    wheelBrakes(0.55f);
    addPart(K_TAILL, -0.85f, 0.85f, 1.93f, 0.15f, 0.08f, 0.04f, -1, 0, "LANTERNA ESQ");
    addPart(K_TAILL,  0.85f, 0.85f, 1.93f, 0.15f, 0.08f, 0.04f, -1, 0, "LANTERNA DIR");
    addPart(K_MIRR, -1.25f, 1.9f, 8.75f, 0.06f, 0.14f, 0.08f, -1, 0, "RETROVISOR ESQ");
    addPart(K_MIRR,  1.25f, 1.9f, 8.75f, 0.06f, 0.14f, 0.08f, -1, 0, "RETROVISOR DIR");
    addPart(K_TANK, -0.7f, 0.42f, 6.0f, 0.35f, 0.14f, 0.8f, -1, 0, "TANQUE DE COMBUSTIVEL");
    addPart(K_GEAR, 0, 0.42f, 7.4f, 0.2f, 0.12f, 0.5f, -1, 0, "CAMBIO");
}

static void buildIntoOld(Part *arr, int *cnt, int t, int setg) {
    BA = arr; BN = cnt; BT = t; *cnt = 0;
    float x0 = -1.3f, x1 = 1.3f, z0 = 3.6f, z1 = 8.4f;
    int h;
    switch (t) {
    case V_CAR:
        addPart(K_WHEEL, -1.05f, 0.35f, 4.6f, 0.10f, 0.35f, 0.35f, -1, 0, "RODA TRAS ESQ");
        addPart(K_WHEEL,  1.05f, 0.35f, 4.6f, 0.10f, 0.35f, 0.35f, -1, 0, "RODA TRAS DIR");
        addPart(K_WHEEL, -1.05f, 0.35f, 7.4f, 0.10f, 0.35f, 0.35f, -1, 0, "RODA FRENTE ESQ");
        addPart(K_WHEEL,  1.05f, 0.35f, 7.4f, 0.10f, 0.35f, 0.35f, -1, 0, "RODA FRENTE DIR");
        h = addPart(K_HOOD, 0, 1.0f, 7.0f, 0.8f, 0.06f, 0.6f, -1, -1, "CAPO");
        addPart(K_DOOR, -0.95f, 0.85f, 5.7f, 0.05f, 0.30f, 0.5f, -1, 0, "PORTA ESQ");
        addPart(K_DOOR,  0.95f, 0.85f, 5.7f, 0.05f, 0.30f, 0.5f, -1, 0, "PORTA DIR");
        addPart(K_TRUNK, 0, 0.95f, 4.5f, 0.8f, 0.05f, 0.5f, -1, 1, "PORTA-MALA");
        addPart(K_BUMPER, 0, 0.6f, 8.1f, 0.8f, 0.15f, 0.08f, -1, 0, "PARACHOQUE FRENTE");
        addPart(K_BUMPER, 0, 0.6f, 3.9f, 0.8f, 0.15f, 0.08f, -1, 0, "PARACHOQUE TRAS");
        addPart(K_ENGINE, 0, 0.8f, 7.0f, 0.4f, 0.2f, 0.4f, h, 0, "MOTOR");
        addPart(K_BATT, 0.5f, 0.8f, 7.5f, 0.15f, 0.12f, 0.15f, h, 0, "BATERIA");
        addPart(K_SUSP, -0.8f, 0.22f, 4.6f, 0.06f, 0.2f, 0.06f, -1, 0, "AMORTECEDOR TRAS ESQ");
        addPart(K_SUSP,  0.8f, 0.22f, 4.6f, 0.06f, 0.2f, 0.06f, -1, 0, "AMORTECEDOR TRAS DIR");
        addPart(K_SUSP, -0.8f, 0.22f, 7.4f, 0.06f, 0.2f, 0.06f, -1, 0, "AMORTECEDOR FRENTE ESQ");
        addPart(K_SUSP,  0.8f, 0.22f, 7.4f, 0.06f, 0.2f, 0.06f, -1, 0, "AMORTECEDOR FRENTE DIR");
        addPart(K_EXH, 0.4f, 0.22f, 5.4f, 0.07f, 0.08f, 1.4f, -1, 0, "ESCAPAMENTO");
        addPart(K_RAD, 0, 0.78f, 7.72f, 0.45f, 0.25f, 0.04f, h, 0, "RADIADOR");
        addPart(K_LIGHT, -0.62f, 0.78f, 8.02f, 0.14f, 0.08f, 0.05f, -1, 0, "FAROL ESQ");
        addPart(K_LIGHT,  0.62f, 0.78f, 8.02f, 0.14f, 0.08f, 0.05f, -1, 0, "FAROL DIR");
        break;
    case V_FUSCA:
        x0 = -1.3f; x1 = 1.3f; z0 = 3.7f; z1 = 8.3f;
        addPart(K_WHEEL, -1.0f, 0.33f, 4.7f, 0.10f, 0.33f, 0.33f, -1, 0, "RODA TRAS ESQ");
        addPart(K_WHEEL,  1.0f, 0.33f, 4.7f, 0.10f, 0.33f, 0.33f, -1, 0, "RODA TRAS DIR");
        addPart(K_WHEEL, -1.0f, 0.33f, 7.3f, 0.10f, 0.33f, 0.33f, -1, 0, "RODA FRENTE ESQ");
        addPart(K_WHEEL,  1.0f, 0.33f, 7.3f, 0.10f, 0.33f, 0.33f, -1, 0, "RODA FRENTE DIR");
        h = addPart(K_HOOD, 0, 0.95f, 7.3f, 0.65f, 0.05f, 0.45f, -1, -1, "CAPO DIANTEIRO");
        addPart(K_DOOR, -0.9f, 0.85f, 5.9f, 0.05f, 0.28f, 0.42f, -1, 0, "PORTA ESQ");
        addPart(K_DOOR,  0.9f, 0.85f, 5.9f, 0.05f, 0.28f, 0.42f, -1, 0, "PORTA DIR");
        {
            int r = addPart(K_TRUNK, 0, 0.95f, 4.8f, 0.65f, 0.05f, 0.45f, -1, 1, "TAMPA TRASEIRA");
            addPart(K_BUMPER, 0, 0.55f, 8.15f, 0.75f, 0.12f, 0.06f, -1, 0, "PARACHOQUE FRENTE");
            addPart(K_BUMPER, 0, 0.55f, 3.85f, 0.75f, 0.12f, 0.06f, -1, 0, "PARACHOQUE TRAS");
            addPart(K_ENGINE, 0, 0.75f, 4.8f, 0.35f, 0.18f, 0.3f, r, 0, "MOTOR");
        }
        addPart(K_BATT, 0.45f, 0.78f, 7.3f, 0.12f, 0.1f, 0.12f, h, 0, "BATERIA");
        addPart(K_SUSP, -0.78f, 0.2f, 4.7f, 0.06f, 0.2f, 0.06f, -1, 0, "AMORTECEDOR TRAS ESQ");
        addPart(K_SUSP,  0.78f, 0.2f, 4.7f, 0.06f, 0.2f, 0.06f, -1, 0, "AMORTECEDOR TRAS DIR");
        addPart(K_SUSP, -0.78f, 0.2f, 7.3f, 0.06f, 0.2f, 0.06f, -1, 0, "AMORTECEDOR FRENTE ESQ");
        addPart(K_SUSP,  0.78f, 0.2f, 7.3f, 0.06f, 0.2f, 0.06f, -1, 0, "AMORTECEDOR FRENTE DIR");
        addPart(K_EXH, 0.35f, 0.2f, 4.5f, 0.07f, 0.08f, 0.6f, -1, 0, "ESCAPAMENTO");
        addPart(K_LIGHT, -0.55f, 0.85f, 8.0f, 0.1f, 0.1f, 0.05f, -1, 0, "FAROL ESQ");
        addPart(K_LIGHT,  0.55f, 0.85f, 8.0f, 0.1f, 0.1f, 0.05f, -1, 0, "FAROL DIR");
        break;
    case V_PICKUP:
        x0 = -1.4f; x1 = 1.4f; z0 = 3.2f; z1 = 8.8f;
        addPart(K_WHEEL, -1.1f, 0.4f, 4.4f, 0.12f, 0.4f, 0.4f, -1, 0, "RODA TRAS ESQ");
        addPart(K_WHEEL,  1.1f, 0.4f, 4.4f, 0.12f, 0.4f, 0.4f, -1, 0, "RODA TRAS DIR");
        addPart(K_WHEEL, -1.1f, 0.4f, 7.6f, 0.12f, 0.4f, 0.4f, -1, 0, "RODA FRENTE ESQ");
        addPart(K_WHEEL,  1.1f, 0.4f, 7.6f, 0.12f, 0.4f, 0.4f, -1, 0, "RODA FRENTE DIR");
        h = addPart(K_HOOD, 0, 1.15f, 7.6f, 0.85f, 0.06f, 0.6f, -1, -1, "CAPO");
        addPart(K_DOOR, -1.0f, 1.0f, 6.3f, 0.05f, 0.35f, 0.5f, -1, 0, "PORTA ESQ");
        addPart(K_DOOR,  1.0f, 1.0f, 6.3f, 0.05f, 0.35f, 0.5f, -1, 0, "PORTA DIR");
        addPart(K_TRUNK, 0, 1.2f, 4.5f, 0.8f, 0.04f, 0.85f, -1, 1, "TAMPA CACAMBA");
        addPart(K_BUMPER, 0, 0.65f, 8.7f, 0.9f, 0.15f, 0.08f, -1, 0, "PARACHOQUE FRENTE");
        addPart(K_BUMPER, 0, 0.65f, 3.3f, 0.9f, 0.15f, 0.08f, -1, 0, "PARACHOQUE TRAS");
        addPart(K_ENGINE, 0, 0.95f, 7.6f, 0.4f, 0.22f, 0.4f, h, 0, "MOTOR");
        addPart(K_BATT, 0.55f, 0.95f, 8.2f, 0.15f, 0.12f, 0.15f, h, 0, "BATERIA");
        addPart(K_SUSP, -0.85f, 0.25f, 4.4f, 0.07f, 0.25f, 0.07f, -1, 0, "AMORTECEDOR TRAS ESQ");
        addPart(K_SUSP,  0.85f, 0.25f, 4.4f, 0.07f, 0.25f, 0.07f, -1, 0, "AMORTECEDOR TRAS DIR");
        addPart(K_SUSP, -0.85f, 0.25f, 7.6f, 0.07f, 0.25f, 0.07f, -1, 0, "AMORTECEDOR FRENTE ESQ");
        addPart(K_SUSP,  0.85f, 0.25f, 7.6f, 0.07f, 0.25f, 0.07f, -1, 0, "AMORTECEDOR FRENTE DIR");
        addPart(K_EXH, 0.5f, 0.27f, 5.8f, 0.08f, 0.09f, 1.8f, -1, 0, "ESCAPAMENTO");
        addPart(K_RAD, 0, 0.95f, 8.42f, 0.5f, 0.3f, 0.04f, h, 0, "RADIADOR");
        addPart(K_LIGHT, -0.62f, 0.9f, 8.72f, 0.14f, 0.08f, 0.05f, -1, 0, "FAROL ESQ");
        addPart(K_LIGHT,  0.62f, 0.9f, 8.72f, 0.14f, 0.08f, 0.05f, -1, 0, "FAROL DIR");
        break;
    case V_BUS:
        x0 = -1.7f; x1 = 1.7f; z0 = 2.2f; z1 = 9.8f;
        addPart(K_WHEEL, -1.25f, 0.5f, 4.0f, 0.13f, 0.5f, 0.5f, -1, 0, "RODA TRAS ESQ");
        addPart(K_WHEEL,  1.25f, 0.5f, 4.0f, 0.13f, 0.5f, 0.5f, -1, 0, "RODA TRAS DIR");
        addPart(K_WHEEL, -1.25f, 0.5f, 8.0f, 0.13f, 0.5f, 0.5f, -1, 0, "RODA FRENTE ESQ");
        addPart(K_WHEEL,  1.25f, 0.5f, 8.0f, 0.13f, 0.5f, 0.5f, -1, 0, "RODA FRENTE DIR");
        h = addPart(K_HOOD, 0, 1.0f, 9.1f, 0.9f, 0.06f, 0.4f, -1, -1, "CAPO FRONTAL");
        addPart(K_DOOR, -1.4f, 1.2f, 8.2f, 0.05f, 0.6f, 0.4f, -1, 0, "PORTA MOTORISTA");
        addPart(K_DOOR,  1.4f, 1.2f, 8.2f, 0.05f, 0.6f, 0.4f, -1, 0, "PORTA FRENTE");
        addPart(K_DOOR,  1.4f, 1.2f, 5.4f, 0.05f, 0.6f, 0.4f, -1, 0, "PORTA MEIO");
        addPart(K_BUMPER, 0, 0.6f, 9.7f, 1.1f, 0.15f, 0.08f, -1, 0, "PARACHOQUE FRENTE");
        addPart(K_BUMPER, 0, 0.6f, 2.3f, 1.1f, 0.15f, 0.08f, -1, 0, "PARACHOQUE TRAS");
        addPart(K_ENGINE, 0, 0.8f, 9.1f, 0.45f, 0.2f, 0.3f, h, 0, "MOTOR");
        addPart(K_BATT, 0.6f, 0.8f, 9.3f, 0.15f, 0.12f, 0.15f, h, 0, "BATERIA");
        addPart(K_SUSP, -0.95f, 0.3f, 4.0f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR TRAS ESQ");
        addPart(K_SUSP,  0.95f, 0.3f, 4.0f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR TRAS DIR");
        addPart(K_SUSP, -0.95f, 0.3f, 8.0f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR FRENTE ESQ");
        addPart(K_SUSP,  0.95f, 0.3f, 8.0f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR FRENTE DIR");
        addPart(K_EXH, 0.8f, 0.3f, 4.5f, 0.09f, 0.1f, 2.0f, -1, 0, "ESCAPAMENTO");
        addPart(K_RAD, 0, 0.85f, 9.55f, 0.5f, 0.3f, 0.04f, h, 0, "RADIADOR");
        addPart(K_LIGHT, -0.8f, 0.8f, 9.66f, 0.14f, 0.08f, 0.04f, -1, 0, "FAROL ESQ");
        addPart(K_LIGHT,  0.8f, 0.8f, 9.66f, 0.14f, 0.08f, 0.04f, -1, 0, "FAROL DIR");
        break;
    case V_TRUCK:
        x0 = -1.7f; x1 = 1.7f; z0 = 1.6f; z1 = 10.4f;
        addPart(K_WHEEL, -1.2f, 0.55f, 3.2f, 0.13f, 0.55f, 0.55f, -1, 0, "RODA TRAS ESQ");
        addPart(K_WHEEL,  1.2f, 0.55f, 3.2f, 0.13f, 0.55f, 0.55f, -1, 0, "RODA TRAS DIR");
        addPart(K_WHEEL, -1.2f, 0.55f, 8.6f, 0.13f, 0.55f, 0.55f, -1, 0, "RODA FRENTE ESQ");
        addPart(K_WHEEL,  1.2f, 0.55f, 8.6f, 0.13f, 0.55f, 0.55f, -1, 0, "RODA FRENTE DIR");
        h = addPart(K_HOOD, 0, 1.5f, 9.6f, 0.95f, 0.06f, 0.55f, -1, -1, "CAPO");
        addPart(K_DOOR, -1.1f, 1.5f, 8.2f, 0.05f, 0.5f, 0.5f, -1, 0, "PORTA ESQ");
        addPart(K_DOOR,  1.1f, 1.5f, 8.2f, 0.05f, 0.5f, 0.5f, -1, 0, "PORTA DIR");
        addPart(K_TRUNK, 0, 1.7f, 2.0f, 1.1f, 0.7f, 0.04f, -1, 0, "PORTA DA CARGA");
        addPart(K_BUMPER, 0, 0.65f, 10.3f, 1.0f, 0.15f, 0.08f, -1, 0, "PARACHOQUE FRENTE");
        addPart(K_BUMPER, 0, 0.65f, 1.7f, 1.0f, 0.15f, 0.08f, -1, 0, "PARACHOQUE TRAS");
        addPart(K_ENGINE, 0, 1.15f, 9.6f, 0.45f, 0.25f, 0.4f, h, 0, "MOTOR");
        addPart(K_BATT, 0.6f, 1.15f, 10.0f, 0.15f, 0.12f, 0.15f, h, 0, "BATERIA");
        addPart(K_SUSP, -0.9f, 0.3f, 3.2f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR TRAS ESQ");
        addPart(K_SUSP,  0.9f, 0.3f, 3.2f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR TRAS DIR");
        addPart(K_SUSP, -0.9f, 0.3f, 8.6f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR FRENTE ESQ");
        addPart(K_SUSP,  0.9f, 0.3f, 8.6f, 0.08f, 0.28f, 0.08f, -1, 0, "AMORTECEDOR FRENTE DIR");
        addPart(K_EXH, 0.9f, 0.35f, 6.0f, 0.1f, 0.1f, 2.2f, -1, 0, "ESCAPAMENTO");
        addPart(K_RAD, 0, 1.2f, 10.12f, 0.5f, 0.3f, 0.04f, h, 0, "RADIADOR");
        addPart(K_LIGHT, -0.7f, 1.0f, 10.24f, 0.14f, 0.08f, 0.04f, -1, 0, "FAROL ESQ");
        addPart(K_LIGHT,  0.7f, 1.0f, 10.24f, 0.14f, 0.08f, 0.04f, -1, 0, "FAROL DIR");
        break;
    default: // V_MOTO
        x0 = -0.7f; x1 = 0.7f; z0 = 4.2f; z1 = 7.8f;
        addPart(K_WHEEL, 0, 0.35f, 7.2f, 0.08f, 0.35f, 0.35f, -1, 0, "RODA FRENTE");
        addPart(K_WHEEL, 0, 0.35f, 4.8f, 0.09f, 0.35f, 0.35f, -1, 0, "RODA TRAS");
        addPart(K_ENGINE, 0, 0.65f, 6.0f, 0.2f, 0.2f, 0.3f, -1, 0, "MOTOR");
        addPart(K_BATT, 0.22f, 0.85f, 5.5f, 0.1f, 0.1f, 0.1f, -1, 0, "BATERIA");
        addPart(K_SUSP, 0.12f, 0.5f, 7.0f, 0.04f, 0.28f, 0.04f, -1, 0, "SUSPENSAO FRENTE");
        addPart(K_SUSP, 0.12f, 0.4f, 4.9f, 0.04f, 0.22f, 0.04f, -1, 0, "SUSPENSAO TRAS");
        addPart(K_EXH, 0.25f, 0.4f, 5.0f, 0.05f, 0.05f, 0.6f, -1, 0, "ESCAPAMENTO");
        addPart(K_LIGHT, 0, 0.95f, 7.3f, 0.1f, 0.1f, 0.06f, -1, 0, "FAROL");
        addPart(K_TAILL, 0, 0.9f, 4.45f, 0.08f, 0.05f, 0.04f, -1, 0, "LANTERNA");
        addPart(K_BRAKE, 0.11f, 0.35f, 7.2f, 0.03f, 0.22f, 0.22f, 0, 0, "FREIO FRENTE");
        addPart(K_BRAKE, 0.11f, 0.35f, 4.8f, 0.03f, 0.22f, 0.22f, 1, 0, "FREIO TRAS");
        break;
    }
    if (setg) { vtype = t; VX0 = x0; VX1 = x1; VZ0 = z0; VZ1 = z1; }
}

static void buildInto(Part *arr, int *cnt, int t, int setg) {
    if (t == V_MOTO) { buildIntoOld(arr, cnt, t, setg); return; }
    BA = arr; BN = cnt; BT = t; *cnt = 0;
    if (t == V_BUS) {
        busParts();
        if (setg) { vtype = t; VX0 = -1.6f; VX1 = 1.6f; VZ0 = 2.2f; VZ1 = 9.8f; }
        return;
    }
    if (t == V_TRUCK) {
        truckParts();
        if (setg) { vtype = t; VX0 = -1.7f; VX1 = 1.7f; VZ0 = 1.6f; VZ1 = 10.4f; }
        return;
    }
    const Sedan *d = &SDN[t == V_CAR ? 0 : t == V_FUSCA ? 1 : 2];
    sedanParts(d, t == V_PICKUP, t == V_FUSCA);
    if (setg) { vtype = t; VX0 = -(d->w + 0.45f); VX1 = d->w + 0.45f; VZ0 = d->zr - 0.35f; VZ1 = d->zf + 0.35f; }
}

static void buildVehicle(int t) { buildInto(P, &NP, t, 1); }
static void shopBuild(int t) { buildInto(SP, &SN, t, 0); }

static void resetParts(void) {
    for (int i = 0; i < NP; i++) { P[i].st = 0; P[i].old = 0; P[i].tight = P[i].nb; P[i].open = 0; P[i].b0 = 0; }
}

static int hitveh(float x, float z) {
    if (NP == 0) return 0;
    if (vtype == V_BUS) { // onibus oco: so passa pelas portas abertas ou removidas
        if (!(x > -1.6f && x < 1.6f && z > 2.2f && z < 9.8f)) return 0;
        if (x > -1.25f && x < 1.25f && z > 2.55f && z < 9.45f) return 0;
        for (int i = 0; i < NP; i++)
            if (P[i].kind == K_DOOR && (P[i].open || P[i].st == 2) && fabsf(z - P[i].z) < P[i].sz + 0.15f && ((x > 0) == (P[i].x > 0)))
                return 0;
        return 1;
    }
    return x > VX0 && x < VX1 && z > VZ0 && z < VZ1;
}
static int openable(int k) { return k == K_HOOD || k == K_DOOR || k == K_TRUNK; }
static int needsLift(int k) { return k == K_SUSP || k == K_EXH || k == K_TANK || k == K_GEAR; }
static int hidden(int i) {
    int c = P[i].cover;
    return c >= 0 && P[c].st != 2 && !P[c].open;
}

// caixa atual da peca (considera aberta)
static void partBox(int i, float *cx, float *cy, float *cz, float *hx, float *hy, float *hz) {
    Part *p = &P[i];
    *cx = p->x; *cy = p->y; *cz = p->z; *hx = p->sx; *hy = p->sy; *hz = p->sz;
    if (p->open && p->st != 2) {
        float sgn = (p->x > 0) ? 1.0f : -1.0f;
        int flat = (p->kind == K_HOOD) || (p->kind == K_TRUNK && p->sy <= p->sx && p->sy <= p->sz);
        if (flat) {
            float hg = (p->hinge < 0) ? -1.0f : 1.0f;
            float ca = cosf(LID_ANGLE), sa = sinf(LID_ANGLE);
            *cz = p->z + hg * p->sz - hg * ca * p->sz;
            *cy = p->y + sa * p->sz;
            *hy = sa * p->sz + p->sy * ca;
            *hz = ca * p->sz + p->sy * sa;
        } else if (p->kind == K_DOOR) {
            *cx = p->x + sgn * p->sz; *cz = p->z + p->sz; *hx = p->sz; *hz = 0.04f;
        } else if (p->kind == K_TRUNK) {
            *cx = p->x + p->sx; *cz = p->z - p->sx; *hx = 0.04f; *hz = p->sx;
        }
    }
}

// roda redonda: pneu de 12 lados, parede lateral e calota
static void wheelRound(float cx, float cy, float cz, float hx, float r, float sgn, int bad) {
    const int N = 16;
    int so = outl;
    outl = 0;
    int tr_ = bad ? 170 : 35, tg = bad ? 50 : 35, tb = bad ? 40 : 38;
    for (int i = 0; i < N; i++) { // banda de rodagem
        float a0 = i * PI2 / N, a1 = (i + 1) * PI2 / N, am = (a0 + a1) * 0.5f;
        float y0 = cy + r * sinf(a0), z0 = cz + r * cosf(a0), y1 = cy + r * sinf(a1), z1 = cz + r * cosf(a1);
        float v[4][3] = {{cx - hx, y0, z0}, {cx + hx, y0, z0}, {cx + hx, y1, z1}, {cx - hx, y1, z1}};
        float nn[3] = {0, sinf(am), cosf(am)};
        poly(v, tr_, tg, tb, nn, 1, 0);
    }
    for (int sd = -1; sd <= 1; sd += 2) {
        if (fabsf(cx) > 0.05f && (float)sd != sgn) continue; // so o lado de fora (moto mostra os dois)
        float xo = cx + sd * hx;
        float nn[3] = {(float)sd, 0, 0};
        for (int i = 0; i < N; i++) { // parede lateral do pneu
            float a0 = i * PI2 / N, a1 = (i + 1) * PI2 / N;
            float ri = r * 0.62f;
            float v[4][3] = {{xo, cy + ri * sinf(a0), cz + ri * cosf(a0)}, {xo, cy + r * sinf(a0), cz + r * cosf(a0)},
                             {xo, cy + r * sinf(a1), cz + r * cosf(a1)}, {xo, cy + ri * sinf(a1), cz + ri * cosf(a1)}};
            poly(v, tr_ + 8, tg + 8, tb + 8, nn, 1, 0);
        }
        for (int i = 0; i < N; i += 2) { // calota (leque a partir do centro)
            float a0 = i * PI2 / N, a1 = (i + 1) * PI2 / N, a2 = (i + 2) * PI2 / N, rr = r * 0.62f;
            float v[4][3] = {{xo, cy, cz}, {xo, cy + rr * sinf(a0), cz + rr * cosf(a0)},
                             {xo, cy + rr * sinf(a1), cz + rr * cosf(a1)}, {xo, cy + rr * sinf(a2), cz + rr * cosf(a2)}};
            poly(v, 190, 190, 200, nn, 1, 0);
        }
    }
    outl = so;
}

static void glass(float a0, float a1, float a2, float b0, float b1, float b2,
                  float c0, float c1, float c2, float d0, float d1, float d2) {
    quad(a0, a1, a2, b0, b1, b2, c0, c1, c2, d0, d1, d2, 45, 75, 105);
}

#define BP(cx, cy, cz, hx, hy, hz, r, g, b) \
    boxf(cx, cy, cz, hx, hy, hz, bad ? 170 : (r), bad ? 50 : (g), bad ? 40 : (b), 0)
#define SBP(cx, cy, cz, hx, hy, hz, r, g, b, e) \
    sbox(cx, cy, cz, hx, hy, hz, bad ? 170 : (r), bad ? 50 : (g), bad ? 40 : (b), e)

static void drawBolts(int i, float cx, float cy, float cz, float hx, float hy, float hz) {
    Part *p = &P[i];
    float sgn = (cx > 0) ? 1.0f : -1.0f;
    int flat = (p->kind == K_HOOD) || (p->kind == K_TRUNK && p->sy <= p->sx && p->sy <= p->sz);
    for (int k = 0; k < p->nb; k++) {
        int loose = (k >= p->tight);
        float o = loose ? 0.045f : 0.0f;
        float x = cx, y = cy, z = cz;
        float r = hy * 0.3f;
        switch (p->kind) {
        case K_WHEEL: x = cx + sgn * (hx + 0.03f + o); y = cy + ((k & 1) ? r : -r); z = cz + ((k & 2) ? r : -r); break;
        case K_HOOD: case K_TRUNK:
            if (flat && !p->open) { x = cx + (k ? hx * 0.75f : -hx * 0.75f); y = cy + hy + o; z = cz + ((p->hinge < 0) ? -hz * 0.8f : hz * 0.8f); }
            else if (flat) { x = cx + (k ? hx * 0.75f : -hx * 0.75f); y = p->y + o; z = p->z + ((p->hinge < 0) ? -p->sz : p->sz); }
            else { x = cx + (k ? hx * 0.75f : -hx * 0.75f); y = cy; z = cz - (hz + 0.02f + o); }
            break;
        case K_DOOR:
            if (!p->open) { x = cx + sgn * (hx + 0.02f + o); y = cy + (k ? hy * 0.65f : -hy * 0.65f); z = cz - hz * 0.85f; }
            else { x = cx - sgn * hx * 0.9f; y = cy + (k ? hy * 0.65f : -hy * 0.65f); z = cz + hz + o; }
            break;
        case K_BUMPER: x = cx + (k ? hx * 0.75f : -hx * 0.75f); y = cy; z = cz + ((cz > 6.0f) ? (hz + 0.02f + o) : -(hz + 0.02f + o)); break;
        case K_ENGINE: x = cx + ((k & 1) ? hx * 0.85f : -hx * 0.85f); y = cy + hy + o; z = cz + ((k & 2) ? hz * 0.85f : -hz * 0.85f); break;
        case K_SUSP: x = cx + (k ? hx * 1.6f : -hx * 1.6f); y = cy + hy + o; z = cz; break;
        case K_EXH: x = cx + (k ? hx * 1.3f : -hx * 1.3f); y = cy; z = cz + hz + 0.02f + o; break;
        case K_RAD: x = cx + (k ? hx * 0.85f : -hx * 0.85f); y = cy + hy + o; z = cz; break;
        case K_LIGHT: x = cx + (k ? hx * 0.7f : -hx * 0.7f); y = cy; z = cz + hz + 0.02f + o; break;
        default: x = cx + (k ? hx * 0.8f : -hx * 0.8f); y = cy + hy + 0.02f + o; z = cz; break;
        }
        if (loose) boxf(x, y, z, 0.025f, 0.025f, 0.025f, 240, 170, 30, 0);
        else       boxf(x, y, z, 0.025f, 0.025f, 0.025f, 190, 190, 200, 0);
    }
}

static void drawPart(int i) {
    Part *p = &P[i];
    if (p->st == 2 || hidden(i)) return;
    int bad = (p->st == 1);
    float cx, cy, cz, hx, hy, hz;
    partBox(i, &cx, &cy, &cz, &hx, &hy, &hz);
    float sgn = (cx > 0) ? 1.0f : -1.0f;
    switch (p->kind) {
    case K_WHEEL:
        wheelRound(cx, cy, cz, hx, hy, sgn, bad);
        break;
    case K_HOOD:
        if (p->open) openLid(cx, p->y, p->z + ((p->hinge < 0) ? -p->sz : p->sz), p->sx, p->sy, p->sz, (p->hinge < 0) ? -1.0f : 1.0f,
                             bad ? 170 : CR, bad ? 50 : CG, bad ? 40 : CB);
        else BP(cx, cy, cz, hx, hy, hz, CR, CG, CB);
        if (!p->open) {
            BP(cx - hx * 0.4f, cy + hy + 0.01f, cz, hx * 0.15f, 0.01f, hz * 0.5f, CR * 2 / 3, CG * 2 / 3, CB * 2 / 3);
            BP(cx + hx * 0.4f, cy + hy + 0.01f, cz, hx * 0.15f, 0.01f, hz * 0.5f, CR * 2 / 3, CG * 2 / 3, CB * 2 / 3);
        }
        break;
    case K_DOOR:
        BP(cx, cy, cz, hx, hy, hz, CR, CG, CB);
        if (!p->open) {
            BX(cx + sgn * (hx + 0.02f), cy + hy * 0.6f, cz + hz * 0.5f, 0.03f, 0.03f, 0.1f, 200, 200, 210);
        }
        break;
    case K_TRUNK:
        if (p->open && p->sy <= p->sx && p->sy <= p->sz)
            openLid(cx, p->y, p->z + ((p->hinge < 0) ? -p->sz : p->sz), p->sx, p->sy, p->sz, (p->hinge < 0) ? -1.0f : 1.0f,
                    bad ? 170 : CR, bad ? 50 : CG, bad ? 40 : CB);
        else BP(cx, cy, cz, hx, hy, hz, CR, CG, CB);
        break;
    case K_BUMPER:
        SBP(cx, cy, cz, hx, hy, hz, 110, 110, 120, 0.3f);
        if (cz > 6.0f) BX(cx, cy, cz + hz + 0.01f, hx * 0.45f, hy * 0.35f, 0.01f, 30, 30, 35);
        else BX(cx, cy, cz - hz - 0.01f, hx * 0.25f, hy * 0.5f, 0.01f, 240, 240, 240);
        break;
    case K_ENGINE:
        BP(cx, cy, cz, hx, hy, hz, 120, 120, 130);
        for (int k = 0; k < 4; k++) BP(cx, cy + hy + 0.02f, cz - hz * 0.7f + k * hz * 0.47f, hx * 0.3f, 0.05f, 0.06f, 80, 80, 85);
        BP(cx + hx * 0.6f, cy + hy * 0.25f, cz, 0.05f, hy * 0.5f, hz * 0.75f, 200, 60, 40);
        break;
    case K_SUSP: // amortecedor com mola
        BP(cx, cy, cz, hx, hy, hz, 160, 160, 170);
        for (int k = 0; k < 4; k++) BP(cx, cy - hy * 0.6f + k * hy * 0.4f, cz, hx * 1.8f, 0.015f, hz * 1.8f, 230, 170, 40);
        break;
    case K_EXH: // cano, abafador e ponteira
        BP(cx, cy, cz, hx, hy, hz, 120, 120, 125);
        BP(cx, cy - 0.01f, cz - hz * 0.6f, hx * 2.2f, hy * 1.8f, hz * 0.3f, 100, 100, 105);
        BP(cx, cy, cz - hz - 0.04f, hx * 0.8f, hy * 0.8f, 0.05f, 200, 200, 210);
        break;
    case K_RAD:
        BP(cx, cy, cz, hx, hy, hz, 50, 50, 55);
        for (int k = 0; k < 4; k++) BP(cx, cy - hy * 0.6f + k * hy * 0.4f, cz + hz + 0.005f, hx * 0.95f, 0.01f, 0.005f, 140, 140, 150);
        break;
    case K_TAILL:
        BP(cx, cy, cz, hx, hy, hz, 220, 30, 30);
        BX(cx, cy, cz - hz - 0.005f, hx * 0.5f, hy * 0.5f, 0.01f, 255, 120, 100);
        break;
    case K_MIRR:
        BP(cx, cy, cz, hx, hy, hz, CR, CG, CB);
        BX(cx + sgn * hx, cy, cz, 0.01f, hy * 0.8f, hz * 0.85f, 60, 90, 120);
        BX(cx - sgn * (hx + 0.03f), cy - hy * 0.5f, cz + hz * 0.2f, 0.04f, 0.02f, 0.03f, 30, 30, 35);
        break;
    case K_ALT:
        BP(cx, cy, cz, hx, hy, hz, 90, 90, 100);
        BP(cx, cy, cz + hz + 0.02f, hx * 0.7f, hy * 0.7f, 0.03f, 160, 160, 170);
        break;
    case K_AIRF:
        BP(cx, cy, cz, hx, hy, hz, 200, 190, 150);
        for (int k = 0; k < 3; k++) BX(cx, cy + hy + 0.01f, cz - hz * 0.6f + k * hz * 0.6f, hx * 0.9f, 0.01f, 0.015f, 80, 75, 60);
        break;
    case K_BRAKE:
        BP(cx, cy, cz, hx, hy, hz, 140, 140, 150);
        BP(cx + sgn * (hx + 0.02f), cy + hy * 0.55f, cz, 0.03f, hy * 0.35f, hz * 0.3f, 200, 40, 40);
        break;
    case K_TANK:
        BP(cx, cy, cz, hx, hy, hz, 90, 90, 100);
        BX(cx, cy - hy - 0.01f, cz - hz * 0.4f, hx * 1.05f, 0.01f, 0.03f, 50, 50, 55);
        BX(cx, cy - hy - 0.01f, cz + hz * 0.4f, hx * 1.05f, 0.01f, 0.03f, 50, 50, 55);
        break;
    case K_GEAR:
        BP(cx, cy, cz, hx, hy, hz, 100, 100, 110);
        BX(cx, cy, cz + hz + 0.1f, 0.03f, 0.03f, 0.1f, 70, 70, 75);
        break;
    case K_LIGHT:
        BP(cx, cy, cz - hz * 0.5f, hx * 1.15f, hy * 1.15f, hz * 0.5f, 60, 60, 65);
        SBP(cx, cy, cz, hx, hy, hz, 255, 240, 170, 0.4f);
        break;
    default:
        BP(cx, cy, cz, hx, hy, hz, 25, 25, 30);
        BX(cx - hx * 0.5f, cy + hy + 0.04f, cz, 0.03f, 0.03f, 0.03f, 220, 60, 50);
        BX(cx + hx * 0.5f, cy + hy + 0.04f, cz, 0.03f, 0.03f, 0.03f, 60, 60, 70);
        break;
    }
    drawBolts(i, cx, cy, cz, hx, hy, hz);
}

static void drawBodyOld(void) {
    switch (vtype) {
    case V_CAR:
        RB(0, 0.5f, 6, 0.9f, 0.15f, 2.0f, 150, 150, 160);
        RB(0, 0.72f, 4.5f, 0.85f, 0.1f, 0.55f, CR, CG, CB);
        RB(0, 0.75f, 7.8f, 0.85f, 0.1f, 0.2f, CR, CG, CB);
        RB(-0.82f, 0.8f, 7.0f, 0.08f, 0.15f, 0.6f, CR, CG, CB);
        RB( 0.82f, 0.8f, 7.0f, 0.08f, 0.15f, 0.6f, CR, CG, CB);
        for (int k = 0; k < 4; k++) BX((k & 1) ? 0.86f : -0.86f, 1.2f, (k & 2) ? 6.4f : 5.0f, 0.05f, 0.4f, 0.05f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
        RB(0, 1.62f, 5.7f, 0.92f, 0.04f, 0.78f, CR, CG, CB);
        RR(-0.65f, 0.78f, 3.98f, 0.14f, 0.07f, 0.03f, 220, 30, 30);
        RR( 0.65f, 0.78f, 3.98f, 0.14f, 0.07f, 0.03f, 220, 30, 30);
        BX(-0.4f, 0.78f, 5.4f, 0.28f, 0.12f, 0.25f, 30, 30, 35);
        BX( 0.4f, 0.78f, 5.4f, 0.28f, 0.12f, 0.25f, 30, 30, 35);
        BX(-0.4f, 1.1f, 5.15f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
        BX( 0.4f, 1.1f, 5.15f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
        glass(-0.84f, 1.06f, 6.43f, 0.84f, 1.06f, 6.43f, 0.84f, 1.58f, 6.43f, -0.84f, 1.58f, 6.43f);
        glass(-0.84f, 1.0f, 4.97f, 0.84f, 1.0f, 4.97f, 0.84f, 1.58f, 4.97f, -0.84f, 1.58f, 4.97f);
        BX(0, 0.66f, 8.02f, 0.45f, 0.06f, 0.02f, 25, 25, 28);
        BX(0, 0.95f, 6.25f, 0.8f, 0.14f, 0.1f, 45, 45, 50);
        BX(-0.4f, 1.1f, 6.05f, 0.14f, 0.14f, 0.02f, 20, 20, 20);
        BX(0, 0.8f, 5.75f, 0.08f, 0.1f, 0.35f, 55, 55, 60);
        break;
    case V_FUSCA:
        RR(0, 0.5f, 6, 0.85f, 0.15f, 1.85f, 150, 150, 160);
        RR(0, 0.78f, 6.1f, 0.8f, 0.13f, 1.6f, CR, CG, CB);
        RR(0, 1.45f, 5.95f, 0.7f, 0.04f, 0.6f, CR, CG, CB);
        for (int k = 0; k < 4; k++) BX((k & 1) ? 0.72f : -0.72f, 1.15f, (k & 2) ? 6.4f : 5.5f, 0.04f, 0.3f, 0.04f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
        RR(-1.0f, 0.62f, 4.7f, 0.18f, 0.1f, 0.38f, CR, CG, CB);
        RR( 1.0f, 0.62f, 4.7f, 0.18f, 0.1f, 0.38f, CR, CG, CB);
        RR(-1.0f, 0.62f, 7.3f, 0.18f, 0.1f, 0.38f, CR, CG, CB);
        RR( 1.0f, 0.62f, 7.3f, 0.18f, 0.1f, 0.38f, CR, CG, CB);
        RR(-0.55f, 0.8f, 3.98f, 0.1f, 0.07f, 0.03f, 220, 30, 30);
        RR( 0.55f, 0.8f, 3.98f, 0.1f, 0.07f, 0.03f, 220, 30, 30);
        BX(-0.35f, 0.78f, 5.6f, 0.25f, 0.12f, 0.2f, 40, 30, 30);
        BX( 0.35f, 0.78f, 5.6f, 0.25f, 0.12f, 0.2f, 40, 30, 30);
        BX(0, 0.95f, 6.5f, 0.7f, 0.1f, 0.08f, 45, 45, 50);
        BX(-0.35f, 1.05f, 6.25f, 0.12f, 0.12f, 0.02f, 20, 20, 20);
        glass(-0.7f, 1.0f, 6.45f, 0.7f, 1.0f, 6.45f, 0.7f, 1.42f, 6.42f, -0.7f, 1.42f, 6.42f);
        glass(-0.7f, 1.0f, 5.47f, 0.7f, 1.0f, 5.47f, 0.7f, 1.42f, 5.5f, -0.7f, 1.42f, 5.5f);
        break;
    case V_PICKUP:
        RB(0, 0.55f, 6, 0.95f, 0.18f, 2.6f, 150, 150, 160);
        RB(0, 0.85f, 8.4f, 0.9f, 0.12f, 0.3f, CR, CG, CB);
        BX(0, 0.78f, 4.5f, 0.9f, 0.04f, 0.9f, 60, 60, 65);
        BX(-0.92f, 1.05f, 4.5f, 0.04f, 0.27f, 0.9f, CR, CG, CB);
        BX( 0.92f, 1.05f, 4.5f, 0.04f, 0.27f, 0.9f, CR, CG, CB);
        BX(0, 1.05f, 5.4f, 0.9f, 0.27f, 0.04f, CR, CG, CB);
        BX(0, 0.9f, 3.6f, 0.9f, 0.2f, 0.04f, CR, CG, CB);
        for (int k = 0; k < 4; k++) BX((k & 1) ? 0.93f : -0.93f, 1.45f, (k & 2) ? 6.85f : 5.7f, 0.05f, 0.4f, 0.05f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
        RB(0, 1.88f, 6.28f, 0.95f, 0.04f, 0.68f, CR, CG, CB);
        BX(-0.4f, 1.0f, 6.0f, 0.28f, 0.12f, 0.25f, 30, 30, 35);
        BX( 0.4f, 1.0f, 6.0f, 0.28f, 0.12f, 0.25f, 30, 30, 35);
        BX(-0.4f, 1.35f, 5.75f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
        BX( 0.4f, 1.35f, 5.75f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
        BX(0, 1.2f, 6.85f, 0.85f, 0.14f, 0.08f, 45, 45, 50);
        glass(-0.9f, 1.15f, 6.9f, 0.9f, 1.15f, 6.9f, 0.9f, 1.85f, 6.9f, -0.9f, 1.85f, 6.9f);
        glass(-0.9f, 1.15f, 5.62f, 0.9f, 1.15f, 5.62f, 0.9f, 1.85f, 5.62f, -0.9f, 1.85f, 5.62f);
        break;
    case V_BUS:
        RB(0, 0.6f, 6, 1.4f, 0.2f, 3.6f, 150, 150, 160);
        RB(0, 2.4f, 6, 1.45f, 0.05f, 3.65f, CR, CG, CB);
        BX(0, 1.45f, 2.45f, 1.4f, 0.8f, 0.04f, CR, CG, CB);
        RB(0, 1.0f, 6.0f, 1.42f, 0.2f, 3.55f, CR, CG, CB);
        for (int k = 0; k < 7; k++) {
            float z = 2.8f + k * 1.0f;
            BX(-1.42f, 1.9f, z, 0.04f, 0.5f, 0.04f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
            BX( 1.42f, 1.9f, z, 0.04f, 0.5f, 0.04f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
        }
        for (int r = 0; r < 5; r++) {
            float z = 3.0f + r * 1.0f;
            BX(-0.75f, 1.1f, z, 0.3f, 0.12f, 0.25f, 40, 40, 70);
            BX( 0.75f, 1.1f, z, 0.3f, 0.12f, 0.25f, 40, 40, 70);
            BX(-0.75f, 1.5f, z - 0.2f, 0.3f, 0.3f, 0.04f, 40, 40, 70);
            BX( 0.75f, 1.5f, z - 0.2f, 0.3f, 0.3f, 0.04f, 40, 40, 70);
        }
        BX(0, 1.35f, 9.35f, 1.4f, 0.3f, 0.05f, 45, 45, 50);
        BX(-1.0f, 1.2f, 8.9f, 0.14f, 0.14f, 0.02f, 20, 20, 20);
        glass(-1.35f, 1.2f, 9.42f, 1.35f, 1.2f, 9.42f, 1.35f, 2.3f, 9.42f, -1.35f, 2.3f, 9.42f);
        glass(-1.3f, 1.3f, 2.47f, 1.3f, 1.3f, 2.47f, 1.3f, 2.3f, 2.47f, -1.3f, 2.3f, 2.47f);
        break;
    case V_TRUCK:
        RB(0, 0.7f, 6, 1.1f, 0.2f, 4.2f, 150, 150, 160);
        RB(0, 1.25f, 8.7f, 1.1f, 0.35f, 0.6f, CR, CG, CB);
        for (int k = 0; k < 4; k++) BX((k & 1) ? 1.08f : -1.08f, 1.9f, (k & 2) ? 8.6f : 7.7f, 0.05f, 0.4f, 0.05f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
        RB(0, 2.3f, 8.15f, 1.1f, 0.04f, 0.6f, CR, CG, CB);
        BX(-1.18f, 1.6f, 4.9f, 0.04f, 0.9f, 2.9f, 200, 200, 210);
        BX( 1.18f, 1.6f, 4.9f, 0.04f, 0.9f, 2.9f, 200, 200, 210);
        BX(0, 2.5f, 4.9f, 1.2f, 0.04f, 2.9f, 200, 200, 210);
        BX(0, 1.6f, 7.8f, 1.2f, 0.9f, 0.04f, 200, 200, 210);
        BX(-0.4f, 1.3f, 8.2f, 0.3f, 0.12f, 0.25f, 30, 30, 35);
        BX( 0.4f, 1.3f, 8.2f, 0.3f, 0.12f, 0.25f, 30, 30, 35);
        BX(0, 1.5f, 9.05f, 1.0f, 0.14f, 0.08f, 45, 45, 50);
        glass(-1.05f, 1.45f, 8.63f, 1.05f, 1.45f, 8.63f, 1.05f, 2.25f, 8.63f, -1.05f, 2.25f, 8.63f);
        break;
    default: // moto
        BX(0, 0.6f, 6.0f, 0.05f, 0.15f, 0.9f, 120, 120, 130);
        RR(0, 1.0f, 6.3f, 0.18f, 0.12f, 0.35f, CR, CG, CB);
        RR(0, 0.95f, 5.4f, 0.15f, 0.05f, 0.4f, 30, 30, 35);
        BX(0, 0.7f, 7.0f, 0.04f, 0.35f, 0.04f, 160, 160, 170);
        BX(0, 1.1f, 7.0f, 0.35f, 0.03f, 0.04f, 60, 60, 65);
        BX(0, 0.45f, 5.0f, 0.04f, 0.04f, 0.45f, 110, 110, 120);
        break;
    }
}

static float lin(float a, float b, float t) { return a + (b - a) * t; }

// carro, fusca e caminhonete: casco com bordas retas, vaos para porta, capo e tampa
static void sedanBody(const Sedan *d) {
    float w = d->w, zr = d->zr, zf = d->zf, yb = d->yb, yt = d->yt, yr = d->yr;
    float zmid = (zr + zf) * 0.5f;
    float ym = (0.42f + yt) * 0.5f, hym = (yt - 0.42f) * 0.5f;
    float zdm = (d->zd0 + d->zd1) * 0.5f, hzd = (d->zd1 - d->zd0) * 0.5f;
    float ybase = yt + 0.01f, ytop = yr - 0.02f, so = yt - 0.97f;

    BX(0, 0.40f, zmid, w - 0.02f, 0.10f, (zf - zr) * 0.5f, 50, 50, 55);                 // por baixo
    BX(-w, 0.43f, zdm, 0.03f, 0.09f, hzd + 0.02f, CR, CG, CB);                           // soleiras
    BX( w, 0.43f, zdm, 0.03f, 0.09f, hzd + 0.02f, CR, CG, CB);
    // frente: nariz, grade, paralamas e parede do motor
    BX(0, ym, zf - 0.02f, w - 0.01f, hym, 0.03f, CR, CG, CB);
    BX(0, 0.62f, zf + 0.012f, w * 0.5f, 0.09f, 0.012f, 20, 20, 24);
    float zfs = (d->zd1 + zf) * 0.5f, hzf = (zf - d->zd1) * 0.5f;
    BX(-w, ym, zfs, 0.03f, hym, hzf, CR, CG, CB);
    BX( w, ym, zfs, 0.03f, hym, hzf, CR, CG, CB);
    BX(0, 0.75f, d->zh0 - 0.02f, w - 0.03f, 0.33f, 0.03f, 35, 35, 40);
    if (d->zws > d->zh0) BX(0, yt - 0.03f, (d->zh0 + d->zws) * 0.5f, w - 0.02f, 0.03f, (d->zws - d->zh0) * 0.5f + 0.01f, CR, CG, CB);
    // traseira
    if (d->bed) {
        float zbm = (zr + d->zl1) * 0.5f, hzb = (d->zl1 - zr) * 0.5f;
        BX(0, 0.80f, zbm, w - 0.04f, 0.03f, hzb, 50, 50, 55);                            // piso da cacamba
        BX(-w, 1.02f, zbm, 0.03f, 0.25f, hzb, CR, CG, CB);                               // laterais
        BX( w, 1.02f, zbm, 0.03f, 0.25f, hzb, CR, CG, CB);
        BX(0, 1.02f, d->zl1 + 0.03f, w - 0.01f, 0.25f, 0.03f, CR, CG, CB);              // parede da frente
        BX(0, 1.0f, zr + 0.03f, w - 0.02f, 0.25f, 0.03f, CR, CG, CB);                   // porta traseira
        float zcs = (d->zl1 + d->zd0) * 0.5f, hzc = (d->zd0 - d->zl1) * 0.5f;
        BX(-w, ym, zcs, 0.03f, hym, hzc, CR, CG, CB);
        BX( w, ym, zcs, 0.03f, hym, hzc, CR, CG, CB);
    } else {
        float zqs = (zr + d->zd0) * 0.5f, hzq = (d->zd0 - zr) * 0.5f;
        BX(-w, ym, zqs, 0.03f, hym, hzq, CR, CG, CB);                                    // lateral traseira
        BX( w, ym, zqs, 0.03f, hym, hzq, CR, CG, CB);
        BX(0, ym, zr + 0.02f, w - 0.01f, hym, 0.03f, CR, CG, CB);                        // painel traseiro
        if (d->zrw > d->zl1) BX(0, yt - 0.03f, (d->zl1 + d->zrw) * 0.5f, w - 0.02f, 0.03f, (d->zrw - d->zl1) * 0.5f + 0.01f, CR, CG, CB);
    }
    // paralamas sobre as rodas
    for (int k = 0; k < 2; k++) {
        float wz = k ? d->wz1 : d->wz0;
        BX(-(w + 0.06f), d->wr * 2.0f + 0.05f, wz, 0.07f, 0.04f, d->wr + 0.1f, CR, CG, CB);
        BX( (w + 0.06f), d->wr * 2.0f + 0.05f, wz, 0.07f, 0.04f, d->wr + 0.1f, CR, CG, CB);
    }
    // interior
    BX(0, 0.54f + so, zdm, w - 0.04f, 0.03f, hzd + 0.25f, 40, 40, 48);
    for (int sd = -1; sd <= 1; sd += 2) {
        BX(sd * w * 0.45f, 0.72f + so, d->zd0 + 0.3f, 0.26f, 0.1f, 0.24f, 30, 30, 35);
        BX(sd * w * 0.45f, 1.0f + so, d->zd0 + 0.08f, 0.26f, 0.3f, 0.05f, 30, 30, 35);
    }
    BX(0, yt - 0.06f, d->zws - 0.12f, w - 0.05f, 0.12f, 0.1f, 45, 45, 50);
    BX(-w * 0.45f, yt + 0.06f, d->zws - 0.5f, 0.14f, 0.14f, 0.02f, 20, 20, 20);
    BX(0, 0.7f + so, zdm, 0.08f, 0.1f, 0.3f, 55, 55, 60);
    // teto e vidros
    BX(0, yr, (d->zrt + d->zft) * 0.5f, w - 0.02f, 0.025f, (d->zft - d->zrt) * 0.5f, CR, CG, CB);
    float xg = w - 0.03f;
    glass(-xg, ybase, d->zws, xg, ybase, d->zws, xg, ytop, d->zft, -xg, ytop, d->zft);
    glass(-xg, ybase, d->zrw, xg, ybase, d->zrw, xg, ytop, d->zrt, -xg, ytop, d->zrt);
    for (int sd = -1; sd <= 1; sd += 2) {
        float x = sd * (w + 0.005f);
        float tb = (yb + 0.02f - ybase) / (ytop - ybase), tt = (yr - 0.035f - ybase) / (ytop - ybase);
        float zf0 = lin(d->zws, d->zft, tb) - 0.04f, zf1 = lin(d->zws, d->zft, tt) - 0.04f;
        float zbk = d->zd0 + 0.07f;
        glass(x, yb + 0.02f, zbk, x, yb + 0.02f, zf0, x, yr - 0.035f, zf1, x, yr - 0.035f, zbk);
        quad(x, ybase, d->zws, x, ybase, d->zws - 0.08f, x, ytop, d->zft - 0.08f, x, ytop, d->zft, CR, CG, CB);       // pilar A
        quad(x, ybase, d->zrw, x, ybase, zbk, x, ytop, zbk, x, ytop, d->zrt, CR, CG, CB);                              // pilares B e C
        BX(sd * (w + 0.015f), yb + 0.01f, zdm, 0.012f, 0.012f, hzd, 20, 20, 22);                                      // friso da porta
    }
}

static void busBody(void) {
    int pr = CR * 4 / 5, pg = CG * 4 / 5, pb = CB * 4 / 5;
    BX(0, 0.6f, 6, 1.3f, 0.15f, 3.6f, 50, 50, 55);
    for (int sd = -1; sd <= 1; sd += 2) {
        BX(sd * 1.4f, 0.95f, 5.55f, 0.03f, 0.2f, 3.1f, CR, CG, CB);
        BX(sd * 1.4f, 1.25f, 5.55f, 0.03f, 0.1f, 3.1f, CR, CG, CB);
    }
    BX(0, 2.4f, 6, 1.45f, 0.04f, 3.65f, CR, CG, CB);
    BX(0, 1.45f, 2.45f, 1.4f, 0.95f, 0.03f, CR, CG, CB);
    glass(-1.3f, 1.3f, 2.42f, 1.3f, 1.3f, 2.42f, 1.3f, 2.3f, 2.42f, -1.3f, 2.3f, 2.42f);
    for (int k = 0; k < 8; k++) {
        float z = 2.55f + k * 0.95f;
        BX(-1.41f, 1.8f, z, 0.025f, 0.62f, 0.04f, pr, pg, pb);
        BX( 1.41f, 1.8f, z, 0.025f, 0.62f, 0.04f, pr, pg, pb);
        if (k < 7) {
            glass(-1.405f, 1.35f, z + 0.05f, -1.405f, 1.35f, z + 0.9f, -1.405f, 2.3f, z + 0.9f, -1.405f, 2.3f, z + 0.05f);
            glass( 1.405f, 1.35f, z + 0.05f,  1.405f, 1.35f, z + 0.9f,  1.405f, 2.3f, z + 0.9f,  1.405f, 2.3f, z + 0.05f);
        }
    }
    BX(0, 0.78f, 6, 1.3f, 0.03f, 3.0f, 40, 40, 48);
    for (int r = 0; r < 5; r++) {
        float z = 3.0f + r * 1.0f;
        BX(-0.75f, 1.1f, z, 0.3f, 0.12f, 0.25f, 40, 40, 70);
        BX( 0.75f, 1.1f, z, 0.3f, 0.12f, 0.25f, 40, 40, 70);
        BX(-0.75f, 1.5f, z - 0.2f, 0.3f, 0.3f, 0.04f, 40, 40, 70);
        BX( 0.75f, 1.5f, z - 0.2f, 0.3f, 0.3f, 0.04f, 40, 40, 70);
    }
    // frente: parede do motor, paralamas, frisos, painel frontal e para-brisa
    BX(0, 1.0f, 8.65f, 1.38f, 0.55f, 0.03f, 35, 35, 40);
    BX(-1.38f, 0.72f, 9.15f, 0.03f, 0.23f, 0.5f, CR, CG, CB);
    BX( 1.38f, 0.72f, 9.15f, 0.03f, 0.23f, 0.5f, CR, CG, CB);
    BX(-1.14f, 0.97f, 9.15f, 0.24f, 0.03f, 0.5f, CR, CG, CB);
    BX( 1.14f, 0.97f, 9.15f, 0.24f, 0.03f, 0.5f, CR, CG, CB);
    BX(0, 0.9f, 9.62f, 1.38f, 0.45f, 0.03f, CR, CG, CB);
    BX(0, 0.82f, 9.655f, 0.7f, 0.12f, 0.012f, 20, 20, 24);
    glass(-1.35f, 1.4f, 9.55f, 1.35f, 1.4f, 9.55f, 1.35f, 2.35f, 9.42f, -1.35f, 2.35f, 9.42f);
    BX(0, 1.3f, 9.3f, 1.35f, 0.12f, 0.1f, 45, 45, 50);
    BX(-1.0f, 1.2f, 8.9f, 0.14f, 0.14f, 0.02f, 20, 20, 20);
}

static void truckBody(void) {
    int pr = CR * 4 / 5, pg = CG * 4 / 5, pb = CB * 4 / 5;
    BX(0, 0.7f, 6, 1.0f, 0.15f, 4.2f, 50, 50, 55);
    // cabine
    BX(-1.1f, 0.95f, 8.2f, 0.03f, 0.1f, 0.52f, CR, CG, CB);
    BX( 1.1f, 0.95f, 8.2f, 0.03f, 0.1f, 0.52f, CR, CG, CB);
    BX(0, 0.95f, 8.2f, 1.05f, 0.05f, 0.65f, 40, 40, 48);
    BX(0, 1.6f, 7.58f, 1.05f, 0.65f, 0.03f, CR, CG, CB);
    BX(0, 2.3f, 8.2f, 1.1f, 0.04f, 0.65f, CR, CG, CB);
    BX(-1.07f, 1.85f, 8.78f, 0.04f, 0.45f, 0.04f, pr, pg, pb);
    BX( 1.07f, 1.85f, 8.78f, 0.04f, 0.45f, 0.04f, pr, pg, pb);
    BX(-1.1f, 1.2f, 7.68f, 0.03f, 0.25f, 0.1f, CR, CG, CB);
    BX( 1.1f, 1.2f, 7.68f, 0.03f, 0.25f, 0.1f, CR, CG, CB);
    glass(-1.03f, 1.45f, 8.85f, 1.03f, 1.45f, 8.85f, 1.03f, 2.25f, 8.78f, -1.03f, 2.25f, 8.78f);
    for (int sd = -1; sd <= 1; sd += 2) {
        float x = sd * 1.085f;
        glass(x, 2.02f, 7.72f, x, 2.02f, 8.75f, x, 2.25f, 8.75f, x, 2.25f, 7.72f);
    }
    BX(0, 1.15f, 8.9f, 1.04f, 0.4f, 0.03f, CR, CG, CB);
    BX(-0.4f, 1.3f, 8.2f, 0.3f, 0.12f, 0.25f, 30, 30, 35);
    BX( 0.4f, 1.3f, 8.2f, 0.3f, 0.12f, 0.25f, 30, 30, 35);
    BX(0, 1.5f, 8.8f, 1.0f, 0.14f, 0.08f, 45, 45, 50);
    // compartimento do motor
    BX(-1.0f, 1.2f, 9.6f, 0.03f, 0.3f, 0.55f, CR, CG, CB);
    BX( 1.0f, 1.2f, 9.6f, 0.03f, 0.3f, 0.55f, CR, CG, CB);
    BX(0, 0.9f, 9.6f, 0.97f, 0.03f, 0.55f, 45, 45, 50);
    BX(0, 1.15f, 10.2f, 1.0f, 0.4f, 0.03f, CR, CG, CB);
    BX(0, 1.1f, 10.23f, 0.55f, 0.15f, 0.012f, 20, 20, 24);
    // carroceria de carga
    BX(-1.18f, 1.6f, 4.9f, 0.04f, 0.9f, 2.9f, 200, 200, 210);
    BX( 1.18f, 1.6f, 4.9f, 0.04f, 0.9f, 2.9f, 200, 200, 210);
    BX(0, 2.5f, 4.9f, 1.2f, 0.04f, 2.9f, 200, 200, 210);
    BX(0, 1.6f, 7.8f, 1.2f, 0.9f, 0.04f, 200, 200, 210);
}

static void busBody2(void) {
    int pr = CR * 4 / 5, pg = CG * 4 / 5, pb = CB * 4 / 5;
    BX(0, 0.6f, 6.9f, 1.3f, 0.15f, 2.7f, 50, 50, 55);                 // quadro (frente)
    BX(-1.1f, 0.6f, 3.4f, 0.2f, 0.15f, 0.8f, 50, 50, 55);             // longarinas do fundo
    BX( 1.1f, 0.6f, 3.4f, 0.2f, 0.15f, 0.8f, 50, 50, 55);
    BX(0, 0.37f, 3.4f, 0.9f, 0.03f, 0.8f, 40, 40, 45);                // fundo do vao do motor
    BX(0, 0.78f, 6.9f, 1.3f, 0.03f, 2.7f, 40, 40, 48);                // piso interno
    BX(-1.1f, 0.78f, 3.4f, 0.2f, 0.03f, 0.8f, 40, 40, 48);
    BX( 1.1f, 0.78f, 3.4f, 0.2f, 0.03f, 0.8f, 40, 40, 48);
    for (int sd = -1; sd <= 1; sd += 2) {
        BX(sd * 1.4f, 0.95f, 5.55f, 0.03f, 0.2f, 3.1f, CR, CG, CB);
        BX(sd * 1.4f, 1.25f, 5.55f, 0.03f, 0.1f, 3.1f, CR, CG, CB);
        BX(sd * 1.4f, 0.82f, 9.1f, 0.03f, 0.33f, 0.5f, CR, CG, CB);
    }
    BX(0, 2.4f, 6, 1.45f, 0.04f, 3.65f, CR, CG, CB);                  // teto
    BX(0, 1.45f, 2.45f, 1.4f, 0.95f, 0.03f, CR, CG, CB);              // traseira
    glass(-1.3f, 1.3f, 2.42f, 1.3f, 1.3f, 2.42f, 1.3f, 2.3f, 2.42f, -1.3f, 2.3f, 2.42f);
    for (int k = 0; k < 8; k++) {
        float z = 2.55f + k * 0.95f;
        BX(-1.41f, 1.8f, z, 0.025f, 0.62f, 0.04f, pr, pg, pb);
        BX( 1.41f, 1.8f, z, 0.025f, 0.62f, 0.04f, pr, pg, pb);
        if (k < 7) {
            glass(-1.405f, 1.35f, z + 0.05f, -1.405f, 1.35f, z + 0.9f, -1.405f, 2.3f, z + 0.9f, -1.405f, 2.3f, z + 0.05f);
            glass( 1.405f, 1.35f, z + 0.05f,  1.405f, 1.35f, z + 0.9f,  1.405f, 2.3f, z + 0.9f,  1.405f, 2.3f, z + 0.05f);
        }
    }
    for (int r = 0; r < 4; r++) {                                      // bancos
        float z = 4.8f + r * 0.95f;
        BX(-0.75f, 1.1f, z, 0.3f, 0.12f, 0.25f, 40, 40, 70);
        BX( 0.75f, 1.1f, z, 0.3f, 0.12f, 0.25f, 40, 40, 70);
        BX(-0.75f, 1.5f, z - 0.2f, 0.3f, 0.3f, 0.04f, 40, 40, 70);
        BX( 0.75f, 1.5f, z - 0.2f, 0.3f, 0.3f, 0.04f, 40, 40, 70);
    }
    BX(-0.8f, 1.1f, 8.9f, 0.3f, 0.12f, 0.25f, 30, 30, 35);             // banco do motorista
    BX(-0.8f, 1.5f, 8.7f, 0.3f, 0.3f, 0.04f, 30, 30, 35);
    BX(0, 0.9f, 9.62f, 1.38f, 0.45f, 0.03f, CR, CG, CB);              // frente
    BX(0, 0.82f, 9.655f, 0.7f, 0.12f, 0.012f, 20, 20, 24);
    glass(-1.35f, 1.4f, 9.55f, 1.35f, 1.4f, 9.55f, 1.35f, 2.35f, 9.42f, -1.35f, 2.35f, 9.42f);
    BX(0, 1.3f, 9.3f, 1.35f, 0.12f, 0.1f, 45, 45, 50);
    BX(-0.9f, 1.2f, 9.0f, 0.14f, 0.14f, 0.02f, 20, 20, 20);
}

static void drawBody(void) {
    switch (vtype) {
    case V_CAR:    sedanBody(&SDN[0]); break;
    case V_FUSCA:  sedanBody(&SDN[1]); break;
    case V_PICKUP: sedanBody(&SDN[2]); break;
    case V_BUS:    busBody2(); break;
    case V_TRUCK:  truckBody(); break;
    default:       drawBodyOld(); break;
    }
}

static void drawShadow(void) {
    if (NP == 0) return;
    quad(VX0 + 0.25f, 0.045f, VZ0 + 0.1f, VX1 - 0.25f, 0.045f, VZ0 + 0.1f,
         VX1 - 0.25f, 0.045f, VZ1 - 0.1f, VX0 + 0.25f, 0.045f, VZ1 - 0.1f, 40, 40, 48);
}

static void drawVehicleAt(float lift) {
    if (NP == 0) return;
    yoff = lift; // o elevador sobe o carro inteiro
    outl = 1;    // contorno escuro em cada face: visual mais nitido
    drawBody();
    for (int i = 0; i < NP; i++) drawPart(i);
    outl = 0;
    yoff = 0;
}
static void drawVehicle(void) { drawVehicleAt(0.0f); }

// ================= Maos e ferramentas =================
static void drawHands(float bob, float ext, int tool) {
    float u = bob, d = ext;
    BC(0.34f, -0.50f + u, 0.55f + d, 0.09f, 0.09f, 0.22f, 60, 90, 200);
    BC(0.32f, -0.42f + u, 0.72f + d, 0.065f, 0.065f, 0.15f, 224, 172, 140);
    BC(0.30f, -0.36f + u, 0.95f + d, 0.07f, 0.05f, 0.09f, 224, 172, 140);
    if (tool < 0) {
    } else if (tool == 0) {        // chave Philips
        BC(0.30f, -0.31f + u, 1.02f + d, 0.03f, 0.03f, 0.12f, 220, 50, 40);
        BC(0.30f, -0.31f + u, 1.24f + d, 0.01f, 0.01f, 0.12f, 180, 180, 190);
        BC(0.30f, -0.31f + u, 1.37f + d, 0.012f, 0.012f, 0.012f, 90, 90, 100);
    } else if (tool == 1) { // chave de roda (cruz)
        BC(0.30f, -0.30f + u, 1.05f + d, 0.015f, 0.015f, 0.3f, 170, 170, 185);
        BC(0.30f, -0.29f + u, 1.37f + d, 0.04f, 0.04f, 0.03f, 120, 120, 130);
        BC(0.30f, -0.29f + u, 1.25f + d, 0.12f, 0.015f, 0.015f, 170, 170, 185);
    } else if (tool == 3) { // chave de boca
        BC(0.30f, -0.30f + u, 1.05f + d, 0.02f, 0.012f, 0.25f, 190, 190, 200);
        BC(0.30f, -0.30f + u, 1.33f + d, 0.05f, 0.012f, 0.04f, 190, 190, 200);
        BC(0.30f, -0.30f + u, 1.37f + d, 0.02f, 0.014f, 0.02f, 40, 40, 45);
    } else {                // catraca
        BC(0.30f, -0.30f + u, 1.05f + d, 0.02f, 0.015f, 0.22f, 200, 200, 210);
        BC(0.30f, -0.30f + u, 1.30f + d, 0.045f, 0.03f, 0.045f, 160, 160, 170);
        BC(0.30f, -0.30f + u, 1.37f + d, 0.015f, 0.015f, 0.05f, 120, 120, 130);
    }
    BC(-0.34f, -0.50f + u, 0.55f + d, 0.09f, 0.09f, 0.22f, 60, 90, 200);
    BC(-0.32f, -0.42f + u, 0.72f + d, 0.065f, 0.065f, 0.15f, 224, 172, 140);
    BC(-0.30f, -0.36f + u, 0.95f + d, 0.07f, 0.05f, 0.09f, 224, 172, 140);
    BC(-0.30f, -0.28f + u, 1.10f + d, 0.04f, 0.03f, 0.015f, 190, 190, 200);
    BC(-0.30f, -0.28f + u, 1.22f + d, 0.012f, 0.015f, 0.1f, 230, 190, 60);
}

// ================= Radio da oficina (da para mirar e usar) =================
static const float RDX = -6.9f, RDY = 0.95f, RDZ = 3.0f;

static void drawRadio(unsigned frame) {
    BX(RDX, 0.35f, RDZ, 0.5f, 0.35f, 0.6f, 120, 85, 50);                 // caixote
    BX(RDX, 0.37f, RDZ, 0.52f, 0.02f, 0.62f, 90, 62, 35);
    BX(RDX, RDY, RDZ, 0.16f, 0.2f, 0.45f, 40, 40, 50);                   // corpo
    BX(RDX, RDY + 0.24f, RDZ, 0.03f, 0.03f, 0.3f, 170, 170, 180);        // alca
    BX(RDX - 0.05f, RDY + 0.5f, RDZ + 0.38f, 0.01f, 0.3f, 0.01f, 200, 200, 210); // antena
    BX(RDX + 0.17f, RDY - 0.02f, RDZ - 0.24f, 0.02f, 0.11f, 0.11f, 20, 20, 24);  // alto-falantes
    BX(RDX + 0.17f, RDY - 0.02f, RDZ + 0.24f, 0.02f, 0.11f, 0.11f, 20, 20, 24);
    int on = radio_state();
    BX(RDX + 0.17f, RDY + 0.1f, RDZ, 0.02f, 0.04f, 0.1f, on ? 60 : 30, on ? 230 : 60, on ? 100 : 40); // visor
    if (on)
        for (int k = 0; k < 4; k++) { // barrinhas de som
            float h = 0.02f + 0.03f * (float)((frame / 5 + k * 3) % 4);
            BX(RDX + 0.17f, RDY - 0.1f + h, RDZ - 0.09f + k * 0.06f, 0.015f, h, 0.02f, 255, 200, 60);
        }
}

static int aimRadio(void) {
    float s, u, d;
    tr(RDX, RDY, RDZ, &s, &u, &d);
    if (d < 0.3f || d > 6.0f) return 0;
    float sx = s / d * FOC, sy = u / d * FOC;
    float r = 0.5f / d * FOC;
    return sqrtf(sx * sx + sy * sy) - r < 30.0f;
}

// ================= Elevador da oficina =================
static const float LCX = -2.9f, LCY = 1.1f, LCZ = 1.2f;

static void drawLift(float ly) {
    float zc = (VZ0 + VZ1) * 0.5f, hl = (VZ1 - VZ0) * 0.5f - 0.2f;
    BX(-2.6f, 1.7f, zc, 0.12f, 1.7f, 0.2f, 220, 180, 30);          // colunas
    BX( 2.6f, 1.7f, zc, 0.12f, 1.7f, 0.2f, 220, 180, 30);
    BX(-1.6f, ly + 0.28f, zc, 1.0f, 0.05f, 0.1f, 120, 120, 130);   // bracos
    BX( 1.6f, ly + 0.28f, zc, 1.0f, 0.05f, 0.1f, 120, 120, 130);
    BX(-0.6f, ly + 0.28f, zc, 0.1f, 0.05f, hl, 90, 90, 100);       // trilhos sob o carro
    BX( 0.6f, ly + 0.28f, zc, 0.1f, 0.05f, hl, 90, 90, 100);
    BX(LCX, 0.55f, LCZ, 0.1f, 0.55f, 0.1f, 60, 60, 70);            // painel de controle
    BX(LCX, 1.15f, LCZ, 0.14f, 0.2f, 0.12f, 200, 200, 210);
    BX(LCX + 0.15f, 1.2f, LCZ, 0.02f, 0.05f, 0.05f, liftTarget > 0.5f ? 60 : 230, liftTarget > 0.5f ? 230 : 60, 60);
}

static int aimLift(void) {
    float s, u, d;
    tr(LCX, LCY, LCZ, &s, &u, &d);
    if (d < 0.3f || d > 6.0f) return 0;
    float sx = s / d * FOC, sy = u / d * FOC;
    float r = 0.35f / d * FOC;
    return sqrtf(sx * sx + sy * sy) - r < 30.0f;
}

// ================= Mesa de ferramentas =================
static const float TBX = 3.0f, TBZ = 0.2f;

static void toolModel(int t, float x, float y, float z) {
    switch (t) {
    case 0:
        BX(x, y, z - 0.1f, 0.03f, 0.03f, 0.1f, 220, 50, 40);
        BX(x, y, z + 0.1f, 0.01f, 0.01f, 0.1f, 180, 180, 190);
        break;
    case 1:
        BX(x, y, z, 0.012f, 0.012f, 0.24f, 170, 170, 185);
        BX(x, y, z + 0.1f, 0.11f, 0.012f, 0.012f, 170, 170, 185);
        BX(x, y, z + 0.24f, 0.03f, 0.03f, 0.03f, 120, 120, 130);
        break;
    case 2:
        BX(x, y, z - 0.04f, 0.015f, 0.012f, 0.19f, 200, 200, 210);
        BX(x, y, z + 0.17f, 0.035f, 0.025f, 0.035f, 160, 160, 170);
        break;
    default:
        BX(x, y, z, 0.012f, 0.01f, 0.22f, 190, 190, 200);
        BX(x, y, z + 0.22f, 0.04f, 0.01f, 0.035f, 190, 190, 200);
        BX(x, y, z + 0.25f, 0.015f, 0.012f, 0.015f, 40, 40, 45);
        break;
    }
}

static void drawTable(int hand) {
    BX(TBX, 0.86f, TBZ, 0.8f, 0.03f, 0.4f, 150, 110, 60);
    for (int k = 0; k < 4; k++)
        BX(TBX + ((k & 1) ? 0.72f : -0.72f), 0.42f, TBZ + ((k & 2) ? 0.32f : -0.32f), 0.04f, 0.42f, 0.04f, 110, 80, 40);
    for (int i = 0; i < 4; i++) {
        float x = TBX - 0.54f + i * 0.36f;
        BX(x, 0.895f, TBZ, 0.1f, 0.004f, 0.3f, 60, 60, 70);      // lugar de cada chave
        if (hand != i) toolModel(i, x, 0.915f, TBZ - 0.05f);
    }
}

static int aimTool(void) {
    int best = -1;
    float bs = 30.0f;
    for (int i = 0; i < 4; i++) {
        float s, u, d;
        tr(TBX - 0.54f + i * 0.36f, 0.95f, TBZ, &s, &u, &d);
        if (d < 0.3f || d > 5.0f) continue;
        float sx = s / d * FOC, sy = u / d * FOC;
        float sc = sqrtf(sx * sx + sy * sy) - 0.18f / d * FOC;
        if (sc < bs) { bs = sc; best = i; }
    }
    return best;
}

// ================= Mira =================
static int aim(void) {
    int best = -1;
    float bs = 40.0f;
    for (int i = 0; i < NP; i++) {
        if (hidden(i)) continue;
        if (needsLift(P[i].kind) && liftY < 0.6f) continue; // embaixo do carro: so com o elevador subido
        float cx, cy, cz, hx, hy, hz, s, u, d;
        partBox(i, &cx, &cy, &cz, &hx, &hy, &hz);
        yoff = liftY;
        tr(cx, cy, cz, &s, &u, &d);
        yoff = 0;
        if (d < 0.3f || d > 5.5f) continue;
        float sx = s / d * FOC, sy = u / d * FOC;
        float r = fmaxf(hx, fmaxf(hy, hz)) / d * FOC;
        float dist = sqrtf(sx * sx + sy * sy);
        float sc = dist - 0.35f * r - (P[i].cover >= 0 ? 30.0f : 0.0f); // pecas dentro do capo tem prioridade
        if (dist < r + 20.0f && sc < bs) { bs = sc; best = i; }
    }
    return best;
}

// ================= Trabalhos (clientes) =================
typedef struct {
    char name[32];
    const char *who;
    int type, r, g, b, nb, pay, done;
    const char *l1, *l2;
    int shirt[3];
    int skin;
} Job;
#define NJ 7
static Job J[NJ] = {
    {"HATCH VERDE", "DONA MARTA", V_CAR, 60, 170, 90, 2, 400, 0, "BATI MEU CARRO ONTEM E ESTRAGOU FEIO.", "CONSEGUE ARRUMAR?", {200, 80, 120}, 0},
    {"FUSCA AZUL CLARO", "SEU ZE", V_FUSCA, 110, 160, 220, 3, 600, 0, "ESSE FUSCA ERA DO MEU AVO.", "PRECISA FICAR COMO NOVO!", {70, 140, 90}, 1},
    {"MOTO VERMELHA", "BRUNO", V_MOTO, 200, 50, 45, 2, 500, 0, "CAI DE MOTO E ELA ENTORTOU TODA.", "TEM CONSERTO?", {40, 40, 50}, 2},
    {"CAMINHONETE BRANCA", "SR. CARLOS", V_PICKUP, 230, 230, 235, 4, 900, 0, "A CAMINHONETE TA FAZENDO BARULHO.", "DA PRA DAR UMA OLHADA?", {180, 120, 60}, 1},
    {"SEDAN PRATA", "LUCIA", V_CAR, 170, 170, 185, 3, 650, 0, "MEU SEDAN NAO QUER PEGAR DE MANHA.", "SERA QUE E A BATERIA?", {100, 90, 200}, 0},
    {"ONIBUS ESCOLAR", "DIRETOR PAULO", V_BUS, 240, 190, 40, 5, 1400, 0, "O ONIBUS DA ESCOLA QUEBROU.", "PRECISO DELE NA SEGUNDA!", {60, 60, 70}, 2},
    {"CAMINHAO AZUL", "TIAO", V_TRUCK, 60, 90, 200, 5, 1500, 0, "MEU CAMINHAO PAROU NA ESTRADA.", "CONSEGUE ARRUMAR HOJE?", {210, 160, 40}, 1},
};
static const int SKIN[3][3] = {{245, 205, 170}, {200, 150, 110}, {130, 90, 65}};

static void startjob(int i) {
    buildVehicle(J[i].type);
    CR = J[i].r; CG = J[i].g; CB = J[i].b;
    resetParts();
    int c = 0, want = J[i].nb < NP ? J[i].nb : NP;
    while (c < want) { int k = rand() % NP; if (P[k].st == 0) { P[k].st = 1; P[k].b0 = 1; c++; } }
    if (want >= 3) { // garante ao menos um defeito embaixo do carro (precisa do elevador)
        int has = 0;
        for (int k = 0; k < NP; k++) if (P[k].b0 && (P[k].kind == K_SUSP || P[k].kind == K_EXH)) has = 1;
        if (!has) {
            int u = -1, j = -1;
            for (int k = 0; k < NP; k++) {
                if (u < 0 && (P[k].kind == K_SUSP || P[k].kind == K_EXH)) u = k;
                if (P[k].b0) j = k;
            }
            if (u >= 0 && j >= 0) { P[j].st = 0; P[j].b0 = 0; P[u].st = 1; P[u].b0 = 1; }
        }
    }
}

static void showVehicle(int type, int r, int g, int b) {
    buildVehicle(type);
    CR = r; CG = g; CB = b;
    resetParts();
}

// ================= Garagem, carros usados e entrega =================
typedef struct { int used, type, r, g, b, value, np; Part parts[MAXP]; } Owned;
static Owned G[3];
static int own = -1; // carro da garagem que esta na bancada
typedef struct { int type, r, g, b, value, price, defects; char brk[MAXP]; } Offer;
#define NOFF 6
static Offer D[NOFF];
static const int VVAL[NV] = {2500, 2800, 4000, 7000, 8000, 1200};
static int lastPrev = -1;

static Part SVP[MAXP];
static int SVN = 0, SVT = 0, SVC[3], pushed = 0;
static float SVB[4];

static void pushVeh(void) {
    if (pushed) return;
    memcpy(SVP, P, sizeof(P));
    SVN = NP; SVT = vtype;
    SVB[0] = VX0; SVB[1] = VX1; SVB[2] = VZ0; SVB[3] = VZ1;
    SVC[0] = CR; SVC[1] = CG; SVC[2] = CB;
    pushed = 1;
}
static void popVeh(void) {
    if (!pushed) return;
    memcpy(P, SVP, sizeof(P));
    NP = SVN; vtype = SVT;
    VX0 = SVB[0]; VX1 = SVB[1]; VZ0 = SVB[2]; VZ1 = SVB[3];
    CR = SVC[0]; CG = SVC[1]; CB = SVC[2];
    pushed = 0;
}
static void clearVehicle(void) { NP = 0; }

static void saveOwned(void) {
    if (pushed || own < 0 || !G[own].used) return;
    memcpy(G[own].parts, P, sizeof(Part) * NP);
    G[own].np = NP;
}
static void loadOwned(int i) {
    Owned *g = &G[i];
    buildVehicle(g->type);
    CR = g->r; CG = g->g; CB = g->b;
    memcpy(P, g->parts, sizeof(Part) * g->np);
    NP = g->np;
    own = i;
}

static int issuesOf(const Part *a, int n) {
    int is = 0;
    for (int i = 0; i < n; i++) {
        if (a[i].st == 1) is += 1;
        else if (a[i].st == 2) is += 2;
        else if (a[i].tight < a[i].nb) is += 1;
    }
    return is;
}
static int priceFor(int value, int issues) {
    int v = value * (100 - 8 * issues) / 100;
    if (v < value / 8) v = value / 8;
    return v / 10 * 10;
}

static void genOffer(Offer *o) {
    static Part tmp[MAXP];
    int tn = 0;
    o->type = rand() % NV;
    o->r = 50 + rand() % 180; o->g = 50 + rand() % 180; o->b = 50 + rand() % 180;
    buildInto(tmp, &tn, o->type, 0);
    o->defects = 1 + rand() % (tn < 9 ? tn : 9);
    memset(o->brk, 0, sizeof(o->brk));
    int c = 0;
    while (c < o->defects) { int k = rand() % tn; if (!o->brk[k]) { o->brk[k] = 1; c++; } }
    o->value = (VVAL[o->type] * (95 + rand() % 11) / 100) / 10 * 10;
    o->price = (priceFor(o->value, o->defects) * 85 / 100) / 10 * 10;
}
static void dealerRefresh(void) { for (int i = 0; i < NOFF; i++) genOffer(&D[i]); }

static void previewOffer(const Offer *o) {
    buildVehicle(o->type);
    CR = o->r; CG = o->g; CB = o->b;
    resetParts();
    for (int i = 0; i < NP; i++) if (o->brk[i]) P[i].st = 1;
}
static void previewOwned(const Owned *g) {
    buildVehicle(g->type);
    CR = g->r; CG = g->g; CB = g->b;
    memcpy(P, g->parts, sizeof(Part) * g->np);
    NP = g->np;
}

static void deliverCalc(int c, int *nb0, int *okc, int *bad, int *pay) {
    int n0 = 0, ok = 0, bd = 0;
    for (int i = 0; i < NP; i++) {
        int good = (P[i].st == 0 && P[i].tight == P[i].nb && !P[i].open);
        if (P[i].b0) { n0++; if (good) ok++; else if (P[i].st == 2 || P[i].tight < P[i].nb) bd++; }
        else if (!good) bd++;
    }
    int base = n0 > 0 ? J[c].pay * ok / n0 : J[c].pay;
    int p = base - J[c].pay * bd * 15 / 100;
    if (p < 0) p = 0;
    *nb0 = n0; *okc = ok; *bad = bd; *pay = p;
}
// ---------- servicos sorteados ----------
static const char *CN[8] = {"VERDE", "AZUL", "VERMELHO", "AMARELO", "BRANCO", "PRATA", "PRETO", "LARANJA"};
static const int CP[8][3] = {{60, 170, 90}, {60, 90, 200}, {200, 50, 45}, {240, 190, 40}, {230, 230, 235}, {170, 170, 185}, {50, 50, 58}, {230, 130, 40}};
static const char *WHO[12] = {"DONA MARTA", "SEU ZE", "BRUNO", "SR. CARLOS", "LUCIA", "DIRETOR PAULO",
                              "TIAO", "ANA", "JOAO", "DONA ROSA", "MARCOS", "CLARA"};
static const char *LN[NV][4][2] = {
    {{"BATI MEU CARRO ONTEM, ESTA FEIO.", "CONSEGUE ARRUMAR?"}, {"MEU CARRO NAO QUER PEGAR HOJE.", "PODE DAR UMA OLHADA?"},
     {"TEM UM BARULHO ESTRANHO NO CARRO.", "SERA QUE E GRAVE?"}, {"PRECISO DO CARRO PARA TRABALHAR.", "CONSEGUE FAZER RAPIDO?"}},
    {{"ESSE FUSCA ERA DO MEU AVO.", "PRECISA FICAR COMO NOVO!"}, {"MEU FUSCA ESTA SEMPRE FALHANDO.", "SO VOCE PODE SALVAR!"},
     {"QUERO LEVAR O FUSCA A UM ENCONTRO.", "DEIXA ELE IMPECAVEL?"}, {"ELE BALANCA MUITO NA ESTRADA.", "ACHO QUE E A SUSPENSAO."}},
    {{"A CAMINHONETE FAZ UM BARULHAO.", "DA PRA DAR UMA OLHADA?"}, {"CARREGUEI DEMAIS E ELA QUEBROU.", "PODE ARRUMAR PRA MIM?"},
     {"PRECISO BUSCAR MATERIAL AMANHA.", "CONSEGUE DEIXAR PRONTA?"}, {"ESTA SOLTANDO FUMACA PRETA.", "O QUE SERA?"}},
    {{"O ONIBUS DA ESCOLA QUEBROU.", "PRECISO DELE NA SEGUNDA!"}, {"A EXCURSAO E NO FIM DE SEMANA.", "O ONIBUS PRECISA FUNCIONAR!"},
     {"O MOTOR DO ONIBUS ESTA FALHANDO.", "CONSEGUE CONSERTAR?"}, {"TEM 40 PASSAGEIROS ESPERANDO.", "ARRUMA RAPIDO, POR FAVOR!"}},
    {{"MEU CAMINHAO PAROU NA ESTRADA.", "CONSEGUE ARRUMAR HOJE?"}, {"TENHO UMA ENTREGA URGENTE.", "O CAMINHAO TA COM PROBLEMA."},
     {"O ESCAPAMENTO ESTA SOLTANDO FUMACA.", "DA PARA CONSERTAR?"}, {"A SUSPENSAO CEDEU COM A CARGA.", "PRECISO DELE FUNCIONANDO!"}},
    {{"CAI DE MOTO E ELA ENTORTOU.", "TEM CONSERTO?"}, {"MINHA MOTO NAO LIGA DE MANHA.", "VOCE ENTENDE DE MOTO?"},
     {"ELA ESTA FAZENDO UM RUIDO ESTRANHO.", "PODE VERIFICAR?"}, {"QUERO DEIXAR ELA NOVINHA.", "QUANTO TEMPO LEVA?"}},
};
static const int NBMAX[NV] = {7, 7, 8, 10, 10, 5};
static const int PBASE[NV] = {250, 300, 400, 700, 800, 200};

static void genJob(Job *j) {
    int t = rand() % NV, c = rand() % 8, v = rand() % 4;
    j->type = t;
    j->r = CP[c][0]; j->g = CP[c][1]; j->b = CP[c][2];
    sprintf(j->name, "%s %s", VN[t], CN[c]);
    j->nb = 2 + rand() % (NBMAX[t] - 1);
    j->pay = (PBASE[t] + j->nb * (110 + rand() % 90)) / 10 * 10;
    j->who = WHO[rand() % 12];
    j->l1 = LN[t][v][0];
    j->l2 = LN[t][v][1];
    j->shirt[0] = 40 + rand() % 180; j->shirt[1] = 40 + rand() % 180; j->shirt[2] = 40 + rand() % 180;
    j->skin = rand() % 3;
    j->done = 0;
}

// ao entregar um servico, ele e trocado por outro sorteado
static void markDone(int c) { genJob(&J[c]); }

// ================= Interface =================
static int savet = 0, saveok = 0; // aviso de salvamento
static void panel(int x, int y, int w, int h);
static void endframe(void) {
    if (savet > 0) {
        savet--;
        const char *m = saveok ? "JOGO SALVO" : "ERRO AO SALVAR - VEJA O MEMORY CARD";
        int w = (int)strlen(m) * 12;
        panel((W - w) / 2 - 10, 76, w + 20, 28);
        ptext((W - w) / 2, 83, m, 2, saveok ? COL(90, 230, 110) : COL(255, 90, 70));
    }
    audio_update();
    gsKit_queue_exec(gs);
    prims = 0;
    gsKit_sync_flip(gs);
}

static void bg(void) {
    for (int i = 0; i < 8; i++) rect(0, i * 56, W, (i + 1) * 56, COL(16 + i * 3, 18 + i * 3, 36 + i * 5));
}

static void panel(int x, int y, int w, int h) {
    rect(x, y, x + w, y + h, COL(12, 12, 18));
    rect(x + 2, y + 2, x + w - 2, y + h - 2, COL(130, 135, 155));
    rect(x + 4, y + 4, x + w - 4, y + h - 4, COL(48, 52, 70));
}

static int glyph(int x, int y, const char *k) {
    u64 c = COL(90, 90, 100);
    if (!strcmp(k, "X")) c = COL(70, 120, 230);
    else if (!strcmp(k, "O")) c = COL(220, 70, 70);
    else if (!strcmp(k, "Q")) c = COL(220, 100, 180);
    else if (!strcmp(k, "T")) c = COL(60, 190, 110);
    else {
        char lab[16];
        strcpy(lab, !strcmp(k, "ST") ? "START" : !strcmp(k, "SE") ? "SELECT" : !strcmp(k, "LS") ? "ANALOG E" :
                    !strcmp(k, "RS") ? "ANALOG D" : !strcmp(k, "DP") ? "DIRECIONAL" : k);
        int w = (int)strlen(lab) * 6 + 10;
        rect(x, y + 4, x + w, y + 20, COL(12, 12, 18));
        rect(x + 1, y + 5, x + w - 1, y + 19, COL(100, 104, 120));
        text(x + 5, y + 8, lab, 1, WHITE);
        return w;
    }
    rect(x, y, x + 22, y + 22, COL(12, 12, 18));
    rect(x + 1, y + 1, x + 21, y + 21, c);
    if (k[0] == 'X') text(x + 6, y + 4, "X", 2, WHITE);
    else if (k[0] == 'O') text(x + 6, y + 4, "O", 2, WHITE);
    else if (k[0] == 'Q') { rect(x + 6, y + 6, x + 16, y + 16, WHITE); rect(x + 8, y + 8, x + 14, y + 14, c); }
    else { tri2(x + 11, y + 4, x + 4, y + 17, x + 18, y + 17, WHITE); tri2(x + 11, y + 9, x + 8, y + 15, x + 14, y + 15, c); }
    return 22;
}

// "X=COMPRAR|O=VOLTAR" -> barra de dicas no rodape (estilo Minecraft Legacy)
static void hintbar(const char *spec) {
    rect(0, H - 34, W, H, COL(12, 12, 18));
    rect(0, H - 35, W, H - 34, COL(110, 114, 135));
    char tmp[200];
    strncpy(tmp, spec, 199); tmp[199] = 0;
    int x = 10;
    for (char *tok = strtok(tmp, "|"); tok; tok = strtok(NULL, "|")) {
        char *eq = strchr(tok, '=');
        if (!eq) continue;
        *eq = 0;
        x += glyph(x, H - 28, tok) + 4;
        text(x, H - 21, eq + 1, 1, COL(235, 235, 245));
        x += (int)strlen(eq + 1) * 6 + 14;
    }
}

static void person(int x, int y, int sc, const int *skin, const int *shirt, int hairv) {
    u64 sk = COL(skin[0], skin[1], skin[2]);
    u64 hr = hairv == 0 ? COL(90, 55, 25) : hairv == 1 ? COL(30, 30, 35) : COL(200, 170, 80);
    rect(x + 2 * sc, y, x + 8 * sc, y + 2 * sc, hr);
    rect(x + 2 * sc, y + 2 * sc, x + 8 * sc, y + 6 * sc, sk);
    rect(x + 3 * sc, y + 3 * sc, x + 4 * sc, y + 4 * sc, COL(20, 20, 20));
    rect(x + 6 * sc, y + 3 * sc, x + 7 * sc, y + 4 * sc, COL(20, 20, 20));
    rect(x + 4 * sc, y + 5 * sc, x + 6 * sc, y + 5 * sc + sc / 2, COL(150, 50, 50));
    rect(x + 1 * sc, y + 6 * sc, x + 9 * sc, y + 13 * sc, COL(shirt[0], shirt[1], shirt[2]));
    rect(x, y + 7 * sc, x + sc, y + 12 * sc, sk);
    rect(x + 9 * sc, y + 7 * sc, x + 10 * sc, y + 12 * sc, sk);
    rect(x + 2 * sc, y + 13 * sc, x + 8 * sc, y + 19 * sc, COL(50, 60, 110));
    rect(x + 2 * sc, y + 19 * sc, x + 4 * sc, y + 20 * sc, COL(25, 25, 25));
    rect(x + 6 * sc, y + 19 * sc, x + 8 * sc, y + 20 * sc, COL(25, 25, 25));
}

static void orbitCam(float a, float rad, float yawoff, float pit) {
    float cz = (VZ0 + VZ1) * 0.5f;
    if (rad > 8.0f) rad = 8.0f;
    camx = -sinf(a) * rad;
    camz = cz - cosf(a) * rad;
    yaw = a + yawoff;
    pitch = pit;
    setcam();
}

static void scenePreview(unsigned frame) {
    orbitCam(frame * 0.012f, (VZ1 - VZ0) * 0.55f + 3.5f, -0.42f, -0.22f);
    clear3d(COL(25, 28, 45));
    room();
    drawShadow();
    flush(0);
    drawVehicle();
    flush(1);
}

static int titleType = -1;
static void screenTitle(int menu, unsigned frame) {
    int t = (int)((frame / 480) % NV);
    if (t != titleType) { titleType = t; showVehicle(t, VCOL[t][0], VCOL[t][1], VCOL[t][2]); }
    orbitCam(frame * 0.012f, (VZ1 - VZ0) * 0.55f + 3.5f, -0.42f, -0.12f);
    clear3d(COL(25, 28, 45));
    room();
    drawShadow();
    flush(0);
    drawVehicle();
    flush(1);
    // metade esquerda: menu
    panel(14, 14, 290, H - 28);
    ptext(34, 40, "OFICINA", 5, COL(255, 230, 0));
    ptext(34, 84, "PS2", 5, WHITE);
    rect(34, 128, 284, 132, COL(230, 180, 30));
    static const char *it[6] = {"SERVICOS", "CARROS USADOS", "MINHA GARAGEM", "LOJA DE PECAS", "TUTORIAL", "CONTROLE"};
    for (int i = 0; i < 6; i++) {
        int y = 138 + i * 33;
        if (i == menu) { rect(26, y - 6, 292, y + 22, COL(70, 90, 160)); ptext(34, y, ">", 2, COL(255, 230, 0)); }
        ptext(60, y, it[i], 2, i == menu ? COL(255, 230, 0) : WHITE);
    }
    ptext(34, 336, VN[t], 2, COL(180, 200, 255));
    ptext(34, 360, "CONSERTE OS VEICULOS DA CIDADE", 1, COL(200, 200, 215));
    hintbar("DP=ESCOLHER|X=CONFIRMAR|R3=RADIO|L3=MUSICA");
    endframe();
}

static void screenTuto(int page) {
    static const char *T[6] = {"ANDAR E OLHAR", "ABRIR SEM REMOVER", "AS CHAVES", "PARAFUSOS", "PECAS E LOJA", "RADIO E OFICINA"};
    static const char *L[6][4] = {
        {"ANALOGICO ESQUERDO: ANDAR", "ANALOGICO DIREITO: OLHAR", "MIRE NA PECA PARA SELECIONAR", "O CONTORNO AMARELO MOSTRA A PECA"},
        {"BOLINHA ABRE E FECHA CAPO E PORTAS.", "MOTOR E BATERIA: ABRA O CAPO.", "AMORTECEDOR E ESCAPAMENTO: SUBA", "O CARRO NO PAINEL DO ELEVADOR."},
        {"PEGUE A CHAVE NA MESA (BOLINHA).", "PHILIPS: CAPO, PORTAS, FAROIS, ETC", "RODA: RODAS  CATRACA: MOTOR, CAMBIO", "BOCA: SUSPENSAO, FREIOS, TANQUE"},
        {"X AFROUXA UM PARAFUSO.", "TUDO SOLTO? X TIRA A PECA.", "PARA APERTAR: SEGURE QUADRADO", "E GIRE O ANALOGICO DIREITO."},
        {"SELECT ABRE A LOJA DE PECAS.", "COMPRE A PECA DO SEU VEICULO.", "COM A PECA NO ESTOQUE, MIRE NO", "ESPACO VAZIO E APERTE BOLINHA."},
        {"MIRE NO RADIO E APERTE BOLINHA.", "R3 E L3 TAMBEM FUNCIONAM.", "START: PAUSA, ENTREGAR O CARRO,", "GARAGEM E CARROS USADOS."}};
    bg();
    panel(30, 20, W - 60, 70);
    char buf[40];
    sprintf(buf, "TUTORIAL %d/6", page + 1);
    ptext(54, 34, buf, 2, COL(180, 200, 255));
    ptext(54, 56, T[page], 3, COL(255, 230, 0));
    panel(30, 104, W - 60, 270);
    for (int i = 0; i < 4; i++) ptext(56, 130 + i * 52, L[page][i], 2, WHITE);
    hintbar("DP=PAGINA|X=PROXIMA|O=VOLTAR");
    endframe();
}

static void screenListOld(int lsel, int cur, int msgt, int money, int level) {
    char buf[80];
    bg();
    panel(10, 8, W - 20, 62);
    ptext(30, 20, "LISTA DE CARROS", 3, COL(255, 230, 0));
    sprintf(buf, "$ %d   OFICINA NIVEL %d", money, level);
    ptext(30, 48, buf, 2, COL(120, 220, 120));
    if (msgt > 0) ptext(330, 52, "CARRO PRONTO! PAGO!", 2, WHITE);
    int top = lsel - 2;
    if (top < 0) top = 0;
    if (top > NJ - 5) top = NJ - 5;
    for (int r = 0; r < 5; r++) {
        int i = top + r, y = 82 + r * 66;
        panel(10, y, W - 20, 60);
        if (i == lsel) rect(14, y + 4, W - 14, y + 56, COL(70, 90, 160));
        rect(24, y + 10, 70, y + 50, COL(J[i].r, J[i].g, J[i].b));
        rect(24, y + 10, 70, y + 13, COL(255, 255, 255));
        ptext(84, y + 10, J[i].name, 2, J[i].done ? COL(130, 130, 130) : WHITE);
        sprintf(buf, "%s   %s   DEFEITOS: %d", VN[J[i].type], J[i].who, J[i].nb);
        ptext(84, y + 34, buf, 1, COL(200, 210, 240));
        sprintf(buf, "$%d", J[i].pay);
        ptext(520, y + 14, buf, 3, COL(255, 230, 0));
        if (J[i].done) ptext(520, y + 40, "FEITO", 2, COL(80, 230, 100));
    }
    hintbar(cur >= 0 ? "DP=ESCOLHER|X=FALAR COM O CLIENTE|SE=LOJA|O=VOLTAR AO CARRO" : "DP=ESCOLHER|X=FALAR COM O CLIENTE|SE=LOJA|O=VOLTAR");
    endframe();
}

static void screenTalk(int job, int talkT, unsigned frame) {
    Job *j = &J[job];
    orbitCam(0.55f + sinf(frame * 0.01f) * 0.15f, (VZ1 - VZ0) * 0.55f + 3.5f, 0.0f, -0.28f);
    clear3d(COL(25, 28, 45));
    room();
    drawShadow();
    flush(0);
    drawVehicle();
    flush(1);
    // nome do cliente e balao de fala
    panel(10, 8, 300, 44);
    ptext(26, 22, j->who, 2, COL(255, 230, 0));
    person(30, 262, 7, SKIN[j->skin], j->shirt, job % 3);
    // balao
    rect(168, 262, 628, 400, COL(20, 20, 25));
    rect(170, 264, 626, 398, COL(250, 250, 250));
    tri2(172, 320, 148, 336, 172, 346, COL(20, 20, 25));
    tri2(174, 324, 154, 336, 174, 342, COL(250, 250, 250));
    int n = talkT / 2;
    int len1 = (int)strlen(j->l1), len2 = (int)strlen(j->l2);
    char b1[64], b2[64];
    int c1 = n < len1 ? n : len1;
    int c2 = n - len1; if (c2 < 0) c2 = 0; if (c2 > len2) c2 = len2;
    strncpy(b1, j->l1, c1); b1[c1] = 0;
    strncpy(b2, j->l2, c2); b2[c2] = 0;
    text(186, 286, b1, 2, COL(30, 30, 40));
    text(186, 318, b2, 2, COL(30, 30, 40));
    char buf[64];
    sprintf(buf, "PAGA $%d   DEFEITOS: %d", j->pay, j->nb);
    text(186, 366, buf, 2, COL(60, 110, 60));
    hintbar(n >= len1 + len2 ? "X=ACEITAR O SERVICO|O=RECUSAR" : "X=PULAR TEXTO|O=RECUSAR");
    endframe();
}

static void screenShop(int tab, int shsel, int money, int level) {
    char buf[80];
    static const u64 KC[NK] = {0, 0, 0, 0, 0, 0, 0};
    (void)KC;
    bg();
    panel(10, 6, W - 20, 44);
    ptext(24, 16, "LOJA DE PECAS", 3, COL(255, 230, 0));
    sprintf(buf, "$ %d", money);
    ptext(430, 18, buf, 3, COL(120, 220, 120));
    for (int i = 0; i < NV; i++) {
        int x = 10 + i * 104;
        panel(x, 54, 100, 26);
        if (i == tab) rect(x + 4, 58, x + 96, 76, COL(70, 90, 160));
        text(x + 8, 62, VN[i], 1, i == tab ? COL(255, 230, 0) : WHITE);
    }
    panel(10, 84, W - 20, H - 84 - 40);
    int top = shsel - 5;
    if (top > SN - 11) top = SN - 11;
    if (top < 0) top = 0;
    for (int i = top; i < SN && i < top + 11; i++) {
        int y = 94 + (i - top) * 26;
        if (i == shsel) rect(16, y - 3, W - 16, y + 21, COL(70, 90, 160));
        int k = SP[i].kind;
        u64 ic = k == K_WHEEL ? COL(40, 40, 45) : k == K_ENGINE ? COL(140, 140, 150) : k == K_BATT ? COL(30, 30, 35) :
                 k == K_BUMPER ? COL(120, 120, 130) : COL(VCOL[tab][0], VCOL[tab][1], VCOL[tab][2]);
        rect(24, y, 44, y + 18, COL(12, 12, 18));
        rect(26, y + 2, 42, y + 16, ic);
        ptext(54, y + 2, SP[i].name, 2, WHITE);
        sprintf(buf, "$%d", SP[i].price * (10 - level) / 10);
        ptext(380, y + 2, buf, 2, COL(255, 230, 0));
        sprintf(buf, "TEM: %d", inv[tab][i]);
        ptext(500, y + 2, buf, 2, COL(180, 200, 255));
    }
    hintbar("DP=ESCOLHER|X=COMPRAR|L1=VEICULO|R1=VEICULO|O=VOLTAR");
    endframe();
}

static void screenTest(unsigned pr, int lx, int ly, int rx, int ry, int xs) {
    char buf[64];
    bg();
    panel(10, 8, W - 20, 50);
    ptext(24, 18, "TESTE DO CONTROLE", 3, COL(255, 230, 0));
    for (int s = 0; s < 2; s++) {
        int cx = s ? 450 : 190, cy = 150, vx = s ? rx : lx, vy = s ? ry : ly;
        panel(cx - 90, cy - 80, 180, 160);
        rect(cx - 60, cy - 1, cx + 60, cy + 1, COL(90, 94, 115));
        rect(cx - 1, cy - 60, cx + 1, cy + 60, COL(90, 94, 115));
        int dx = (vx - 128) * 60 / 128, dy = (vy - 128) * 60 / 128;
        rect(cx + dx - 6, cy + dy - 6, cx + dx + 6, cy + dy + 6, COL(255, 230, 0));
        ptext(cx - 80, 238, s ? "ANALOGICO DIREITO" : "ANALOGICO ESQUERDO", 1, WHITE);
        sprintf(buf, "%d  %d", vx, vy);
        ptext(cx - 80, 252, buf, 1, COL(180, 200, 255));
    }
    static const struct { unsigned m; const char *n; } B[16] = {
        {PAD_CROSS, "X"}, {PAD_CIRCLE, "O"}, {PAD_SQUARE, "QUADRADO"}, {PAD_TRIANGLE, "TRIANGULO"},
        {PAD_L1, "L1"}, {PAD_R1, "R1"}, {PAD_L2, "L2"}, {PAD_R2, "R2"},
        {PAD_L3, "L3"}, {PAD_R3, "R3"}, {PAD_START, "START"}, {PAD_SELECT, "SELECT"},
        {PAD_UP, "CIMA"}, {PAD_DOWN, "BAIXO"}, {PAD_LEFT, "ESQ"}, {PAD_RIGHT, "DIR"}};
    for (int i = 0; i < 16; i++) {
        int x = 16 + (i % 8) * 76, y = 276 + (i / 8) * 26;
        rect(x, y, x + 72, y + 20, COL(12, 12, 18));
        rect(x + 1, y + 1, x + 71, y + 19, (pr & B[i].m) ? COL(60, 200, 90) : COL(60, 64, 84));
        text(x + 4, y + 7, B[i].n, 1, WHITE);
    }
    ptext(24, 334, xs == 2 ? "XBOX 360 USB: CONECTADA" : xs == 1 ? "XBOX 360 USB: DRIVER OK, SEM MANETE" : "XBOX 360 USB: DRIVER NAO ATIVO",
          2, xs == 2 ? COL(90, 230, 110) : COL(255, 160, 90));
    ptext(24, 350, audio_status() ? "AUDIO: FUNCIONANDO (X, O, QUADRADO, TRIANGULO TOCAM SONS)" : "AUDIO: NAO INICIOU", 1,
          audio_status() ? COL(90, 230, 110) : COL(255, 160, 90));
    ptext(24, 362, "SE O PONTO NAO MEXE, O ANALOGICO NAO ESTA CHEGANDO.", 1, COL(200, 200, 215));
    ptext(24, 376, "NO EMULADOR, MAPEIE A MANETE NAS CONFIGURACOES DELE.", 1, COL(200, 200, 215));
    hintbar("ST=+|SE=VOLTAR");
    endframe();
}

static void listRow(int x, int y, int w, int sel, int r, int g, int b, const char *t1, const char *t2, const char *rt, u64 c1) {
    panel(x, y, w, 44);
    if (sel) rect(x + 4, y + 4, x + w - 4, y + 40, COL(70, 90, 160));
    rect(x + 8, y + 8, x + 34, y + 36, COL(r, g, b));
    rect(x + 8, y + 8, x + 34, y + 11, WHITE);
    ptext(x + 42, y + 8, t1, 2, c1);
    ptext(x + 42, y + 28, t2, 1, COL(200, 210, 240));
    if (rt) ptext(x + w - 6 * (int)strlen(rt) - 10, y + 12, rt, 1, COL(255, 230, 0));
}

static void screenJobs(int lsel, int cur, int money, int level, unsigned frame) {
    char buf[96], pay[16];
    scenePreview(frame);
    panel(8, 8, 320, 62);
    ptext(20, 16, "SERVICOS", 3, COL(255, 230, 0));
    sprintf(buf, "$ %d   OFICINA NIVEL %d", money, level);
    ptext(20, 48, buf, 1, COL(120, 220, 120));
    for (int i = 0; i < NJ; i++) {
        sprintf(buf, "%s  DEFEITOS: %d", VN[J[i].type], J[i].nb);
        sprintf(pay, "$%d", J[i].pay);
        listRow(8, 74 + i * 46, 320, i == lsel, J[i].r, J[i].g, J[i].b, J[i].name, buf,
                J[i].done ? "FEITO" : pay, J[i].done ? COL(130, 130, 130) : WHITE);
    }
    Job *j = &J[lsel];
    panel(336, 296, 296, 110);
    ptext(348, 306, j->who, 2, COL(255, 230, 0));
    ptext(348, 328, j->name, 1, WHITE);
    sprintf(buf, "DEFEITOS: %d   PAGA: $%d", j->nb, j->pay);
    ptext(348, 344, buf, 1, COL(180, 200, 255));
    ptext(348, 360, "DIFICULDADE", 1, WHITE);
    int stars = (j->nb + 1) / 2;
    for (int k = 0; k < 5; k++) rect(432 + k * 14, 358, 442 + k * 14, 368, k < stars ? COL(255, 200, 40) : COL(60, 64, 84));
    ptext(348, 380, j->done ? "SERVICO JA ENTREGUE" : "X: FALAR COM O CLIENTE", 1, j->done ? COL(150, 150, 160) : COL(90, 230, 110));
    hintbar(cur >= 0 ? "DP=ESCOLHER|X=FALAR COM O CLIENTE|O=VOLTAR (SEGUE O SERVICO)" : "DP=ESCOLHER|X=FALAR COM O CLIENTE|O=VOLTAR");
    endframe();
}

static void screenDealer(int dsel, int money, int dmsg, unsigned frame) {
    char buf[96], t2[96], pr[16];
    scenePreview(frame);
    panel(8, 8, 320, 62);
    ptext(20, 16, "CARROS USADOS", 3, COL(255, 230, 0));
    sprintf(buf, "$ %d", money);
    ptext(20, 46, buf, 2, COL(120, 220, 120));
    for (int i = 0; i < NOFF; i++) {
        sprintf(t2, "DEFEITOS: %d   VALE $%d", D[i].defects, D[i].value);
        sprintf(pr, "$%d", D[i].price);
        listRow(8, 74 + i * 46, 320, i == dsel, D[i].r, D[i].g, D[i].b, VN[D[i].type], t2, pr, WHITE);
    }
    Offer *o = &D[dsel];
    panel(336, 296, 296, 110);
    ptext(348, 306, VN[o->type], 2, COL(255, 230, 0));
    sprintf(buf, "CUSTO: $%d", o->price);
    ptext(348, 330, buf, 1, WHITE);
    sprintf(buf, "VALE CONSERTADO: $%d", o->value);
    ptext(348, 344, buf, 1, COL(180, 200, 255));
    sprintf(buf, "DIFERENCA: $%d (ANTES DAS PECAS)", o->value - o->price);
    ptext(348, 358, buf, 1, COL(120, 220, 120));
    if (dmsg == 1) ptext(348, 380, "GARAGEM CHEIA (3 CARROS)", 1, COL(255, 120, 80));
    else if (dmsg == 2) ptext(348, 380, "DINHEIRO INSUFICIENTE", 1, COL(255, 120, 80));
    else if (dmsg == 3) ptext(348, 380, "COMPRADO! VEJA MINHA GARAGEM", 1, COL(90, 230, 110));
    else ptext(348, 380, "CONSERTE E REVENDA MAIS CARO", 1, COL(200, 200, 215));
    hintbar("DP=ESCOLHER|X=COMPRAR|O=VOLTAR");
    endframe();
}

static void screenGarage(int gsel, int cur, int money, int dmsg, unsigned frame) {
    char buf[96], t2[96];
    scenePreview(frame);
    panel(8, 8, 320, 62);
    ptext(20, 16, "MINHA GARAGEM", 3, COL(255, 230, 0));
    sprintf(buf, "$ %d", money);
    ptext(20, 46, buf, 2, COL(120, 220, 120));
    for (int i = 0; i < 3; i++) {
        Owned *g = &G[i];
        if (g->used) {
            int is = issuesOf(g->parts, g->np);
            sprintf(t2, "DEFEITOS: %d   VENDE $%d", is, priceFor(g->value, is));
            listRow(8, 74 + i * 46, 320, i == gsel, g->r, g->g, g->b, VN[g->type], t2, i == own ? "BANCADA" : NULL, WHITE);
        } else {
            listRow(8, 74 + i * 46, 320, i == gsel, 60, 64, 84, "VAGA LIVRE", "COMPRE EM CARROS USADOS", NULL, COL(150, 150, 160));
        }
    }
    panel(336, 296, 296, 110);
    if (G[gsel].used) {
        Owned *g = &G[gsel];
        int is = issuesOf(g->parts, g->np);
        ptext(348, 306, VN[g->type], 2, COL(255, 230, 0));
        sprintf(buf, "VALOR BASE: $%d", g->value);
        ptext(348, 330, buf, 1, WHITE);
        sprintf(buf, "VENDA AGORA: $%d", priceFor(g->value, is));
        ptext(348, 344, buf, 1, COL(120, 220, 120));
        sprintf(buf, "PROBLEMAS: %d (QUEBRADA, FALTANDO OU SOLTA)", is);
        ptext(348, 358, buf, 1, COL(180, 200, 255));
        if (cur >= 0) ptext(348, 380, "TRABALHAR ENCERRA O SERVICO ATUAL", 1, COL(255, 160, 90));
    } else ptext(348, 306, "VAGA LIVRE", 2, COL(150, 150, 160));
    if (dmsg == 4) ptext(348, 392, "VENDIDO!", 1, COL(90, 230, 110));
    hintbar("DP=ESCOLHER|X=TRABALHAR|Q=VENDER|O=VOLTAR");
    endframe();
}

static void screenPause(int psel, const int *ids, int n, int cur, int pamt, int pmt, int money) {
    static const char *LB[7] = {"CONTINUAR", "ENTREGAR O SERVICO", "SERVICOS", "MINHA GARAGEM", "CARROS USADOS", "LOJA DE PECAS", "MENU PRINCIPAL"};
    char buf[64];
    bg();
    panel(120, 16, 400, 392);
    ptext(150, 30, "PAUSA", 4, COL(255, 230, 0));
    sprintf(buf, "$ %d", money);
    ptext(150, 70, buf, 2, COL(120, 220, 120));
    if (cur >= 0) ptext(150, 92, J[cur].name, 1, WHITE);
    if (pmt > 0) { sprintf(buf, "ENTREGUE!  +$%d", pamt); ptext(150, 106, buf, 2, WHITE); }
    for (int i = 0; i < n; i++) {
        int y = 140 + i * 36;
        if (i == psel) rect(134, y - 6, 506, y + 22, COL(70, 90, 160));
        ptext(150, y, LB[ids[i]], 2, i == psel ? COL(255, 230, 0) : WHITE);
    }
    hintbar("DP=ESCOLHER|X=CONFIRMAR|ST=VOLTAR");
    endframe();
}

static void screenDeliver(int c, int n0, int okc, int bd, int pay) {
    char buf[96];
    bg();
    panel(60, 30, 520, 360);
    ptext(90, 44, "ENTREGAR O CARRO", 3, COL(255, 230, 0));
    ptext(90, 80, J[c].name, 2, WHITE);
    sprintf(buf, "DEFEITOS CONSERTADOS: %d DE %d", okc, n0);
    ptext(90, 124, buf, 2, COL(180, 220, 180));
    sprintf(buf, "PECA FALTANDO OU SOLTA: %d", bd);
    ptext(90, 154, buf, 2, bd ? COL(255, 160, 90) : COL(180, 220, 180));
    sprintf(buf, "O CLIENTE PAGA: $%d", pay);
    ptext(90, 210, buf, 3, COL(255, 230, 0));
    ptext(90, 270, "SE ENTREGAR AGORA, O CLIENTE SO PAGA", 1, COL(200, 200, 215));
    ptext(90, 284, "PELO QUE FOI CONSERTADO.", 1, COL(200, 200, 215));
    hintbar("X=ENTREGAR|O=VOLTAR");
    endframe();
}

// ================= Main =================
static float ax(int v) {
    float f = (v - 128) / 128.0f;
    return (fabsf(f) < 0.2f) ? 0.0f : f;
}

static int toolsfx(int t) { return t == 0 ? SFX_PHILIPS : t == 1 ? SFX_WHEEL : t == 3 ? SFX_CLUNK : SFX_RATCHET; }

// navegacao de menu: direcional OU analogico esquerdo, com repeticao ao segurar
static unsigned mprev = 0;
static int mhold = 0;
static unsigned menuNav(unsigned pr, int lx, int ly) {
    unsigned m = pr & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);
    if (ly < 64) m |= PAD_UP;
    if (ly > 192) m |= PAD_DOWN;
    if (lx < 64) m |= PAD_LEFT;
    if (lx > 192) m |= PAD_RIGHT;
    unsigned h = m & ~mprev;
    if (m && m == mprev) { mhold++; if (mhold > 18 && (mhold % 5) == 0) h |= m; }
    else mhold = 0;
    mprev = m;
    return h;
}

// ================= Salvamento =================
typedef struct {
    int money, level, cur, own, tool;
    unsigned seed;
    int inv[NV][MAXP];
    Job job[NJ];              // os ponteiros de texto sao refeitos ao carregar
    char who[NJ][32], l1[NJ][96], l2[NJ][96];
    Owned garage[3];
    Offer offer[NOFF];
    int np, type, r, g, b;    // veiculo que esta na bancada
    Part bench[MAXP];
} Save;
static Save sv;

static void gameSave(int money, int level, int cur, int tool) {
    saveOwned();
    memset(&sv, 0, sizeof(sv));
    sv.money = money; sv.level = level; sv.cur = cur; sv.own = own; sv.tool = tool;
    sv.seed = (unsigned)rand();
    memcpy(sv.inv, inv, sizeof(inv));
    memcpy(sv.job, J, sizeof(J));
    for (int i = 0; i < NJ; i++) {
        sv.job[i].who = sv.job[i].l1 = sv.job[i].l2 = NULL;
        strncpy(sv.who[i], J[i].who, 31);
        strncpy(sv.l1[i], J[i].l1, 95);
        strncpy(sv.l2[i], J[i].l2, 95);
    }
    memcpy(sv.garage, G, sizeof(G));
    memcpy(sv.offer, D, sizeof(D));
    if (cur >= 0 || own >= 0) { // nos menus, o carro da bancada fica guardado em SV*
        sv.np = pushed ? SVN : NP;
        sv.type = pushed ? SVT : vtype;
        sv.r = pushed ? SVC[0] : CR; sv.g = pushed ? SVC[1] : CG; sv.b = pushed ? SVC[2] : CB;
        memcpy(sv.bench, pushed ? SVP : P, sizeof(Part) * sv.np);
    }
    saveok = save_write(&sv, sizeof(sv));
    savet = 120;
}

static int gameLoad(int *money, int *level, int *cur, int *tool) {
    if (!save_read(&sv, sizeof(sv))) return 0;
    *money = sv.money; *level = sv.level; *cur = sv.cur; *tool = sv.tool;
    memcpy(inv, sv.inv, sizeof(inv));
    memcpy(J, sv.job, sizeof(J));
    // copia os textos para fora de sv, que e reescrito a cada salvamento
    static char who[NJ][32], l1[NJ][96], l2[NJ][96];
    memcpy(who, sv.who, sizeof(who)); memcpy(l1, sv.l1, sizeof(l1)); memcpy(l2, sv.l2, sizeof(l2));
    for (int i = 0; i < NJ; i++) { J[i].who = who[i]; J[i].l1 = l1[i]; J[i].l2 = l2[i]; }
    memcpy(G, sv.garage, sizeof(G));
    memcpy(D, sv.offer, sizeof(D));
    own = sv.own;
    srand(sv.seed);
    if (sv.cur >= 0 || sv.own >= 0) {
        buildVehicle(sv.type);
        CR = sv.r; CG = sv.g; CB = sv.b;
        memcpy(P, sv.bench, sizeof(Part) * sv.np);
        NP = sv.np;
    }
    return 1;
}

int main(void) {
    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    SifLoadModule("rom0:MCMAN", 0, NULL);
    SifLoadModule("rom0:MCSERV", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);
    {
        int st;
        do { st = padGetState(0, 0); } while (st != PAD_STATE_DISCONN && st != PAD_STATE_STABLE && st != PAD_STATE_FINDCTP1);
        int modes = padInfoMode(0, 0, PAD_MODETABLE, -1);
        int dual = 0;
        for (int i = 0; i < modes; i++) if (padInfoMode(0, 0, PAD_MODETABLE, i) == PAD_TYPE_DUALSHOCK) dual = 1;
        if (dual) { // liga os analogicos
            padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
            while (padGetReqState(0, 0) == PAD_RSTAT_BUSY) {}
            do { st = padGetState(0, 0); } while (st != PAD_STATE_DISCONN && st != PAD_STATE_STABLE && st != PAD_STATE_FINDCTP1);
        }
    }
    int xok = x360_init();
    audio_init();
    sfx(SFX_BELL);

    gs = gsKit_init_global();
    gs->PSM = GS_PSM_CT24;
    gs->ZBuffering = GS_SETTING_ON;
    gs->PSMZ = GS_PSMZ_24;
    gs->DoubleBuffering = GS_SETTING_ON;
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC, D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);

    int state = S_TITLE, menu = 0, lsel = 0, cur = -1, msgt = 0;
    int shtab = 0, shsel = 0, shopback = S_TITLE, tpage = 0, talkJob = 0, talkT = 0;
    int money = 1000, level = 0, act = 0, haveAng = 0, tool = -1, warn = 0, warnk = 0, tq = 0;
    int seeded = 0;
    float lastAng = 0, prog = 0, stickx = 0, sticky = 0;
    int psel = 0, dsel = 0, gsel = 0, dmsg = 0, dmt = 0, pamt = 0, pmt = 0, lback = S_TITLE;
    unsigned prev = 0, frame = 0;
    srand(1234);
    buildVehicle(V_CAR);
    resetParts();
    dealerRefresh();

    int want = 0; // 1 = salvar no proximo quadro
    if (gameLoad(&money, &level, &cur, &tool)) {
        seeded = 1;
        if (cur >= 0 || own >= 0) { state = S_GAME; setcam(); } // volta direto ao servico
    }
    int oldstate = state;

    for (;;) {
        frame++;
        // salva ao pausar, voltar ao menu ou sair da loja/garagem/revenda
        if (state != oldstate) {
            if (state == S_PAUSE || state == S_TITLE || oldstate == S_SHOP || oldstate == S_DEALER || oldstate == S_GARAGE) want = 1;
            oldstate = state;
        }
        if (want && seeded) gameSave(money, level, cur, tool);
        want = 0;
        struct padButtonStatus b;
        unsigned pr = 0;
        int lx = 128, ly = 128, rx = 128, ry = 128;
        int ps = padGetState(0, 0);
        if ((ps == PAD_STATE_STABLE || ps == PAD_STATE_FINDCTP1) && padRead(0, 0, &b)) {
            pr = 0xffff ^ b.btns;
            lx = b.ljoy_h; ly = b.ljoy_v; rx = b.rjoy_h; ry = b.rjoy_v;
        }
        if (xok) {
            unsigned xp;
            int a, b2, c, d;
            if (x360_read(&xp, &a, &b2, &c, &d)) {
                pr |= xp;
                if (abs(a - 128) > 20 || abs(b2 - 128) > 20) { lx = a; ly = b2; }
                if (abs(c - 128) > 20 || abs(d - 128) > 20) { rx = c; ry = d; }
            }
        }
        unsigned hit = pr & ~prev;
        prev = pr;
        unsigned mh = menuNav(pr, lx, ly); // cima/baixo/esq/dir do menu (direcional ou analogico)
        prims = 0;
        zon = -1; // forca reenviar o estado de profundidade a cada quadro
        if (hit & PAD_R3) radio_toggle();
        if (hit & PAD_L3) radio_next();

        if (state == S_TITLE) {
            if (mh & PAD_UP)   { menu = (menu + 5) % 6; sfx(SFX_BLIP); }
            if (mh & PAD_DOWN) { menu = (menu + 1) % 6; sfx(SFX_BLIP); }
            if (hit & PAD_CROSS) {
                sfx(SFX_CLICK);
                if (!seeded) { // sorteia os servicos e os carros usados de forma diferente a cada partida
                    srand(frame * 2654435761u + 977u);
                    for (int i = 0; i < NJ; i++) genJob(&J[i]);
                    dealerRefresh();
                    seeded = 1;
                }
                if (menu == 0)      { saveOwned(); pushVeh(); lastPrev = -1; lback = S_TITLE; state = S_LIST; }
                else if (menu == 1) { saveOwned(); pushVeh(); lastPrev = -1; lback = S_TITLE; dsel = 0; state = S_DEALER; }
                else if (menu == 2) { saveOwned(); pushVeh(); lastPrev = -1; lback = S_TITLE; gsel = 0; state = S_GARAGE; }
                else if (menu == 3) { shopback = S_TITLE; shtab = 0; shsel = 0; shopBuild(shtab); state = S_SHOP; }
                else if (menu == 4) { tpage = 0; state = S_TUTO; }
                else state = S_TEST;
            }
            screenTitle(menu, frame);
            continue;
        }
        if (state == S_TEST) {
            if (hit & PAD_CROSS) sfx(SFX_CLICK);
            if (hit & PAD_TRIANGLE) sfx(SFX_BELL);
            if (hit & PAD_SQUARE) sfx(SFX_RATCHET);
            if (hit & PAD_CIRCLE) sfx(SFX_BUY);
            if ((pr & PAD_START) && (pr & PAD_SELECT)) state = S_TITLE;
            screenTest(pr, lx, ly, rx, ry, xok ? x360_status() : 0);
            continue;
        }
        if (state == S_TUTO) {
            if ((mh & PAD_RIGHT) || (hit & PAD_R1)) { if (tpage < 5) tpage++; sfx(SFX_BLIP); }
            if ((mh & PAD_LEFT) || (hit & PAD_L1))  { if (tpage > 0) tpage--; sfx(SFX_BLIP); }
            if (hit & PAD_CROSS) { if (tpage < 5) tpage++; else state = S_TITLE; sfx(SFX_BLIP); }
            if (hit & PAD_CIRCLE) state = S_TITLE;
            screenTuto(tpage);
            continue;
        }
        if (state == S_SHOP) {
            if (mh & PAD_UP)   { shsel = (shsel + SN - 1) % SN; sfx(SFX_BLIP); }
            if (mh & PAD_DOWN) { shsel = (shsel + 1) % SN; sfx(SFX_BLIP); }
            if ((hit & PAD_R1) || (mh & PAD_RIGHT)) { shtab = (shtab + 1) % NV; shopBuild(shtab); shsel = 0; sfx(SFX_BLIP); }
            if ((hit & PAD_L1) || (mh & PAD_LEFT))  { shtab = (shtab + NV - 1) % NV; shopBuild(shtab); shsel = 0; sfx(SFX_BLIP); }
            if (hit & PAD_CROSS) {
                int pc = SP[shsel].price * (10 - level) / 10;
                if (money >= pc && inv[shtab][shsel] < 9) { money -= pc; inv[shtab][shsel]++; sfx(SFX_BUY); }
                else sfx(SFX_ERR);
            }
            if (hit & PAD_CIRCLE) state = shopback;
            screenShop(shtab, shsel, money, level);
            continue;
        }
        if (state == S_LIST) {
            if (lastPrev != lsel) { showVehicle(J[lsel].type, J[lsel].r, J[lsel].g, J[lsel].b); lastPrev = lsel; }
            if (mh & PAD_UP)   { lsel = (lsel + NJ - 1) % NJ; sfx(SFX_BLIP); }
            if (mh & PAD_DOWN) { lsel = (lsel + 1) % NJ; sfx(SFX_BLIP); }
            if ((hit & PAD_CROSS) && !J[lsel].done) {
                talkJob = lsel; talkT = 0;
                state = S_TALK;
                sfx(SFX_CLICK);
            }
            if (hit & PAD_CIRCLE) { popVeh(); state = lback; }
            screenJobs(lsel, cur, money, level, frame);
            continue;
        }
        if (state == S_DEALER) {
            if (lastPrev != 100 + dsel) { previewOffer(&D[dsel]); lastPrev = 100 + dsel; }
            if (dmt > 0) dmt--; else dmsg = 0;
            if (mh & PAD_UP)   { dsel = (dsel + NOFF - 1) % NOFF; sfx(SFX_BLIP); dmsg = 0; }
            if (mh & PAD_DOWN) { dsel = (dsel + 1) % NOFF; sfx(SFX_BLIP); dmsg = 0; }
            if (hit & PAD_CROSS) {
                Offer *o = &D[dsel];
                int gi = -1;
                for (int k = 0; k < 3; k++) if (!G[k].used) { gi = k; break; }
                if (gi < 0) { dmsg = 1; dmt = 150; sfx(SFX_ERR); }
                else if (money < o->price) { dmsg = 2; dmt = 150; sfx(SFX_ERR); }
                else {
                    Owned *g = &G[gi];
                    money -= o->price;
                    g->used = 1; g->type = o->type; g->r = o->r; g->g = o->g; g->b = o->b; g->value = o->value;
                    buildInto(g->parts, &g->np, o->type, 0);
                    for (int k = 0; k < g->np; k++) if (o->brk[k]) g->parts[k].st = 1;
                    genOffer(o);
                    want = 1;
                    lastPrev = -1;
                    dmsg = 3; dmt = 150;
                    sfx(SFX_BUY);
                }
            }
            if (hit & PAD_CIRCLE) { popVeh(); if (lback == S_TITLE) titleType = -1; state = lback; }
            screenDealer(dsel, money, dmsg, frame);
            continue;
        }
        if (state == S_GARAGE) {
            if (lastPrev != 200 + gsel) { if (G[gsel].used) previewOwned(&G[gsel]); else clearVehicle(); lastPrev = 200 + gsel; }
            if (dmt > 0) dmt--; else dmsg = 0;
            if (mh & PAD_UP)   { gsel = (gsel + 2) % 3; sfx(SFX_BLIP); dmsg = 0; }
            if (mh & PAD_DOWN) { gsel = (gsel + 1) % 3; sfx(SFX_BLIP); dmsg = 0; }
            if ((hit & PAD_CROSS) && G[gsel].used) { // trabalhar neste carro na bancada
                pushed = 0;
                loadOwned(gsel);
                liftY = 0; liftTarget = 0;
                cur = -1;
                camx = 0; camz = -2; yaw = 0; pitch = 0; setcam();
                haveAng = 0; prog = 0;
                state = S_GAME;
                sfx(SFX_BELL);
                continue;
            }
            if ((hit & PAD_SQUARE) && G[gsel].used) { // vender
                Owned *g = &G[gsel];
                money += priceFor(g->value, issuesOf(g->parts, g->np));
                g->used = 0;
                want = 1;
                if (own == gsel) { own = -1; SVN = 0; }
                lastPrev = -1;
                dmsg = 4; dmt = 150;
                sfx(SFX_BUY);
            }
            if (hit & PAD_CIRCLE) { popVeh(); if (lback == S_TITLE) titleType = -1; state = lback; }
            screenGarage(gsel, cur, money, dmsg, frame);
            continue;
        }
        if (state == S_PAUSE) {
            int ids[7], pn = 0;
            ids[pn++] = 0;
            if (cur >= 0) ids[pn++] = 1;
            ids[pn++] = 2; ids[pn++] = 3; ids[pn++] = 4; ids[pn++] = 5; ids[pn++] = 6;
            if (psel >= pn) psel = pn - 1;
            if (mh & PAD_UP)   { psel = (psel + pn - 1) % pn; sfx(SFX_BLIP); }
            if (mh & PAD_DOWN) { psel = (psel + 1) % pn; sfx(SFX_BLIP); }
            if (pmt > 0) pmt--;
            if (hit & PAD_START) state = S_GAME;
            if (hit & PAD_CROSS) {
                sfx(SFX_CLICK);
                switch (ids[psel]) {
                case 0: state = S_GAME; break;
                case 1: state = S_DELIVER; break;
                case 2: saveOwned(); pushVeh(); lastPrev = -1; lback = S_PAUSE; state = S_LIST; break;
                case 3: saveOwned(); pushVeh(); lastPrev = -1; lback = S_PAUSE; gsel = 0; state = S_GARAGE; break;
                case 4: saveOwned(); pushVeh(); lastPrev = -1; lback = S_PAUSE; dsel = 0; state = S_DEALER; break;
                case 5: shopback = S_PAUSE; shtab = vtype; shsel = 0; shopBuild(shtab); state = S_SHOP; break;
                default: saveOwned(); own = -1; cur = -1; titleType = -1; state = S_TITLE; break;
                }
            }
            screenPause(psel, ids, pn, cur, pamt, pmt, money);
            continue;
        }
        if (state == S_DELIVER) {
            int n0, okc, bd, pay;
            deliverCalc(cur, &n0, &okc, &bd, &pay);
            if (okc == n0 && bd == 0) pay += 200 * level;
            if (hit & PAD_CROSS) {
                money += pay;
                markDone(cur);
                want = 1;
                pamt = pay; pmt = 240;
                clearVehicle();
                cur = -1;
                dealerRefresh();
                sfx(pay > 0 ? SFX_BUY : SFX_ERR);
                state = S_PAUSE; psel = 0;
                continue;
            }
            if (hit & PAD_CIRCLE) state = S_PAUSE;
            screenDeliver(cur, n0, okc, bd, pay);
            continue;
        }
        if (state == S_TALK) {
            talkT++;
            int total = (int)(strlen(J[talkJob].l1) + strlen(J[talkJob].l2));
            if (hit & PAD_CROSS) {
                if (talkT / 2 < total) talkT = total * 2;
                else {
                    startjob(talkJob);
                    pushed = 0;
                    own = -1;
                    liftY = 0; liftTarget = 0;
                    cur = talkJob;
                    camx = 0; camz = -2; yaw = 0; pitch = 0; setcam();
                    haveAng = 0; prog = 0; tool = -1;
                    state = S_GAME;
                    sfx(SFX_BELL);
                    continue;
                }
            }
            if (hit & PAD_CIRCLE) state = S_LIST;
            screenTalk(talkJob, talkT, frame);
            continue;
        }

        // ================= JOGO =================
        if (hit & PAD_START) { state = S_PAUSE; psel = 0; continue; }
        if (hit & PAD_SELECT) { shopback = S_GAME; shtab = vtype; shsel = 0; shopBuild(shtab); state = S_SHOP; continue; }

        setcam();
        int sel = aim();
        int radioAim = (sel < 0) ? aimRadio() : 0;
        int liftAim = (sel < 0 && !radioAim) ? aimLift() : 0;
        int toolAim = (sel < 0 && !radioAim && !liftAim) ? aimTool() : -1;
        int tighten = 0;
        if (sel >= 0) {
            Part *p = &P[sel];
            if ((pr & PAD_SQUARE) && p->st != 2 && p->tight < p->nb) {
                if (tool == KTOOL[p->kind]) tighten = 1;
                else if (hit & PAD_SQUARE) { warn = 120; warnk = 2; sfx(SFX_ERR); }
            }
        }
        if (tighten) {
            Part *p = &P[sel];
            // usa o analogico que mais mexer (direito ou esquerdo); qualquer sentido de giro conta
            float sxr = (rx - 128) / 128.0f, syr = (128 - ry) / 128.0f;
            float sxl = (lx - 128) / 128.0f, syl = (128 - ly) / 128.0f;
            float sx = sxr, sy = syr;
            if (sxl * sxl + syl * syl > sxr * sxr + syr * syr) { sx = sxl; sy = syl; }
            stickx = sx; sticky = sy;
            if (sqrtf(sx * sx + sy * sy) > 0.4f) {
                float a = atan2f(sy, sx);
                if (haveAng) {
                    float dd = a - lastAng;
                    while (dd > 3.14159f) dd -= PI2;
                    while (dd < -3.14159f) dd += PI2;
                    prog += fabsf(dd);
                }
                lastAng = a;
                haveAng = 1;
            } else haveAng = 0;
            if (hit & PAD_CIRCLE) prog += 1.6f; // sem analogico? aperte bolinha varias vezes
            int q = (int)prog;
            if (q != tq) { if (q > tq) sfx(toolsfx(tool)); tq = q; }
            if (prog >= 3.14159f) { p->tight++; prog = 0; tq = 0; haveAng = 0; act = 12; sfx(SFX_CLICK); }
        } else { prog = 0; haveAng = 0; tq = 0; stickx = 0; sticky = 0; }

        // Olhar e andar
        if (!tighten) {
            yaw += ax(rx) * 0.05f;
            pitch -= ax(ry) * 0.04f;
        }
        if (pitch > 1.0f) pitch = 1.0f;
        if (pitch < -1.0f) pitch = -1.0f;
        setcam();
        float fw = -ax(ly), sd = ax(lx);
        if (pr & PAD_UP) fw = 1.0f;
        if (pr & PAD_DOWN) fw = -1.0f;
        if (pr & PAD_RIGHT) sd = 1.0f;
        if (pr & PAD_LEFT) sd = -1.0f;
        if (tighten) { fw = 0.0f; sd = 0.0f; }
        float ox = camx, oz = camz;
        camx += (gfx * fw + gfz * sd) * 0.08f;
        camz += (gfz * fw - gfx * sd) * 0.08f;
        if (camx < -7.5f) camx = -7.5f; if (camx > 7.5f) camx = 7.5f;
        if (camz < -3.5f) camz = -3.5f; if (camz > 11.5f) camz = 11.5f;
        if (hitveh(camx, camz)) {
            if (!hitveh(camx, oz)) camz = oz;
            else if (!hitveh(ox, camz)) camx = ox;
            else { camx = ox; camz = oz; }
        }
        float moved = fabsf(camx - ox) + fabsf(camz - oz);
        if (moved > 0.01f && (frame % 18) == 0) sfx(SFX_STEP);

        // Interacao com a peca mirada
        if (warn > 0) warn--;
        if (sel >= 0) {
            Part *p = &P[sel];
            int need = KTOOL[p->kind];
            if ((hit & PAD_CROSS) && !tighten) {
                if (p->st != 2) {
                    if (p->tight > 0) {
                        if (tool == need) { p->tight--; act = 12; sfx(toolsfx(tool)); }
                        else { warn = 120; warnk = 2; sfx(SFX_ERR); }
                    } else { p->old = p->st; p->st = 2; p->open = 0; act = 12; sfx(SFX_CLUNK); }
                }
            }
            if ((hit & PAD_SQUARE) && p->st == 2) { p->st = p->old; p->tight = 0; act = 12; sfx(SFX_CLICK); }
            if ((hit & PAD_CIRCLE) && !tighten) {
                if (p->st == 2) {
                    if (inv[vtype][sel] > 0) { inv[vtype][sel]--; p->st = 0; p->tight = 0; p->open = 0; act = 12; sfx(SFX_CLICK); }
                    else { warn = 120; warnk = 1; sfx(SFX_ERR); }
                } else if (openable(p->kind)) {
                    p->open = !p->open; act = 12; sfx(p->open ? SFX_OPEN : SFX_CLOSE);
                }
            }
        }
        if (toolAim >= 0 && (hit & PAD_CIRCLE)) { // mesa de ferramentas: pega ou guarda a chave
            tool = (tool == toolAim) ? -1 : toolAim;
            sfx(SFX_CLICK);
        }
        if (liftAim && (hit & PAD_CIRCLE)) { // painel do elevador
            liftTarget = (liftTarget > 0.5f) ? 0.0f : LIFTMAX;
            sfx(SFX_LIFT);
        }
        if (radioAim) { // radio da oficina
            if (hit & PAD_CIRCLE) { radio_toggle(); sfx(SFX_CLICK); }
            if (hit & PAD_SQUARE) { radio_next(); sfx(SFX_CLICK); }
        }
        if ((hit & PAD_TRIANGLE) && level < 3 && money >= 300 * (level + 1)) {
            money -= 300 * (level + 1);
            level++;
            want = 1;
            sfx(SFX_BUY);
        }

        // animacao do elevador
        if (liftY < liftTarget) { liftY += 0.025f; if (liftY > liftTarget) liftY = liftTarget; }
        else if (liftY > liftTarget) { liftY -= 0.025f; if (liftY < liftTarget) liftY = liftTarget; }

        // Pronto: tudo instalado, bom, apertado e fechado (e o carro no chao)
        int left = 0;
        for (int i = 0; i < NP; i++) if (P[i].st != 0 || P[i].tight != P[i].nb || P[i].open) left++;
        if (NP > 0 && liftY > 0.05f) left++;
        if (left == 0 && cur >= 0) {
            int n0, okc, bd, pay;
            deliverCalc(cur, &n0, &okc, &bd, &pay);
            pay += 200 * level;
            money += pay;
            markDone(cur);
            want = 1;
            pamt = pay; pmt = 240;
            clearVehicle();
            cur = -1;
            dealerRefresh();
            state = S_PAUSE; psel = 0;
            sfx(SFX_BELL);
            continue;
        }

        // ---- Desenho 3D ----
        clear3d(COL(30, 30, 45));
        room();
        drawShadow();
        flush(0);
        roomLines();
        drawVehicleAt(liftY);
        drawUpgrades(level);
        drawLift(liftY);
        drawTable(tool);
        drawRadio(frame);
        flush(1);
        zlines = 0;
        if (sel >= 0) {
            float cx, cy, cz, hx, hy, hz;
            partBox(sel, &cx, &cy, &cz, &hx, &hy, &hz);
            yoff = liftY;
            wirebox(cx, cy, cz, hx + 0.03f, hy + 0.03f, hz + 0.03f, COL(255, 230, 0));
            yoff = 0;
        }
        if (radioAim) wirebox(RDX, RDY, RDZ, 0.2f, 0.25f, 0.5f, COL(255, 230, 0));
        if (liftAim) wirebox(LCX, LCY, LCZ, 0.2f, 0.3f, 0.2f, COL(255, 230, 0));
        if (toolAim >= 0) wirebox(TBX - 0.54f + toolAim * 0.36f, 0.95f, TBZ, 0.14f, 0.1f, 0.3f, COL(255, 230, 0));
        zlines = 1;
        float bob = (moved > 0.0f) ? sinf(frame * 0.3f) * 0.012f : 0.0f;
        float ext = 0.0f;
        if (act > 0) { ext = sinf(act / 12.0f * 3.14159f) * 0.25f; act--; }
        drawHands(bob, ext, tool);
        flush(1);

        // ---- HUD ----
        char buf[96];
        rect(W / 2 - 8, H / 2 - 1, W / 2 + 8, H / 2 + 1, WHITE);
        rect(W / 2 - 1, H / 2 - 8, W / 2 + 1, H / 2 + 8, WHITE);
        panel(8, 6, 236, 64);
        sprintf(buf, "$ %d", money);
        ptext(20, 14, buf, 3, COL(255, 230, 0));
        sprintf(buf, "%s  FALTAM %d", cur >= 0 ? J[cur].name : (own >= 0 ? "SEU CARRO" : "SEM SERVICO"), left);
        ptext(20, 42, buf, 1, WHITE);
        if (own >= 0) sprintf(buf, "VALOR DO CARRO: $%d", priceFor(G[own].value, issuesOf(P, NP)));
        else sprintf(buf, "OFICINA NIVEL %d", level);
        ptext(20, 54, buf, 1, COL(120, 200, 255));
        panel(W - 244, 6, 236, 64);
        sprintf(buf, "CHAVE: %s", tool >= 0 ? TN[tool] : "NENHUMA");
        ptext(W - 232, 14, buf, 1, COL(255, 230, 0));
        if (radio_state()) sprintf(buf, "RADIO: LIGADO  MUSICA %d", radio_song());
        else sprintf(buf, "RADIO: DESLIGADO");
        ptext(W - 232, 28, buf, 1, WHITE);
        ptext(W - 232, 42, liftTarget > 0.5f ? "ELEVADOR: SUBIDO" : "ELEVADOR: NO CHAO", 1, COL(180, 200, 255));

        if (warn > 0) {
            if (warnk == 1) ctext(236, "SEM PECA - COMPRE NA LOJA (SELECT)", 2, COL(255, 90, 70));
            else if (sel >= 0) { sprintf(buf, "USE A CHAVE: %s", TN[KTOOL[P[sel].kind]]); ctext(236, buf, 2, COL(255, 90, 70)); }
        }
        if (radioAim) {
            panel(120, 322, 400, 86);
            ptext(134, 332, "RADIO", 2, WHITE);
            ptext(134, 358, radio_state() ? "LIGADO" : "DESLIGADO", 1, radio_state() ? COL(90, 230, 110) : COL(200, 200, 200));
            ptext(134, 374, "BOLINHA: LIGAR/DESLIGAR", 1, COL(180, 200, 255));
            ptext(134, 388, "QUADRADO: PROXIMA MUSICA", 1, COL(180, 200, 255));
        }
        if (toolAim >= 0) {
            panel(120, 322, 400, 86);
            ptext(134, 332, TN[toolAim], 2, WHITE);
            ptext(134, 358, tool == toolAim ? "NA SUA MAO" : "NA MESA DE FERRAMENTAS", 1, COL(200, 200, 200));
            ptext(134, 374, tool == toolAim ? "BOLINHA: GUARDAR NA MESA" : "BOLINHA: PEGAR ESTA CHAVE", 1, COL(180, 200, 255));
        }
        if (liftAim) {
            panel(120, 322, 400, 86);
            ptext(134, 332, "ELEVADOR", 2, WHITE);
            ptext(134, 358, liftTarget > 0.5f ? "CARRO LEVANTADO" : "CARRO NO CHAO", 1, liftTarget > 0.5f ? COL(90, 230, 110) : COL(200, 200, 200));
            ptext(134, 374, "BOLINHA: SUBIR OU DESCER O CARRO", 1, COL(180, 200, 255));
            ptext(134, 388, "SUSPENSAO E ESCAPE FICAM EMBAIXO", 1, COL(180, 200, 255));
        }
        if (liftY < 0.6f && cur + own >= -1) {
            int under = 0;
            for (int i = 0; i < NP; i++) if (needsLift(P[i].kind) && (P[i].st != 0 || P[i].tight < P[i].nb)) under = 1;
            if (under) ctext(76, "SUBA O CARRO NO ELEVADOR PARA CONSERTAR EMBAIXO", 1, COL(255, 230, 0));
        }
        if (sel >= 0) {
            Part *p = &P[sel];
            if (p->st != 2 && p->tight < p->nb) {
                if (tool != KTOOL[p->kind]) {
                    sprintf(buf, "PEGUE NA MESA: %s", TN[KTOOL[p->kind]]);
                    ctext(262, buf, 2, COL(255, 120, 80));
                } else {
                    ctext(246, "APERTAR PARAFUSO", 2, COL(255, 230, 0));
                    ctext(268, "SEGURE QUADRADO E GIRE O ANALOGICO", 1, WHITE);
                    ctext(280, "OU APERTE BOLINHA VARIAS VEZES", 1, COL(200, 200, 215));
                    rect(W / 2 - 102, 296, W / 2 + 102, 312, COL(12, 12, 18));
                    rect(W / 2 - 100, 298, W / 2 - 100 + (int)(200.0f * prog / 3.14159f), 310, COL(80, 230, 100));
                    rect(W / 2 + 120, 250, W / 2 + 170, 312, COL(12, 12, 18)); // indicador do analogico
                    rect(W / 2 + 122, 252, W / 2 + 168, 310, COL(60, 64, 84));
                    int dx = (int)(stickx * 20.0f), dy = (int)(-sticky * 20.0f);
                    rect(W / 2 + 145 + dx - 3, 281 + dy - 3, W / 2 + 145 + dx + 3, 281 + dy + 3, COL(255, 230, 0));
                }
            }
            panel(120, 322, 400, 86);
            ptext(134, 332, p->name, 2, WHITE);
            if (p->st == 2) {
                sprintf(buf, "REMOVIDA  ESTOQUE: %d", inv[vtype][sel]);
                ptext(134, 360, buf, 1, COL(200, 200, 200));
                ptext(134, 376, "BOLINHA INSTALA   QUADRADO: PECA VELHA", 1, COL(180, 200, 255));
            } else {
                for (int k = 0; k < p->nb; k++) {
                    int x = 134 + k * 26;
                    rect(x, 358, x + 20, 374, k < p->tight ? COL(190, 190, 200) : COL(240, 170, 30));
                }
                ptext(134, 382, p->st == 1 ? "QUEBRADA" : "BOA", 1, p->st == 1 ? COL(255, 90, 70) : COL(90, 230, 110));
                sprintf(buf, "CHAVE: %s", TN[KTOOL[p->kind]]);
                ptext(250, 382, buf, 1, COL(255, 230, 0));
                if (openable(p->kind)) ptext(250, 362, p->open ? "ABERTO" : "FECHADO", 1, COL(180, 200, 255));
            }
        }
        hintbar("X=AFROUXAR|Q=APERTAR|O=ABRIR/INSTALAR/PEGAR|ST=PAUSA");
        endframe();
    }
    return 0;
}
