// Oficina PS2 v3 - analogicos, menu, lista de carros, parafusos e texturas procedurais
// (PS2SDK + gsKit, 3D em software com faces preenchidas)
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

#define W 640
#define H 448
#define FOC 320.0f
#define NEAR 0.15f
#define EYE 1.6f
#define GA 2.25f
#define GB 1.95f
#define MAXF 1800
#define COL(r, g, b) GS_SETREG_RGBAQ((r), (g), (b), 0x80, 0x00)
#define MORT COL(200, 185, 165)
#define HITCAR(x, z) ((x) > -1.3f && (x) < 1.3f && (z) > 3.6f && (z) < 8.4f)

// manete de Xbox 360 com fio (driver proprio, ver x360.c e x360pad.c)
int x360_init(void);
int x360_read(unsigned *pad, int *lx, int *ly, int *rx, int *ry);

enum { S_TITLE, S_HELP, S_LIST, S_GAME, S_SHOP };

static GSGLOBAL *gs;
static char padBuf[256] __attribute__((aligned(64)));
static float camx = 0, camz = -2, yaw = 0, pitch = 0;
static float gfx = 0, gfz = 1, gsp = 0, gcp = 1;
static int prims = 0;
static int CR = 60, CG = 90, CB = 200; // cor da lataria do carro atual

// ---------- Envio de primitivas ----------
static void tick(void) {
    if (++prims >= 250) { gsKit_queue_exec(gs); prims = 0; }
}
static void rect(int x1, int y1, int x2, int y2, u64 c) { gsKit_prim_sprite(gs, x1, y1, x2, y2, 1, c); tick(); }

// ---------- Fonte de pixels 5x7 (texto na tela) ----------
static const char FCH[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:-./>+!$ ";
static const unsigned char FONT[45][7] = {
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // A B
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}, // C D
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // E F
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // G H
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, // I J
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // K L
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, {0x11,0x11,0x19,0x15,0x13,0x11,0x11}, // M N
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // O P
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // Q R
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // S T
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // U V
    {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // W X
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // Y Z
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // 0 1
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, // 2 3
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // 4 5
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // 6 7
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // 8 9
    {0x00,0x04,0x00,0x00,0x04,0x00,0x00}, {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, // : -
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, {0x01,0x01,0x02,0x04,0x08,0x10,0x10}, // . /
    {0x08,0x04,0x02,0x01,0x02,0x04,0x08}, {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, // > +
    {0x04,0x04,0x04,0x04,0x04,0x00,0x04}, {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04}, // ! $
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}                                         // espaco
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
static void ptext(int x, int y, const char *s, int sc, u64 c) { // texto com sombra
    text(x + sc, y + sc, s, sc, COL(0, 0, 0));
    text(x, y, s, sc, c);
}
static void ctext(int y, const char *s, int sc, u64 c) { ptext((W - (int)strlen(s) * 6 * sc) / 2, y, s, sc, c); }

// ---------- Camera (yaw + pitch) ----------
static void tr(float x, float y, float z, float *s, float *u, float *d) {
    float dx = x - camx, dz = z - camz, dy = y - EYE;
    float d0 = dx * gfx + dz * gfz;
    *s = dx * gfz - dz * gfx;
    *u = dy * gcp - d0 * gsp;
    *d = d0 * gcp + dy * gsp;
}

// ---------- Faces preenchidas (algoritmo do pintor) ----------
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
    return (da < db) - (da > db); // mais longe primeiro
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

// ---------- Linhas ----------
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

// ---------- Oficina: piso xadrez, paredes de tijolo, portao ----------
static void wall(float x0, float z0, float x1, float z1) {
    for (int k = 0; k < 10; k++) { // fileiras alternando o tom do tijolo
        float y0 = k * 0.4f, y1 = y0 + 0.4f;
        int sh = (k & 1) ? -12 : 0;
        quad(x0, y0, z0, x1, y0, z1, x1, y1, z1, x0, y1, z0, 150 + sh, 70 + sh / 2, 50 + sh / 2);
    }
    quad(x0, 0, z0, x1, 0, z1, x1, 0.25f, z1, x0, 0.25f, z0, 50, 50, 56); // rodape
}

static void room(void) {
    for (int i = 0; i < 8; i++)            // piso de concreto em placas xadrez
        for (int j = 0; j < 8; j++) {
            float x0 = -8 + i * 2, z0 = -4 + j * 2;
            int v = ((i + j) & 1) ? 100 : 114;
            quad(x0, 0, z0, x0 + 2, 0, z0, x0 + 2, 0, z0 + 2, x0, 0, z0 + 2, v, v, v + 6);
        }
    quad(-1.5f, 0.01f, 3.6f, 1.5f, 0.01f, 3.6f, 1.5f, 0.01f, 8.4f, -1.5f, 0.01f, 8.4f, 62, 62, 70); // vaga do carro
    quad(-8, 4, -4, 8, 4, -4, 8, 4, 12, -8, 4, 12, 70, 70, 80); // teto
    wall(-8, 12, 8, 12);
    wall(-8, -4, -8, 12);
    wall(8, -4, 8, 12);
    wall(-8, -4, 8, -4);
    for (int k = 0; k < 4; k++) { // portao em faixas
        float y0 = k * 0.8f, y1 = y0 + 0.8f;
        int v = (k & 1) ? 176 : 192;
        quad(-2.5f, y0, 11.97f, 2.5f, y0, 11.97f, 2.5f, y1, 11.97f, -2.5f, y1, 11.97f, v, v, v + 10);
    }
    for (int i = 0; i < 4; i++) { // janelinhas do portao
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
    u64 y = COL(230, 190, 30); // faixa amarela da vaga
    line3(-1.5f, 0.02f, 3.6f, 1.5f, 0.02f, 3.6f, y);
    line3(-1.5f, 0.02f, 8.4f, 1.5f, 0.02f, 8.4f, y);
    line3(-1.5f, 0.02f, 3.6f, -1.5f, 0.02f, 8.4f, y);
    line3( 1.5f, 0.02f, 3.6f,  1.5f, 0.02f, 8.4f, y);
    for (int k = 1; k <= 3; k++)
        line3(-2.5f, k * 0.8f, 11.96f, 2.5f, k * 0.8f, 11.96f, COL(120, 120, 130));
    line3(-2.5f, 0, 11.96f, -2.5f, 3.2f, 11.96f, COL(60, 60, 70));
    line3( 2.5f, 0, 11.96f,  2.5f, 3.2f, 11.96f, COL(60, 60, 70));
    line3(-2.5f, 3.2f, 11.96f, 2.5f, 3.2f, 11.96f, COL(60, 60, 70));
}

// ---------- Carro, pecas e parafusos ----------
// st: 0 = instalada boa, 1 = instalada quebrada, 2 = removida
typedef struct { float x, y, z, sx, sy, sz; int price; int st; int old; int nb; int tight; } Part;
static Part P[] = {
    {-1.05f, 0.35f, 4.6f, 0.10f, 0.35f, 0.35f, 120, 0, 0, 4, 4}, // 0 roda tras esq
    { 1.05f, 0.35f, 4.6f, 0.10f, 0.35f, 0.35f, 120, 0, 0, 4, 4}, // 1 roda tras dir
    {-1.05f, 0.35f, 7.4f, 0.10f, 0.35f, 0.35f, 120, 0, 0, 4, 4}, // 2 roda frente esq
    { 1.05f, 0.35f, 7.4f, 0.10f, 0.35f, 0.35f, 120, 0, 0, 4, 4}, // 3 roda frente dir
    { 0.00f, 1.00f, 7.0f, 0.80f, 0.06f, 0.60f, 200, 0, 0, 2, 2}, // 4 capo
    {-0.95f, 0.85f, 5.7f, 0.05f, 0.30f, 0.50f, 150, 0, 0, 2, 2}, // 5 porta esq
    { 0.95f, 0.85f, 5.7f, 0.05f, 0.30f, 0.50f, 150, 0, 0, 2, 2}, // 6 porta dir
    { 0.00f, 0.60f, 8.1f, 0.80f, 0.15f, 0.08f, 100, 0, 0, 2, 2}, // 7 parachoque frente
    { 0.00f, 0.60f, 3.9f, 0.80f, 0.15f, 0.08f, 100, 0, 0, 2, 2}, // 8 parachoque tras
    { 0.00f, 0.80f, 7.0f, 0.40f, 0.20f, 0.40f, 500, 0, 0, 4, 4}, // 9 motor
    { 0.50f, 0.80f, 7.5f, 0.15f, 0.12f, 0.15f,  80, 0, 0, 2, 2}, // 10 bateria
};
#define NP ((int)(sizeof(P) / sizeof(P[0])))
static const char *PN[11] = {"RODA TRAS ESQ", "RODA TRAS DIR", "RODA FRENTE ESQ", "RODA FRENTE DIR", "CAPO",
                             "PORTA ESQ", "PORTA DIR", "PARACHOQUE FRENTE", "PARACHOQUE TRAS", "MOTOR", "BATERIA"};
static int inv[11]; // pecas compradas na loja
static int pprice(int i, int level) { return P[i].price * (10 - level) / 10; }

// lista de carros para consertar
typedef struct { const char *name; int r, g, b; int nb; int pay; int done; } Job;
static Job J[5] = {
    {"HATCH VERDE",       60, 170,  90, 2,  400, 0},
    {"SEDAN PRATA",      170, 170, 185, 3,  600, 0},
    {"PICAPE VERMELHA",  200,  50,  45, 4,  800, 0},
    {"CUPE AMARELO",     230, 190,  40, 5, 1000, 0},
    {"CAMINHONETE AZUL",  60,  90, 200, 6, 1300, 0},
};

static void startjob(int i) {
    CR = J[i].r; CG = J[i].g; CB = J[i].b;
    for (int k = 0; k < NP; k++) { P[k].st = 0; P[k].old = 0; P[k].tight = P[k].nb; }
    int c = 0;
    while (c < J[i].nb) { int k = rand() % NP; if (P[k].st == 0) { P[k].st = 1; c++; } }
}

#define BP(cx, cy, cz, hx, hy, hz, r, g, b) \
    boxf(cx, cy, cz, hx, hy, hz, bad ? 170 : (r), bad ? 50 : (g), bad ? 40 : (b), 0)

static void drawBolts(int i) {
    Part *p = &P[i];
    float sgn = (p->x > 0) ? 1.0f : -1.0f;
    for (int k = 0; k < p->nb; k++) {
        int loose = (k >= p->tight);
        float o = loose ? 0.045f : 0.0f; // parafuso solto sai para fora
        float x = p->x, y = p->y, z = p->z;
        if (i < 4)       { x = p->x + sgn * (0.13f + o); y = p->y + ((k & 1) ? 0.1f : -0.1f); z = p->z + ((k & 2) ? 0.1f : -0.1f); }
        else if (i == 4) { x = k ? 0.6f : -0.6f; y = p->y + 0.07f + o; z = p->z - 0.5f; }
        else if (i < 7)  { x = p->x + sgn * (0.06f + o); y = p->y + (k ? 0.2f : -0.2f); z = p->z - 0.45f; }
        else if (i == 7) { x = k ? 0.6f : -0.6f; z = p->z + 0.09f + o; }
        else if (i == 8) { x = k ? 0.6f : -0.6f; z = p->z - 0.09f - o; }
        else if (i == 9) { x = p->x + ((k & 1) ? 0.33f : -0.33f); y = p->y + 0.2f + o; z = p->z + ((k & 2) ? 0.33f : -0.33f); }
        else             { x = p->x + (k ? 0.12f : -0.12f); y = p->y + 0.14f + o; }
        if (loose) boxf(x, y, z, 0.025f, 0.025f, 0.025f, 240, 170, 30, 0);
        else       boxf(x, y, z, 0.025f, 0.025f, 0.025f, 190, 190, 200, 0);
    }
}

static void drawPart(int i) {
    Part *p = &P[i];
    if (p->st == 2) return;
    if ((i == 9 || i == 10) && P[4].st != 2) return; // escondidos pelo capo
    int bad = (p->st == 1);
    float sgn = (p->x > 0) ? 1.0f : -1.0f;
    switch (i) {
    case 0: case 1: case 2: case 3:
        BP(p->x, p->y, p->z, p->sx, p->sy, p->sz, 35, 35, 38);                  // pneu
        BX(p->x + sgn * 0.02f, p->y, p->z + 0.36f, 0.1f, 0.3f, 0.01f, 25, 25, 28); // faixa de rodagem
        BX(p->x + sgn * 0.02f, p->y, p->z - 0.36f, 0.1f, 0.3f, 0.01f, 25, 25, 28);
        BP(p->x + sgn * 0.09f, p->y, p->z, 0.04f, 0.18f, 0.18f, 190, 190, 200);  // calota
        BX(p->x + sgn * 0.12f, p->y, p->z, 0.02f, 0.04f, 0.04f, 90, 90, 95);
        break;
    case 4:
        BP(p->x, p->y, p->z, p->sx, p->sy, p->sz, CR, CG, CB);                  // capo
        BP(p->x - 0.3f, p->y + 0.07f, p->z, 0.12f, 0.02f, 0.3f, CR * 2 / 3, CG * 2 / 3, CB * 2 / 3); // entradas de ar
        BP(p->x + 0.3f, p->y + 0.07f, p->z, 0.12f, 0.02f, 0.3f, CR * 2 / 3, CG * 2 / 3, CB * 2 / 3);
        break;
    case 5: case 6:
        BP(p->x, p->y, p->z, p->sx, p->sy, p->sz, CR, CG, CB);                  // porta
        BX(p->x + sgn * 0.07f, p->y + 0.18f, p->z + 0.25f, 0.03f, 0.03f, 0.1f, 200, 200, 210); // macaneta
        BX(p->x + sgn * 0.06f, p->y + 0.24f, p->z - 0.1f, 0.02f, 0.03f, 0.1f, 40, 40, 50);     // retrovisor
        break;
    case 7:
        BP(p->x, p->y, p->z, p->sx, p->sy, p->sz, 110, 110, 120);               // parachoque frente
        BX(0, p->y, p->z + 0.09f, 0.35f, 0.05f, 0.01f, 30, 30, 35);             // grade
        break;
    case 8:
        BP(p->x, p->y, p->z, p->sx, p->sy, p->sz, 110, 110, 120);               // parachoque tras
        BX(0, p->y, p->z - 0.09f, 0.2f, 0.08f, 0.01f, 240, 240, 240);           // placa
        break;
    case 9:
        BP(p->x, p->y, p->z, p->sx, p->sy, p->sz, 120, 120, 130);               // bloco
        for (int k = 0; k < 4; k++)                                             // cilindros
            BP(p->x, p->y + 0.22f, p->z - 0.27f + k * 0.18f, 0.12f, 0.06f, 0.06f, 80, 80, 85);
        BP(p->x + 0.25f, p->y + 0.05f, p->z, 0.05f, 0.1f, 0.3f, 200, 60, 40);   // coletor
        break;
    case 10:
        BP(p->x, p->y, p->z, p->sx, p->sy, p->sz, 25, 25, 30);                  // bateria
        BX(p->x - 0.08f, p->y + 0.14f, p->z, 0.03f, 0.03f, 0.03f, 220, 60, 50);
        BX(p->x + 0.08f, p->y + 0.14f, p->z, 0.03f, 0.03f, 0.03f, 60, 60, 70);
        break;
    }
    drawBolts(i);
}

static void drawCar(void) {
    BX(0, 0.5f, 6, 0.9f, 0.15f, 2.0f, 150, 150, 160);              // chassi
    BX(0, 0.78f, 4.55f, 0.85f, 0.13f, 0.55f, CR, CG, CB);          // porta-malas
    BX(0, 0.75f, 7.8f, 0.85f, 0.1f, 0.2f, CR, CG, CB);             // nariz
    BX(-0.82f, 0.8f, 7.0f, 0.08f, 0.15f, 0.6f, CR, CG, CB);        // paralamas
    BX( 0.82f, 0.8f, 7.0f, 0.08f, 0.15f, 0.6f, CR, CG, CB);
    for (int k = 0; k < 4; k++)                                    // colunas
        BX((k & 1) ? 0.86f : -0.86f, 1.2f, (k & 2) ? 6.4f : 5.0f, 0.05f, 0.4f, 0.05f, CR * 4 / 5, CG * 4 / 5, CB * 4 / 5);
    BX(0, 1.62f, 5.7f, 0.92f, 0.04f, 0.78f, CR, CG, CB);           // teto
    BX(-0.62f, 0.78f, 8.02f, 0.14f, 0.08f, 0.03f, 255, 240, 170);  // farois
    BX( 0.62f, 0.78f, 8.02f, 0.14f, 0.08f, 0.03f, 255, 240, 170);
    BX(-0.65f, 0.78f, 3.98f, 0.14f, 0.07f, 0.03f, 220, 30, 30);    // lanternas
    BX( 0.65f, 0.78f, 3.98f, 0.14f, 0.07f, 0.03f, 220, 30, 30);
    BX(-0.4f, 0.78f, 5.4f, 0.28f, 0.12f, 0.25f, 30, 30, 35);       // interior
    BX( 0.4f, 0.78f, 5.4f, 0.28f, 0.12f, 0.25f, 30, 30, 35);
    BX(-0.4f, 1.1f, 5.15f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
    BX( 0.4f, 1.1f, 5.15f, 0.28f, 0.3f, 0.06f, 30, 30, 35);
    BX(0, 0.95f, 6.25f, 0.8f, 0.14f, 0.1f, 45, 45, 50);
    BX(-0.4f, 1.1f, 6.05f, 0.14f, 0.14f, 0.02f, 20, 20, 20);
    BX(0, 0.8f, 5.75f, 0.08f, 0.1f, 0.35f, 55, 55, 60);
    BX(0, 0.95f, 5.5f, 0.05f, 0.14f, 0.03f, 90, 90, 95);
    for (int i = 0; i < NP; i++) drawPart(i);
}

static void drawUpgrades(int level) {
    for (int k = 0; k < 3; k++) BX(0, 3.9f, 2.0f + k * 4.0f, 1.2f, 0.04f, 0.12f, 255, 255, 230); // lampadas
    if (level >= 1) {
        BX(-1.5f, 0.08f, 6, 0.15f, 0.08f, 2.0f, 220, 180, 30);
        BX( 1.5f, 0.08f, 6, 0.15f, 0.08f, 2.0f, 220, 180, 30);
    }
    if (level >= 2) {
        BX(-6.5f, 0.9f, 10.8f, 1.5f, 0.05f, 0.5f, 150, 110, 60);
        BX(-7.8f, 0.45f, 10.8f, 0.1f, 0.45f, 0.45f, 110, 80, 40);
        BX(-5.2f, 0.45f, 10.8f, 0.1f, 0.45f, 0.45f, 110, 80, 40);
        BX(-7.0f, 0.98f, 10.8f, 0.3f, 0.03f, 0.05f, 170, 170, 180);
        BX(-6.2f, 0.98f, 10.7f, 0.1f, 0.03f, 0.1f, 200, 50, 40);
        BX(-5.7f, 0.98f, 10.9f, 0.15f, 0.03f, 0.04f, 170, 170, 180);
    }
    if (level >= 3) {
        BX(6.5f, 1.0f, 11.4f, 1.0f, 1.0f, 0.5f, 200, 40, 40);
        for (int k = 0; k < 3; k++) {
            BX(6.5f, 0.5f + k * 0.6f, 10.89f, 0.95f, 0.02f, 0.01f, 30, 30, 30);
            BX(6.5f, 0.7f + k * 0.6f, 10.88f, 0.3f, 0.03f, 0.02f, 220, 220, 230);
        }
        BX(6.5f, 0.4f, 2.0f, 0.8f, 0.4f, 0.8f, 200, 40, 40);
        BX(6.5f, 0.85f, 2.0f, 0.3f, 0.03f, 0.05f, 200, 200, 210);
    }
}

static void drawHands(float bob, float ext) {
    float u = bob, d = ext;
    BC(0.34f, -0.50f + u, 0.55f + d, 0.09f, 0.09f, 0.22f, 60, 90, 200);
    BC(0.32f, -0.42f + u, 0.72f + d, 0.065f, 0.065f, 0.15f, 224, 172, 140);
    BC(0.30f, -0.36f + u, 0.95f + d, 0.07f, 0.05f, 0.09f, 224, 172, 140);
    BC(0.30f, -0.30f + u, 1.05f + d, 0.015f, 0.015f, 0.25f, 170, 170, 185);  // chave inglesa
    BC(0.30f, -0.29f + u, 1.33f + d, 0.06f, 0.03f, 0.03f, 170, 170, 185);
    BC(0.30f, -0.29f + u, 1.36f + d, 0.02f, 0.032f, 0.01f, 40, 40, 45);
    BC(-0.34f, -0.50f + u, 0.55f + d, 0.09f, 0.09f, 0.22f, 60, 90, 200);
    BC(-0.32f, -0.42f + u, 0.72f + d, 0.065f, 0.065f, 0.15f, 224, 172, 140);
    BC(-0.30f, -0.36f + u, 0.95f + d, 0.07f, 0.05f, 0.09f, 224, 172, 140);
    BC(-0.30f, -0.28f + u, 1.10f + d, 0.04f, 0.03f, 0.015f, 190, 190, 200);  // chave do carro
    BC(-0.30f, -0.28f + u, 1.22f + d, 0.012f, 0.015f, 0.1f, 230, 190, 60);
}

// ---------- Mira: escolhe a peca que esta no centro da tela ----------
static int aim(void) {
    int best = -1;
    float bs = 40.0f;
    for (int i = 0; i < NP; i++) {
        if ((i == 9 || i == 10) && P[4].st != 2) continue;
        float s, u, d;
        tr(P[i].x, P[i].y, P[i].z, &s, &u, &d);
        if (d < 0.3f || d > 4.5f) continue;
        float sx = s / d * FOC, sy = u / d * FOC;
        float r = fmaxf(P[i].sx, fmaxf(P[i].sy, P[i].sz)) / d * FOC;
        float sc = sqrtf(sx * sx + sy * sy) - r;
        if (sc < bs) { bs = sc; best = i; }
    }
    return best;
}

// ---------- Telas ----------
static void endframe(void) {
    gsKit_queue_exec(gs);
    prims = 0;
    gsKit_sync_flip(gs);
}

static void screenTitle(int menu) {
    gsKit_clear(gs, COL(20, 22, 40));
    rect(0, 120, W, 128, COL(230, 180, 30));
    rect(0, 300, W, 308, COL(230, 180, 30));
    ctext(56, "OFICINA PS2", 5, COL(255, 255, 255));
    ctext(150, "CONSERTE OS CARROS DA CIDADE", 2, COL(180, 200, 255));
    const char *it[3] = {"COMECAR", "LOJA DE PECAS", "COMO JOGAR"};
    for (int i = 0; i < 3; i++) {
        u64 c = (i == menu) ? COL(255, 230, 0) : COL(255, 255, 255);
        if (i == menu) ptext(150, 185 + i * 40, ">", 3, c);
        ctext(185 + i * 40, it[i], 3, c);
    }
    ctext(340, "CIMA/BAIXO ESCOLHE   X CONFIRMA", 1, COL(180, 180, 200));
    endframe();
}

static void screenHelp(void) {
    gsKit_clear(gs, COL(20, 22, 40));
    ctext(24, "COMO JOGAR", 4, COL(255, 230, 0));
    static const char *L[] = {
        "ANALOGICO ESQ: ANDAR", "ANALOGICO DIR: OLHAR", "MIRE NA PECA PARA SELECIONAR",
        "X: AFROUXAR PARAFUSO / TIRAR PECA", "QUADRADO: COLOCAR A PECA VELHA",
        "QUADRADO + GIRAR ANALOGICO DIR: APERTAR", "BOLINHA: INSTALAR PECA DA LOJA",
        "SELECT: LOJA DE PECAS", "TRIANGULO: MELHORAR A OFICINA", "START: LISTA DE CARROS",
        "TIRE O CAPO ANTES DO MOTOR E BATERIA"};
    for (int i = 0; i < 11; i++) ctext(84 + i * 27, L[i], 2, COL(255, 255, 255));
    ctext(400, "O: VOLTAR", 2, COL(180, 200, 255));
    endframe();
}

static void screenList(int lsel, int cur, int msgt, int money, int level) {
    char buf[64];
    gsKit_clear(gs, COL(20, 22, 40));
    ctext(14, "LISTA DE CARROS", 4, COL(255, 230, 0));
    sprintf(buf, "$ %d    OFICINA NIVEL %d", money, level);
    ctext(52, buf, 2, COL(120, 220, 120));
    if (msgt > 0) ctext(76, "CARRO PRONTO! VOCE RECEBEU O PAGAMENTO", 2, COL(255, 255, 255));
    for (int i = 0; i < 5; i++) {
        int y = 104 + i * 58;
        if (i == lsel) rect(30, y - 4, 610, y + 48, COL(40, 50, 90));
        rect(44, y + 4, 84, y + 40, COL(J[i].r, J[i].g, J[i].b));
        ptext(100, y, J[i].name, 3, J[i].done ? COL(130, 130, 130) : COL(255, 255, 255));
        sprintf(buf, "PECAS COM DEFEITO: %d   PAGA: $%d", J[i].nb, J[i].pay);
        ptext(100, y + 28, buf, 2, COL(180, 200, 255));
        if (J[i].done) ptext(540, y + 8, "OK", 3, COL(80, 230, 100));
    }
    ctext(404, cur >= 0 ? "X ESCOLHER   SELECT LOJA   O VOLTAR AO CARRO" : "X ESCOLHER   SELECT LOJA   O VOLTAR", 1, COL(180, 180, 200));
    endframe();
}

static void screenShop(int shsel, int money, int level) {
    char buf[80];
    gsKit_clear(gs, COL(20, 22, 40));
    ctext(12, "LOJA DE PECAS", 4, COL(255, 230, 0));
    sprintf(buf, "$ %d", money);
    ctext(48, buf, 3, COL(120, 220, 120));
    for (int i = 0; i < NP; i++) {
        int y = 84 + i * 28;
        if (i == shsel) rect(30, y - 3, 610, y + 21, COL(40, 50, 90));
        ptext(44, y, PN[i], 2, COL(255, 255, 255));
        sprintf(buf, "$%d", pprice(i, level));
        ptext(380, y, buf, 2, COL(255, 230, 0));
        sprintf(buf, "TEM: %d", inv[i]);
        ptext(500, y, buf, 2, COL(180, 200, 255));
    }
    ctext(404, "X COMPRAR   O VOLTAR", 2, COL(180, 180, 200));
    endframe();
}

// ---------- Main ----------
static float ax(int v) {
    float f = (v - 128) / 128.0f;
    return (fabsf(f) < 0.2f) ? 0.0f : f;
}

int main(void) {
    SifInitRpc(0);
    SifLoadModule("rom0:SIO2MAN", 0, NULL);
    SifLoadModule("rom0:PADMAN", 0, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);
    while (padGetState(0, 0) != PAD_STATE_STABLE && padGetState(0, 0) != PAD_STATE_FINDCTP1) {}
    padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK); // liga os analogicos
    while (padGetReqState(0, 0) == PAD_RSTAT_BUSY) {}
    int xok = x360_init(); // carrega usbd.irx + x360pad.irx

    gs = gsKit_init_global();
    gs->PSM = GS_PSM_CT24;
    gs->ZBuffering = GS_SETTING_OFF;
    gs->DoubleBuffering = GS_SETTING_ON;
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC, D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gs);
    gsKit_mode_switch(gs, GS_ONESHOT);

    int state = S_TITLE, menu = 0, lsel = 0, cur = -1, msgt = 0, shsel = 0, shopback = S_TITLE, warn = 0;
    int money = 1000, level = 0, act = 0, haveAng = 0;
    float lastAng = 0, prog = 0;
    unsigned prev = 0, frame = 0;
    srand(1234);

    for (;;) {
        frame++;
        struct padButtonStatus b;
        unsigned pr = 0;
        int lx = 128, ly = 128, rx = 128, ry = 128;
        if (padGetState(0, 0) == PAD_STATE_STABLE && padRead(0, 0, &b)) {
            pr = 0xffff ^ b.btns;
            lx = b.ljoy_h; ly = b.ljoy_v; rx = b.rjoy_h; ry = b.rjoy_v;
        }
        if (xok) { // manete de Xbox 360 por USB: soma botoes e usa os analogicos dela se mexerem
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
        prims = 0;

        if (state == S_TITLE) {
            if (hit & PAD_UP)   menu = (menu + 2) % 3;
            if (hit & PAD_DOWN) menu = (menu + 1) % 3;
            if (hit & PAD_CROSS) {
                if (menu == 0) state = S_LIST;
                else if (menu == 1) { shopback = S_TITLE; state = S_SHOP; }
                else state = S_HELP;
            }
            screenTitle(menu);
            continue;
        }
        if (state == S_HELP) {
            if (hit & (PAD_CIRCLE | PAD_CROSS)) state = S_TITLE;
            screenHelp();
            continue;
        }
        if (state == S_SHOP) {
            if (hit & PAD_UP)   shsel = (shsel + NP - 1) % NP;
            if (hit & PAD_DOWN) shsel = (shsel + 1) % NP;
            if ((hit & PAD_CROSS) && money >= pprice(shsel, level) && inv[shsel] < 9) {
                money -= pprice(shsel, level);
                inv[shsel]++;
            }
            if (hit & PAD_CIRCLE) state = shopback;
            screenShop(shsel, money, level);
            continue;
        }
        if (state == S_LIST) {
            if (hit & PAD_SELECT) { shopback = S_LIST; state = S_SHOP; continue; }
            if (hit & PAD_UP)   lsel = (lsel + 4) % 5;
            if (hit & PAD_DOWN) lsel = (lsel + 1) % 5;
            if ((hit & PAD_CROSS) && !J[lsel].done) {
                startjob(lsel);
                cur = lsel;
                camx = 0; camz = -2; yaw = 0; pitch = 0;
                gfx = 0; gfz = 1; gsp = 0; gcp = 1;
                state = S_GAME;
            }
            if (hit & PAD_CIRCLE) state = (cur >= 0) ? S_GAME : S_TITLE;
            if (msgt > 0) msgt--;
            screenList(lsel, cur, msgt, money, level);
            continue;
        }

        // ================= JOGO =================
        if (hit & PAD_START) { state = S_LIST; continue; }

        if (hit & PAD_SELECT) { shopback = S_GAME; state = S_SHOP; continue; }

        // Mira e aperto de parafuso (segure quadrado e gire o analogico direito)
        int sel = aim();
        int tighten = 0;
        if (sel >= 0 && (pr & PAD_SQUARE) && P[sel].st != 2 && P[sel].tight < P[sel].nb) tighten = 1;
        if (tighten) {
            float sx = (rx - 128) / 128.0f, sy = (128 - ry) / 128.0f;
            if (sqrtf(sx * sx + sy * sy) > 0.6f) {
                float a = atan2f(sy, sx);
                if (haveAng) {
                    float dd = a - lastAng;
                    while (dd > 3.14159f) dd -= 6.28318f;
                    while (dd < -3.14159f) dd += 6.28318f;
                    if (dd < 0) prog += -dd; // so conta o sentido horario
                }
                lastAng = a;
                haveAng = 1;
            } else haveAng = 0;
            if (prog >= 6.28318f) { P[sel].tight++; prog = 0; haveAng = 0; act = 12; }
        } else { prog = 0; haveAng = 0; }

        // Olhar: analogico direito (parado enquanto aperta parafuso)
        if (!tighten) {
            yaw += ax(rx) * 0.05f + ((pr & PAD_R1) ? 0.04f : 0.0f) - ((pr & PAD_L1) ? 0.04f : 0.0f);
            pitch -= ax(ry) * 0.04f;
        }
        if (pitch > 1.0f) pitch = 1.0f;
        if (pitch < -1.0f) pitch = -1.0f;
        gfx = sinf(yaw); gfz = cosf(yaw);
        gsp = sinf(pitch); gcp = cosf(pitch);

        // Andar: analogico esquerdo (direcional tambem anda)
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
        if (HITCAR(camx, camz)) {
            if (!HITCAR(camx, oz)) camz = oz;
            else if (!HITCAR(ox, camz)) camx = ox;
            else { camx = ox; camz = oz; }
        }
        float moved = fabsf(camx - ox) + fabsf(camz - oz);

        // Interacao com a peca mirada
        if (warn > 0) warn--;
        if (sel >= 0) {
            Part *p = &P[sel];
            if (hit & PAD_CROSS) { // afrouxar parafuso; sem parafusos presos, tira a peca
                if (p->st != 2) {
                    if (p->tight > 0) p->tight--;
                    else { p->old = p->st; p->st = 2; }
                    act = 12;
                }
            }
            if ((hit & PAD_SQUARE) && p->st == 2) { p->st = p->old; p->tight = 0; act = 12; } // peca velha de volta
            if ((hit & PAD_CIRCLE) && p->st == 2) { // instalar peca comprada na loja
                if (inv[sel] > 0) { inv[sel]--; p->st = 0; p->tight = 0; act = 12; }
                else warn = 120;
            }
        }
        if ((hit & PAD_TRIANGLE) && level < 3 && money >= 300 * (level + 1)) {
            money -= 300 * (level + 1);
            level++;
        }

        // Carro pronto: tudo instalado, bom e com os parafusos apertados
        int left = 0;
        for (int i = 0; i < NP; i++) if (P[i].st != 0 || P[i].tight != P[i].nb) left++;
        if (left == 0 && cur >= 0) {
            money += J[cur].pay + 200 * level;
            J[cur].done = 1;
            int all = 1;
            for (int i = 0; i < 5; i++) if (!J[i].done) all = 0;
            if (all) for (int i = 0; i < 5; i++) J[i].done = 0; // nova rodada
            cur = -1;
            msgt = 240;
            state = S_LIST;
            continue;
        }

        // ---- Desenho 3D ----
        gsKit_clear(gs, COL(30, 30, 45));
        room();
        flush(0);
        roomLines();
        drawCar();
        drawUpgrades(level);
        flush(1);
        if (sel >= 0) {
            Part *p = &P[sel];
            wirebox(p->x, p->y, p->z, p->sx + 0.03f, p->sy + 0.03f, p->sz + 0.03f, COL(255, 230, 0));
        }
        float bob = (moved > 0.0f) ? sinf(frame * 0.3f) * 0.012f : 0.0f;
        float ext = 0.0f;
        if (act > 0) { ext = sinf(act / 12.0f * 3.14159f) * 0.25f; act--; }
        drawHands(bob, ext);
        flush(1);

        // ---- HUD ----
        char buf[96];
        rect(W / 2 - 8, H / 2 - 1, W / 2 + 8, H / 2 + 1, COL(255, 255, 255)); // mira
        rect(W / 2 - 1, H / 2 - 8, W / 2 + 1, H / 2 + 8, COL(255, 255, 255));
        sprintf(buf, "$ %d", money);
        ptext(14, 12, buf, 3, COL(255, 230, 0));
        sprintf(buf, "%s  FALTAM %d", cur >= 0 ? J[cur].name : "-", left);
        ptext(14, 44, buf, 2, COL(255, 255, 255));
        if (level < 3) sprintf(buf, "TRIANGULO: OFICINA NIVEL %d  $%d", level + 1, 300 * (level + 1));
        else sprintf(buf, "OFICINA NO NIVEL MAXIMO");
        ptext(14, 68, buf, 1, COL(120, 200, 255));
        if (warn > 0) ctext(250, "SEM PECA - COMPRE NA LOJA (SELECT)", 2, COL(255, 90, 70));
        if (sel >= 0) {
            Part *p = &P[sel];
            if (p->st != 2 && p->tight < p->nb) {
                ctext(278, "APERTAR PARAFUSO", 2, COL(255, 230, 0));
                ctext(300, "SEGURE QUADRADO E GIRE O ANALOGICO DIREITO", 2, COL(255, 255, 255));
                rect(W / 2 - 102, 324, W / 2 + 102, 340, COL(60, 60, 70));
                rect(W / 2 - 100, 326, W / 2 - 100 + (int)(200.0f * prog / 6.28318f), 338, COL(80, 230, 100));
            }
            ctext(350, PN[sel], 3, COL(255, 255, 255));
            if (p->st == 2) {
                sprintf(buf, "REMOVIDA  NO ESTOQUE: %d", inv[sel]);
                ctext(382, buf, 2, COL(200, 200, 200));
            } else {
                for (int k = 0; k < p->nb; k++) {
                    int x = W / 2 - p->nb * 14 + k * 28;
                    rect(x, 382, x + 20, 398, k < p->tight ? COL(190, 190, 200) : COL(240, 170, 30));
                }
                ctext(402, p->st == 1 ? "QUEBRADA" : "BOA", 2, p->st == 1 ? COL(255, 90, 70) : COL(90, 230, 110));
            }
        }
        ptext(14, 410, "X AFROUXAR/TIRAR  QUADRADO PECA VELHA  BOLINHA PECA DA LOJA", 1, COL(200, 200, 210));
        ptext(14, 422, "SELECT LOJA   START LISTA DE CARROS", 1, COL(200, 200, 210));
        endframe();
    }
    return 0;
}
