// Salvamento no memory card (slot 1): mc0:OFICINA
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "save.h"

#define DIR_ "mc0:OFICINA"
#define MAGIC 0x3143464F /* "OFC1" */

typedef struct { unsigned magic, size, sum; } Head;

static unsigned checksum(const void *d, int n) {
    const unsigned char *p = d;
    unsigned h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}

static int put(const char *path, const void *a, int na, const void *b, int nb) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(a, 1, na, f) == (size_t)na;
    if (ok && nb) ok = fwrite(b, 1, nb, f) == (size_t)nb;
    if (fclose(f)) ok = 0;
    return ok;
}

// ---- icone mostrado na tela do memory card do PS2 ----
static unsigned char icn[40000];
static int ip;
static void w16(int v) { icn[ip++] = v & 255; icn[ip++] = (v >> 8) & 255; }
static void w32(unsigned v) { w16(v & 0xffff); w16(v >> 16); }
static void wf(float f) { unsigned u; memcpy(&u, &f, 4); w32(u); }

static void make_icon(void) {
    // um quadrado de frente e de costas (4 triangulos)
    static const int q[12][2] = {{-1,-1},{1,-1},{1,1}, {-1,-1},{1,1},{-1,1},
                                 {1,-1},{-1,-1},{-1,1}, {1,-1},{-1,1},{1,1}};
    ip = 0;
    w32(0x00010000); w32(1); w32(0x07); wf(1.0f); w32(12);
    for (int i = 0; i < 12; i++) {
        int x = q[i][0], y = q[i][1];
        w16(x * 8192); w16(y * 8192 - 8192); w16(0); w16(4096);
        w16(0); w16(0); w16(i < 6 ? -4096 : 4096); w16(4096);
        w16(x < 0 ? 0 : 4095); w16(y < 0 ? 0 : 4095);
        w32(0x80808080);
    }
    w32(1); w32(1); wf(1.0f); w32(0); w32(1); // animacao: 1 quadro parado
    w32(0); w32(1); w32(0); w32(0);
    for (int y = 0; y < 128; y++)             // textura 128x128: "O" amarelo no azul
        for (int x = 0; x < 128; x++) {
            int d = (x - 64) * (x - 64) + (y - 64) * (y - 64);
            w16(d > 24 * 24 && d < 48 * 48 ? 0x835F : 0xA8A3);
        }
}

static void make_iconsys(unsigned char *s) {
    static const unsigned bg[16] = {30,40,90,0, 30,40,90,0, 10,10,30,0, 10,10,30,0};
    static const float light[24] = {0.5f,0.5f,0.5f,0, 0,-0.4f,-0.1f,0, -0.5f,-0.5f,0.5f,0,
                                    0.3f,0.3f,0.3f,0, 0.4f,0.4f,0.4f,0, 0.5f,0.5f,0.5f,0};
    static const float amb[4] = {0.5f, 0.5f, 0.5f, 0};
    const char *t = "OFICINA";
    memset(s, 0, 964);
    memcpy(s, "PS2D", 4);
    s[6] = 14;                       // quebra de linha depois do titulo
    s[12] = 0x60;                    // transparencia do fundo
    memcpy(s + 16, bg, 64);
    memcpy(s + 80, light, 96);
    memcpy(s + 176, amb, 16);
    for (int i = 0; t[i]; i++) {     // titulo em Shift-JIS
        s[192 + i * 2] = 0x82;
        s[193 + i * 2] = 0x60 + t[i] - 'A';
    }
    strcpy((char *)s + 260, "oficina.icn");
    strcpy((char *)s + 324, "oficina.icn");
    strcpy((char *)s + 388, "oficina.icn");
}

static void icons(void) {
    static unsigned char sys[964];
    FILE *f = fopen(DIR_ "/icon.sys", "rb");
    if (f) { fclose(f); return; }
    make_icon();
    make_iconsys(sys);
    if (put(DIR_ "/oficina.icn", icn, ip, NULL, 0)) put(DIR_ "/icon.sys", sys, 964, NULL, 0);
}

int save_write(const void *data, int size) {
    Head h = {MAGIC, size, checksum(data, size)};
    mkdir(DIR_, 0777); // falha se ja existe, sem problema
    icons();
    return put(DIR_ "/save.dat", &h, sizeof(h), data, size);
}

int save_read(void *data, int size) {
    Head h;
    FILE *f = fopen(DIR_ "/save.dat", "rb");
    if (!f) return 0;
    int ok = fread(&h, 1, sizeof(h), f) == sizeof(h) && h.magic == MAGIC && h.size == (unsigned)size
             && fread(data, 1, size, f) == (size_t)size && checksum(data, size) == h.sum;
    fclose(f);
    return ok;
}
