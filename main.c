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
enum { SFX_RATCHET, SFX_PHILIPS, SFX_WHEEL, SFX_OPEN, SFX_CLOSE, SFX_BUY, SFX_ERR, SFX_CLUNK, SFX_CLICK, SFX_BELL, SFX_BLIP };

#define W 640
#define H 448
#define FOC 320.0f
#define NEAR 0.15f
#define EYE 1.6f
#define GA 2.25f
#define GB 1.95f
#define MAXF 2200
#define COL(r, g, b) GS_SETREG_RGBAQ((r), (g), (b), 0x80, 0x00)
#define MORT COL(200, 185, 165)
#define WHITE COL(255, 255, 255)
#define PI2 6.28318f

enum { S_TITLE, S_TUTO, S_LIST, S_TALK, S_GAME, S_SHOP, S_TEST };
enum { V_CAR, V_FUSCA, V_PICKUP, V_BUS, V_TRUCK, V_MOTO, NV };
enum { K_WHEEL, K_HOOD, K_DOOR, K_TRUNK, K_BUMPER, K_ENGINE, K_BATT, NK };

static const char *VN[NV] = {"CARRO", "FUSCA", "CAMINHONETE", "ONIBUS", "CAMINHAO", "MOTO"};
static const int KBASE[NK] = {120, 200, 150, 160, 100, 500, 80};
static const int KBOLTS[NK] = {4, 2, 2, 2, 2, 4, 2};
static const int KTOOL[NK] = {1, 0, 0, 0, 0, 2, 2};
static const char *TN[3] = {"PHILIPS", "CHAVE DE RODA", "CATRACA"};
static const float VMUL[NV] = {1.0f, 0.8f, 1.3f, 2.0f, 2.2f, 0.6f};
static const int VCOL[NV][3] = {{60, 170, 90}, {110, 160, 220}, {230, 230, 235}, {240, 190, 40}, {60, 90, 200}, {200, 50, 45}};

static GSGLOBAL *gs;
static char padBuf[256] __attribute__((aligned(64)));
static float camx = 0, camz = -2, yaw = 0, pitch = 0;
static float gfx = 0, gfz = 1, gsp = 0, gcp = 1;
static int prims = 0;
static int CR = 60, CG = 90, CB = 200;

// ================= Primitivas =================
static void tick(void) {
    if (++prims >= 250) { gsKit_queue_exec(gs); prims = 0; }
}
static void rect(int x1, int y1, int x2, int y2, u64 c) { gsKit_prim_sprite(gs, x1, y1, x2, y2, 1, c); tick(); }
static void tri2(int x1, int y1, int x2, int y2, int x3, int y3, u64 c) { gsKit_prim_triangle(gs, x1, y1, x2, y2, x3, y3, 1, c); tick(); }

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
    float dx = x - camx, dz = z - camz, dy = y - EYE;
    float d0 = dx * gfx + dz * gfz;
    *s = dx * gfz - dz * gfx;
    *u = dy * gcp - d0 * gsp;
    *d = d0 * gcp + dy * gsp;
}

// ================= Faces preenchidas =================
typedef struct { float x[10], y[10]; int n; float d; u64 c; } Face;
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
    float dsum = 0;
    for (int i = 0; i < m; i++) {
        f->x[i] = W / 2 + t1[i][0] / t1[i][2] * FOC;
        f->y[i] = H / 2 - t1[i][1] / t1[i][2] * FOC;
        dsum += t1[i][2];
    }
    f->n = m;
    f->d = dsum / m;
    int R = (int)(r * l), G = (int)(g * l), B = (int)(b * l);
    if (R < 0) R = 0; if (G < 0) G = 0; if (B < 0) B = 0;
    if (R > 255) R = 255; if (G > 255) G = 255; if (B > 255) B = 255;
    f->c = COL(R, G, B);
}

static int cmp(const void *a, const void *b) {
    float da = (*(Face *const *)a)->d, db = (*(Face *const *)b)->d;
    return (da < db) - (da > db);
}

static void flush(int sort) {
    for (int i = 0; i < nf; i++) ord[i] = &F[i];
    if (sort) qsort(ord, nf, sizeof(Face *), cmp);
    for (int i = 0; i < nf; i++) {
        Face *f = ord[i];
        for (int k = 1; k + 1 < f->n; k++) {
            gsKit_prim_triangle(gs, f->x[0], f->y[0], f->x[k], f->y[k], f->x[k + 1], f->y[k + 1], 1, f->c);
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
    gsKit_prim_line(gs, W / 2 + p[0][0] / p[0][2] * FOC, H / 2 - p[0][1] / p[0][2] * FOC,
                        W / 2 + p[1][0] / p[1][2] * FOC, H / 2 - p[1][1] / p[1][2] * FOC, 1, c);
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
    for (int k = 0; k < 10; k++) {
        float y0 = k * 0.4f, y1 = y0 + 0.4f;
        int sh = (k & 1) ? -12 : 0;
        quad(x0, y0, z0, x1, y0, z1, x1, y1, z1, x0, y1, z0, 150 + sh, 70 + sh / 2, 50 + sh / 2);
    }
    quad(x0, 0, z0, x1, 0, z1, x1, 0.25f, z1, x0, 0.25f, z0, 50, 50, 56);
}

static void room(void) {
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++) {
            float x0 = -8 + i * 2, z0 = -4 + j * 2;
            int v = ((i + j) & 1) ? 100 : 114;
            quad(x0, 0, z0, x0 + 2, 0, z0, x0 + 2, 0, z0 + 2, x0, 0, z0 + 2, v, v, v + 6);
        }
    quad(-2.0f, 0.01f, 1.4f, 2.0f, 0.01f, 1.4f, 2.0f, 0.01f, 10.6f, -2.0f, 0.01f, 10.6f, 62, 62, 70);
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
}

static void bricks(float x0, float z0, float x1, float z1, int door) {
    float len = sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    float dx = (x1 - x0) / len, dz = (z1 - z0) / len;
    for (int k = 1; k <= 10; k++) {
        float y = k * 0.4f;
        if (door && y < 3.2f) {
            line3(x0, y, z0, -2.5f, y, z0, MORT);
            line3(2.5f, y, z0, x1, y, z1, MORT);
        } else line3(x0, y, z0, x1, y, z1, MORT);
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
    u64 y = COL(230, 190, 30);
    line3(-2.0f, 0.02f, 1.4f, 2.0f, 0.02f, 1.4f, y);
    line3(-2.0f, 0.02f, 10.6f, 2.0f, 0.02f, 10.6f, y);
    line3(-2.0f, 0.02f, 1.4f, -2.0f, 0.02f, 10.6f, y);
    line3( 2.0f, 0.02f, 1.4f,  2.0f, 0.02f, 10.6f, y);
    for (int k = 1; k <= 3; k++) line3(-2.5f, k * 0.8f, 11.96f, 2.5f, k * 0.8f, 11.96f, COL(120, 120, 130));
    line3(-2.5f, 0, 11.96f, -2.5f, 3.2f, 11.96f, COL(60, 60, 70));
    line3( 2.5f, 0, 11.96f,  2.5f, 3.2f, 11.96f, COL(60, 60, 70));
    line3(-2.5f, 3.2f, 11.96f, 2.5f, 3.2f, 11.96f, COL(60, 60, 70));
}

static void drawUpgrades(int level) {
    for (int k = 0; k < 3; k++) BX(0, 3.9f, 2.0f + k * 4.0f, 1.2f, 0.04f, 0.12f, 255, 255, 230);
    if (level >= 1) { BX(-2.3f, 0.08f, 6, 0.15f, 0.08f, 2.0f, 220, 180, 30); BX(2.3f, 0.08f, 6, 0.15f, 0.08f, 2.0f, 220, 180, 30); }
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
#define MAXP 16
typedef struct {
    float x, y, z, sx, sy, sz;
    int kind, price, st, old, nb, tight, open, cover;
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
    p->cover = cover; p->hinge = hinge;
    strncpy(p->name, nm, 23); p->name[23] = 0;
    return (*BN)++;
}

static void buildInto(Part *arr, int *cnt, int t, int setg) {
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
        break;
    default: // V_MOTO
        x0 = -0.7f; x1 = 0.7f; z0 = 4.2f; z1 = 7.8f;
        addPart(K_WHEEL, 0, 0.35f, 7.2f, 0.08f, 0.35f, 0.35f, -1, 0, "RODA FRENTE");
        addPart(K_WHEEL, 0, 0.35f, 4.8f, 0.09f, 0.35f, 0.35f, -1, 0, "RODA TRAS");
        addPart(K_ENGINE, 0, 0.65f, 6.0f, 0.2f, 0.2f, 0.3f, -1, 0, "MOTOR");
        addPart(K_BATT, 0.22f, 0.85f, 5.5f, 0.1f, 0.1f, 0.1f, -1, 0, "BATERIA");
        break;
    }
    if (setg) { vtype = t; VX0 = x0; VX1 = x1; VZ0 = z0; VZ1 = z1; }
}

static void buildVehicle(int t) { buildInto(P, &NP, t, 1); }
static void shopBuild(int t) { buildInto(SP, &SN, t, 0); }

static void resetParts(void) {
    for (int i = 0; i < NP; i++) { P[i].st = 0; P[i].old = 0; P[i].tight = P[i].nb; P[i].open = 0; }
}

static int hitveh(float x, float z) { return x > VX0 && x < VX1 && z > VZ0 && z < VZ1; }
static int openable(int k) { return k == K_HOOD || k == K_DOOR || k == K_TRUNK; }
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
            *cz = p->z + hg * p->sz; *cy = p->y + p->sz; *hy = p->sz; *hz = p->sy;
        } else if (p->kind == K_DOOR) {
            *cx = p->x + sgn * p->sz; *cz = p->z + p->sz; *hx = p->sz; *hz = 0.04f;
        } else if (p->kind == K_TRUNK) {
            *cx = p->x + p->sx; *cz = p->z - p->sx; *hx = 0.04f; *hz = p->sx;
        }
    }
}

#define BP(cx, cy, cz, hx, hy, hz, r, g, b) \
    boxf(cx, cy, cz, hx, hy, hz, bad ? 170 : (r), bad ? 50 : (g), bad ? 40 : (b), 0)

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
            else if (flat) { x = cx + (k ? hx * 0.75f : -hx * 0.75f); y = cy - hy * 0.9f; z = cz + hz + o; }
            else { x = cx + (k ? hx * 0.75f : -hx * 0.75f); y = cy; z = cz - (hz + 0.02f + o); }
            break;
        case K_DOOR:
            if (!p->open) { x = cx + sgn * (hx + 0.02f + o); y = cy + (k ? hy * 0.65f : -hy * 0.65f); z = cz - hz * 0.85f; }
            else { x = cx - sgn * hx * 0.9f; y = cy + (k ? hy * 0.65f : -hy * 0.65f); z = cz + hz + o; }
            break;
        case K_BUMPER: x = cx + (k ? hx * 0.75f : -hx * 0.75f); y = cy; z = cz + ((cz > 6.0f) ? (hz + 0.02f + o) : -(hz + 0.02f + o)); break;
        case K_ENGINE: x = cx + ((k & 1) ? hx * 0.85f : -hx * 0.85f); y = cy + hy + o; z = cz + ((k & 2) ? hz * 0.85f : -hz * 0.85f); break;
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
        BP(cx, cy, cz, hx, hy, hz, 35, 35, 38);
        BX(cx, cy, cz + hz + 0.01f, hx, hy * 0.85f, 0.01f, 25, 25, 28);
        BX(cx, cy, cz - hz - 0.01f, hx, hy * 0.85f, 0.01f, 25, 25, 28);
        BP(cx + sgn * hx * 0.9f, cy, cz, 0.04f, hy * 0.5f, hz * 0.5f, 190, 190, 200);
        BX(cx + sgn * (hx + 0.02f), cy, cz, 0.02f, 0.04f, 0.04f, 90, 90, 95);
        break;
    case K_HOOD:
        BP(cx, cy, cz, hx, hy, hz, CR, CG, CB);
        if (!p->open) {
            BP(cx - hx * 0.4f, cy + hy + 0.01f, cz, hx * 0.15f, 0.01f, hz * 0.5f, CR * 2 / 3, CG * 2 / 3, CB * 2 / 3);
            BP(cx + hx * 0.4f, cy + hy + 0.01f, cz, hx * 0.15f, 0.01f, hz * 0.5f, CR * 2 / 3, CG * 2 / 3, CB * 2 / 3);
        }
        break;
    case K_DOOR:
        BP(cx, cy, cz, hx, hy, hz, CR, CG, CB);
        if (!p->open) {
            BX(cx + sgn * (hx + 0.02f), cy + hy * 0.6f, cz + hz * 0.5f, 0.03f, 0.03f, 0.1f, 200, 200, 210);
            BX(cx + sgn * (hx + 0.02f), cy + hy + 0.15f, cz + hz * 0.8f, 0.03f, 0.05f, 0.08f, 40, 40, 50);
        }
        break;
    case K_TRUNK:
        BP(cx, cy, cz, hx, hy, hz, CR, CG, CB);
        break;
    case K_BUMPER:
        BP(cx, cy, cz, hx, hy, hz, 110, 110, 120);
        if (cz > 6.0f) BX(cx, cy, cz + hz + 0.01f, hx * 0.45f, hy * 0.35f, 0.01f, 30, 30, 35);
        else BX(cx, cy, cz - hz - 0.01f, hx * 0.25f, hy * 0.5f, 0.01f, 240, 240, 240);
        break;
    case K_ENGINE:
        BP(cx, cy, cz, hx, hy, hz, 120, 120, 130);
        for (int k = 0; k < 4; k++) BP(cx, cy + hy + 0.02f, cz - hz * 0.7f + k * hz * 0.47f, hx * 0.3f, 0.05f, 0.06f, 80, 80, 85);
        BP(cx + hx * 0.6f, cy + hy * 0.25f, cz, 0.05f, hy * 0.5f, hz * 0.75f, 200, 60, 40);
        break;
    default:
        BP(cx, cy, cz, hx, hy, hz, 25, 25, 30);
        BX(cx - hx * 0.5f, cy + hy + 0.04f, cz, 0.03f, 0.03f, 0.03f, 220, 60, 50);
        BX(cx + hx * 0.5f, cy + hy + 0.04f, cz, 0.03f, 0.03f, 0.03f, 60, 60, 70);
        break;
    }
    drawBolts(i, cx, cy, cz, hx, hy, hz);
}

static void drawBody(void) {
    switch (vtype) {
    case V_CAR:
        BX(0, 0.5f, 6, 0.9f, 0.15f, 2.0f, 150, 150, 160);
        BX(0, 0.72f, 4.5f, 0.85f, 0.1f, 0.55f, CR, CG, CB);
        BX(0, 0.75f, 7.8f, 0.85f, 0.1f, 0.2f, CR, CG, CB);
        BX(-0.82f, 0.8f, 7.0f, 0.08f, 0.15f, 0.6f, CR, CG, CB);
        BX( 0.82f, 0.8f, 7.0f, 0.08f, 0.15f, 0.6f, CR, CG, CB);
        for (int k = 0; k < 4; k++) BX((k & 1) ? 0.86f : -0.86f, 1.2f, (k & 2) ? 6.4f : 5.0f, 0.05f, 0.4f, 0.05f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
        BX(0, 1.62f, 5.7f, 0.92f, 0.04f, 0.78f, CR, CG, CB);
        BX(-0.62f, 0.78f, 8.02f, 0.14f, 0.08f, 0.03f, 255, 240, 170);
        BX( 0.62f, 0.78f, 8.02f, 0.14f, 0.08f, 0.03f, 255, 240, 170);
        BX(-0.65f, 0.78f, 3.98f, 0.14f, 0.07f, 0.03f, 220, 30, 30);
        BX( 0.65f, 0.78f, 3.98f, 0.14f, 0.07f, 0.03f, 220, 30, 30);
        BX(-0.4f, 0.78f, 5.4f, 0.28f, 0.12f, 0.25f, 30, 30, 35);
        BX( 0.4f, 0.78f, 5.4f, 0.28f, 0.12f, 0.25f, 30, 30, 35);
        BX(-0.4f, 1.1f, 5.15f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
        BX( 0.4f, 1.1f, 5.15f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
        BX(0, 0.95f, 6.25f, 0.8f, 0.14f, 0.1f, 45, 45, 50);
        BX(-0.4f, 1.1f, 6.05f, 0.14f, 0.14f, 0.02f, 20, 20, 20);
        BX(0, 0.8f, 5.75f, 0.08f, 0.1f, 0.35f, 55, 55, 60);
        break;
    case V_FUSCA:
        BX(0, 0.5f, 6, 0.85f, 0.15f, 1.85f, 150, 150, 160);
        BX(0, 0.78f, 6.1f, 0.8f, 0.13f, 1.6f, CR, CG, CB);
        BX(0, 1.45f, 5.95f, 0.7f, 0.04f, 0.6f, CR, CG, CB);
        for (int k = 0; k < 4; k++) BX((k & 1) ? 0.72f : -0.72f, 1.15f, (k & 2) ? 6.4f : 5.5f, 0.04f, 0.3f, 0.04f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
        BX(-1.0f, 0.62f, 4.7f, 0.18f, 0.1f, 0.38f, CR, CG, CB);
        BX( 1.0f, 0.62f, 4.7f, 0.18f, 0.1f, 0.38f, CR, CG, CB);
        BX(-1.0f, 0.62f, 7.3f, 0.18f, 0.1f, 0.38f, CR, CG, CB);
        BX( 1.0f, 0.62f, 7.3f, 0.18f, 0.1f, 0.38f, CR, CG, CB);
        BX(-0.55f, 0.85f, 8.0f, 0.1f, 0.1f, 0.04f, 255, 240, 170);
        BX( 0.55f, 0.85f, 8.0f, 0.1f, 0.1f, 0.04f, 255, 240, 170);
        BX(-0.55f, 0.8f, 3.98f, 0.1f, 0.07f, 0.03f, 220, 30, 30);
        BX( 0.55f, 0.8f, 3.98f, 0.1f, 0.07f, 0.03f, 220, 30, 30);
        BX(-0.35f, 0.78f, 5.6f, 0.25f, 0.12f, 0.2f, 40, 30, 30);
        BX( 0.35f, 0.78f, 5.6f, 0.25f, 0.12f, 0.2f, 40, 30, 30);
        BX(0, 0.95f, 6.5f, 0.7f, 0.1f, 0.08f, 45, 45, 50);
        BX(-0.35f, 1.05f, 6.25f, 0.12f, 0.12f, 0.02f, 20, 20, 20);
        break;
    case V_PICKUP:
        BX(0, 0.55f, 6, 0.95f, 0.18f, 2.6f, 150, 150, 160);
        BX(0, 0.85f, 8.4f, 0.9f, 0.12f, 0.3f, CR, CG, CB);
        BX(0, 0.78f, 4.5f, 0.9f, 0.04f, 0.9f, 60, 60, 65);
        BX(-0.92f, 1.05f, 4.5f, 0.04f, 0.27f, 0.9f, CR, CG, CB);
        BX( 0.92f, 1.05f, 4.5f, 0.04f, 0.27f, 0.9f, CR, CG, CB);
        BX(0, 1.05f, 5.4f, 0.9f, 0.27f, 0.04f, CR, CG, CB);
        BX(0, 0.9f, 3.6f, 0.9f, 0.2f, 0.04f, CR, CG, CB);
        for (int k = 0; k < 4; k++) BX((k & 1) ? 0.93f : -0.93f, 1.45f, (k & 2) ? 6.85f : 5.7f, 0.05f, 0.4f, 0.05f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
        BX(0, 1.88f, 6.28f, 0.95f, 0.04f, 0.68f, CR, CG, CB);
        BX(-0.62f, 0.9f, 8.72f, 0.14f, 0.08f, 0.03f, 255, 240, 170);
        BX( 0.62f, 0.9f, 8.72f, 0.14f, 0.08f, 0.03f, 255, 240, 170);
        BX(-0.4f, 1.0f, 6.0f, 0.28f, 0.12f, 0.25f, 30, 30, 35);
        BX( 0.4f, 1.0f, 6.0f, 0.28f, 0.12f, 0.25f, 30, 30, 35);
        BX(-0.4f, 1.35f, 5.75f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
        BX( 0.4f, 1.35f, 5.75f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
        BX(0, 1.2f, 6.85f, 0.85f, 0.14f, 0.08f, 45, 45, 50);
        break;
    case V_BUS:
        BX(0, 0.6f, 6, 1.4f, 0.2f, 3.6f, 150, 150, 160);
        BX(0, 2.4f, 6, 1.45f, 0.05f, 3.65f, CR, CG, CB);
        BX(0, 1.45f, 2.45f, 1.4f, 0.8f, 0.04f, CR, CG, CB);
        BX(0, 1.0f, 6.0f, 1.42f, 0.2f, 3.55f, CR, CG, CB);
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
        BX(-0.8f, 0.8f, 9.78f, 0.14f, 0.08f, 0.03f, 255, 240, 170);
        BX( 0.8f, 0.8f, 9.78f, 0.14f, 0.08f, 0.03f, 255, 240, 170);
        break;
    case V_TRUCK:
        BX(0, 0.7f, 6, 1.1f, 0.2f, 4.2f, 150, 150, 160);
        BX(0, 1.25f, 8.7f, 1.1f, 0.35f, 0.6f, CR, CG, CB);
        for (int k = 0; k < 4; k++) BX((k & 1) ? 1.08f : -1.08f, 1.9f, (k & 2) ? 8.6f : 7.7f, 0.05f, 0.4f, 0.05f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
        BX(0, 2.3f, 8.15f, 1.1f, 0.04f, 0.6f, CR, CG, CB);
        BX(-1.18f, 1.6f, 4.9f, 0.04f, 0.9f, 2.9f, 200, 200, 210);
        BX( 1.18f, 1.6f, 4.9f, 0.04f, 0.9f, 2.9f, 200, 200, 210);
        BX(0, 2.5f, 4.9f, 1.2f, 0.04f, 2.9f, 200, 200, 210);
        BX(0, 1.6f, 7.8f, 1.2f, 0.9f, 0.04f, 200, 200, 210);
        BX(-0.4f, 1.3f, 8.2f, 0.3f, 0.12f, 0.25f, 30, 30, 35);
        BX( 0.4f, 1.3f, 8.2f, 0.3f, 0.12f, 0.25f, 30, 30, 35);
        BX(0, 1.5f, 9.05f, 1.0f, 0.14f, 0.08f, 45, 45, 50);
        BX(-0.7f, 1.0f, 10.38f, 0.14f, 0.08f, 0.03f, 255, 240, 170);
        BX( 0.7f, 1.0f, 10.38f, 0.14f, 0.08f, 0.03f, 255, 240, 170);
        break;
    default: // moto
        BX(0, 0.6f, 6.0f, 0.05f, 0.15f, 0.9f, 120, 120, 130);
        BX(0, 1.0f, 6.3f, 0.18f, 0.12f, 0.35f, CR, CG, CB);
        BX(0, 0.95f, 5.4f, 0.15f, 0.05f, 0.4f, 30, 30, 35);
        BX(0, 0.7f, 7.0f, 0.04f, 0.35f, 0.04f, 160, 160, 170);
        BX(0, 1.1f, 7.0f, 0.35f, 0.03f, 0.04f, 60, 60, 65);
        BX(0, 0.95f, 7.3f, 0.1f, 0.1f, 0.05f, 255, 240, 170);
        BX(0, 0.9f, 4.45f, 0.08f, 0.04f, 0.03f, 220, 30, 30);
        BX(0, 0.45f, 5.0f, 0.04f, 0.04f, 0.45f, 110, 110, 120);
        BX(0.25f, 0.4f, 5.0f, 0.05f, 0.05f, 0.6f, 170, 170, 180);
        break;
    }
}

static void drawVehicle(void) {
    drawBody();
    for (int i = 0; i < NP; i++) drawPart(i);
}

// ================= Maos e ferramentas =================
static void drawHands(float bob, float ext, int tool) {
    float u = bob, d = ext;
    BC(0.34f, -0.50f + u, 0.55f + d, 0.09f, 0.09f, 0.22f, 60, 90, 200);
    BC(0.32f, -0.42f + u, 0.72f + d, 0.065f, 0.065f, 0.15f, 224, 172, 140);
    BC(0.30f, -0.36f + u, 0.95f + d, 0.07f, 0.05f, 0.09f, 224, 172, 140);
    if (tool == 0) {        // chave Philips
        BC(0.30f, -0.31f + u, 1.02f + d, 0.03f, 0.03f, 0.12f, 220, 50, 40);
        BC(0.30f, -0.31f + u, 1.24f + d, 0.01f, 0.01f, 0.12f, 180, 180, 190);
        BC(0.30f, -0.31f + u, 1.37f + d, 0.012f, 0.012f, 0.012f, 90, 90, 100);
    } else if (tool == 1) { // chave de roda (cruz)
        BC(0.30f, -0.30f + u, 1.05f + d, 0.015f, 0.015f, 0.3f, 170, 170, 185);
        BC(0.30f, -0.29f + u, 1.37f + d, 0.04f, 0.04f, 0.03f, 120, 120, 130);
        BC(0.30f, -0.29f + u, 1.25f + d, 0.12f, 0.015f, 0.015f, 170, 170, 185);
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

// ================= Mira =================
static int aim(void) {
    int best = -1;
    float bs = 40.0f;
    for (int i = 0; i < NP; i++) {
        if (hidden(i)) continue;
        float cx, cy, cz, hx, hy, hz, s, u, d;
        partBox(i, &cx, &cy, &cz, &hx, &hy, &hz);
        tr(cx, cy, cz, &s, &u, &d);
        if (d < 0.3f || d > 5.5f) continue;
        float sx = s / d * FOC, sy = u / d * FOC;
        float r = fmaxf(hx, fmaxf(hy, hz)) / d * FOC;
        float sc = sqrtf(sx * sx + sy * sy) - r;
        if (sc < bs) { bs = sc; best = i; }
    }
    return best;
}

// ================= Trabalhos (clientes) =================
typedef struct {
    const char *name, *who;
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
    while (c < want) { int k = rand() % NP; if (P[k].st == 0) { P[k].st = 1; c++; } }
}

static void showVehicle(int type, int r, int g, int b) {
    buildVehicle(type);
    CR = r; CG = g; CB = b;
    resetParts();
}

// ================= Interface =================
static void endframe(void) {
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

static int titleType = -1;
static void screenTitle(int menu, unsigned frame) {
    int t = (int)((frame / 480) % NV);
    if (t != titleType) { titleType = t; showVehicle(t, VCOL[t][0], VCOL[t][1], VCOL[t][2]); }
    orbitCam(frame * 0.012f, (VZ1 - VZ0) * 0.55f + 3.5f, -0.42f, -0.12f);
    gsKit_clear(gs, COL(25, 28, 45));
    room();
    flush(0);
    drawVehicle();
    flush(1);
    // metade esquerda: menu
    panel(14, 14, 290, H - 28);
    ptext(34, 40, "OFICINA", 5, COL(255, 230, 0));
    ptext(34, 84, "PS2", 5, WHITE);
    rect(34, 128, 284, 132, COL(230, 180, 30));
    static const char *it[4] = {"COMECAR", "TUTORIAL", "LOJA DE PECAS", "CONTROLE"};
    for (int i = 0; i < 4; i++) {
        int y = 150 + i * 46;
        if (i == menu) { rect(28, y - 6, 290, y + 32, COL(70, 90, 160)); ptext(36, y, ">", 3, COL(255, 230, 0)); }
        ptext(66, y, it[i], 3, i == menu ? COL(255, 230, 0) : WHITE);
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
        {"BOLINHA ABRE E FECHA O CAPO,", "O PORTA-MALAS E AS PORTAS.", "MOTOR E BATERIA FICAM ESCONDIDOS", "ATE VOCE ABRIR O CAPO."},
        {"L1 E R1 TROCAM DE CHAVE.", "PHILIPS: CAPO, PORTAS, PARACHOQUES", "CHAVE DE RODA: RODAS", "CATRACA: MOTOR E BATERIA"},
        {"X AFROUXA UM PARAFUSO.", "TUDO SOLTO? X TIRA A PECA.", "PARA APERTAR: SEGURE QUADRADO", "E GIRE O ANALOGICO DIREITO."},
        {"SELECT ABRE A LOJA DE PECAS.", "COMPRE A PECA DO SEU VEICULO.", "COM A PECA NO ESTOQUE, MIRE NO", "ESPACO VAZIO E APERTE BOLINHA."},
        {"MIRE NO RADIO E APERTE BOLINHA.", "QUADRADO NO RADIO: OUTRA MUSICA.", "R3 E L3 TAMBEM FUNCIONAM.", "TRIANGULO MELHORA A OFICINA."}};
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

static void screenList(int lsel, int cur, int msgt, int money, int level) {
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
    gsKit_clear(gs, COL(25, 28, 45));
    room();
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
    for (int i = 0; i < SN; i++) {
        int y = 94 + i * 26;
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
    ptext(24, 362, "SE O PONTO NAO MEXE, O ANALOGICO NAO ESTA CHEGANDO.", 1, COL(200, 200, 215));
    ptext(24, 376, "NO EMULADOR, MAPEIE A MANETE NAS CONFIGURACOES DELE.", 1, COL(200, 200, 215));
    hintbar("ST=+|SE=VOLTAR");
    endframe();
}

// ================= Main =================
static float ax(int v) {
    float f = (v - 128) / 128.0f;
    return (fabsf(f) < 0.2f) ? 0.0f : f;
}

static int toolsfx(int t) { return t == 0 ? SFX_PHILIPS : t == 1 ? SFX_WHEEL : SFX_RATCHET; }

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

int main(void) {
    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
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

    gs = gsKit_init_global();
    gs->PSM = GS_PSM_CT24;
    gs->ZBuffering = GS_SETTING_OFF;
    gs->DoubleBuffering = GS_SETTING_ON;
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC, D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);

    int state = S_TITLE, menu = 0, lsel = 0, cur = -1, msgt = 0;
    int shtab = 0, shsel = 0, shopback = S_TITLE, tpage = 0, talkJob = 0, talkT = 0;
    int money = 1000, level = 0, act = 0, haveAng = 0, tool = 0, warn = 0, warnk = 0, tq = 0;
    float lastAng = 0, prog = 0, stickx = 0, sticky = 0;
    unsigned prev = 0, frame = 0;
    srand(1234);
    buildVehicle(V_CAR);
    resetParts();

    for (;;) {
        frame++;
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
        if (hit & PAD_R3) radio_toggle();
        if (hit & PAD_L3) radio_next();

        if (state == S_TITLE) {
            if (mh & PAD_UP)   { menu = (menu + 3) % 4; sfx(SFX_BLIP); }
            if (mh & PAD_DOWN) { menu = (menu + 1) % 4; sfx(SFX_BLIP); }
            if (hit & PAD_CROSS) {
                sfx(SFX_CLICK);
                if (menu == 0) state = S_LIST;
                else if (menu == 1) { tpage = 0; state = S_TUTO; }
                else if (menu == 2) { shopback = S_TITLE; shtab = 0; shsel = 0; shopBuild(shtab); state = S_SHOP; }
                else state = S_TEST;
            }
            screenTitle(menu, frame);
            continue;
        }
        if (state == S_TEST) {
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
            if (hit & PAD_SELECT) { shopback = S_LIST; shtab = vtype; shsel = 0; shopBuild(shtab); state = S_SHOP; continue; }
            if (mh & PAD_UP)   { lsel = (lsel + NJ - 1) % NJ; sfx(SFX_BLIP); }
            if (mh & PAD_DOWN) { lsel = (lsel + 1) % NJ; sfx(SFX_BLIP); }
            if ((hit & PAD_CROSS) && !J[lsel].done) {
                talkJob = lsel; talkT = 0; cur = -1;
                showVehicle(J[lsel].type, J[lsel].r, J[lsel].g, J[lsel].b);
                state = S_TALK;
                sfx(SFX_CLICK);
            }
            if (hit & PAD_CIRCLE) state = (cur >= 0) ? S_GAME : S_TITLE;
            if (msgt > 0) msgt--;
            screenList(lsel, cur, msgt, money, level);
            continue;
        }
        if (state == S_TALK) {
            talkT++;
            int total = (int)(strlen(J[talkJob].l1) + strlen(J[talkJob].l2));
            if (hit & PAD_CROSS) {
                if (talkT / 2 < total) talkT = total * 2;
                else {
                    startjob(talkJob);
                    cur = talkJob;
                    camx = 0; camz = -2; yaw = 0; pitch = 0; setcam();
                    haveAng = 0; prog = 0; tool = 0;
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
        if (hit & PAD_START) { state = S_LIST; continue; }
        if (hit & PAD_SELECT) { shopback = S_GAME; shtab = vtype; shsel = 0; shopBuild(shtab); state = S_SHOP; continue; }
        if (hit & PAD_R1) { tool = (tool + 1) % 3; sfx(SFX_CLICK); }
        if (hit & PAD_L1) { tool = (tool + 2) % 3; sfx(SFX_CLICK); }

        setcam();
        int sel = aim();
        int radioAim = (sel < 0) ? aimRadio() : 0;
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
        if (radioAim) { // radio da oficina
            if (hit & PAD_CIRCLE) { radio_toggle(); sfx(SFX_CLICK); }
            if (hit & PAD_SQUARE) { radio_next(); sfx(SFX_CLICK); }
        }
        if ((hit & PAD_TRIANGLE) && level < 3 && money >= 300 * (level + 1)) {
            money -= 300 * (level + 1);
            level++;
            sfx(SFX_BUY);
        }

        // Pronto: tudo instalado, bom, apertado e fechado
        int left = 0;
        for (int i = 0; i < NP; i++) if (P[i].st != 0 || P[i].tight != P[i].nb || P[i].open) left++;
        if (left == 0 && cur >= 0) {
            money += J[cur].pay + 200 * level;
            J[cur].done = 1;
            int all = 1;
            for (int i = 0; i < NJ; i++) if (!J[i].done) all = 0;
            if (all) for (int i = 0; i < NJ; i++) J[i].done = 0;
            cur = -1;
            msgt = 240;
            state = S_LIST;
            sfx(SFX_BELL);
            continue;
        }

        // ---- Desenho 3D ----
        gsKit_clear(gs, COL(30, 30, 45));
        room();
        flush(0);
        roomLines();
        drawVehicle();
        drawUpgrades(level);
        drawRadio(frame);
        flush(1);
        if (sel >= 0) {
            float cx, cy, cz, hx, hy, hz;
            partBox(sel, &cx, &cy, &cz, &hx, &hy, &hz);
            wirebox(cx, cy, cz, hx + 0.03f, hy + 0.03f, hz + 0.03f, COL(255, 230, 0));
        }
        if (radioAim) wirebox(RDX, RDY, RDZ, 0.2f, 0.25f, 0.5f, COL(255, 230, 0));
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
        sprintf(buf, "%s  FALTAM %d", cur >= 0 ? J[cur].name : "-", left);
        ptext(20, 42, buf, 1, WHITE);
        sprintf(buf, "OFICINA NIVEL %d", level);
        ptext(20, 54, buf, 1, COL(120, 200, 255));
        panel(W - 244, 6, 236, 64);
        sprintf(buf, "CHAVE: %s", TN[tool]);
        ptext(W - 232, 14, buf, 1, COL(255, 230, 0));
        sprintf(buf, "RADIO: %s", radio_state() ? "LIGADO" : "DESLIGADO");
        ptext(W - 232, 30, buf, 1, WHITE);
        if (radio_state()) { sprintf(buf, "MUSICA %d", radio_song()); ptext(W - 232, 46, buf, 1, COL(180, 200, 255)); }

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
        if (sel >= 0) {
            Part *p = &P[sel];
            if (p->st != 2 && p->tight < p->nb) {
                if (tool != KTOOL[p->kind]) {
                    sprintf(buf, "TROQUE A CHAVE (L1/R1): %s", TN[KTOOL[p->kind]]);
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
        hintbar("X=AFROUXAR|Q=APERTAR|O=ABRIR/INSTALAR|L1=CHAVE|R1=CHAVE|SE=LOJA");
        endframe();
    }
    return 0;
}
