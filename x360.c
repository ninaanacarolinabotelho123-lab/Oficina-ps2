// x360.c - lado EE do driver da manete de Xbox 360 com fio (USB)
// Carrega usbd.irx e x360pad.irx (embutidos no ELF) e le o estado por RPC.
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <string.h>

#define X360_RPC_ID 0x3603A001

extern unsigned char usbd_irx[];
extern unsigned int size_usbd_irx;
extern unsigned char x360pad_irx[];
extern unsigned int size_x360pad_irx;

static SifRpcClientData_t cd;
static unsigned char buf[32] __attribute__((aligned(64)));
static int ready = 0;
static int lastConn = 0;

// 0 = driver nao respondeu, 1 = driver ok sem manete, 2 = manete conectada
int x360_status(void) { return !ready ? 0 : (lastConn ? 2 : 1); }

// Retorna 1 se o driver respondeu (nao quer dizer que ha manete conectada)
int x360_init(void) {
    int ret;
    SifExecModuleBuffer(usbd_irx, size_usbd_irx, 0, NULL, &ret);
    SifExecModuleBuffer(x360pad_irx, size_x360pad_irx, 0, NULL, &ret);
    for (int i = 0; i < 200; i++) {
        if (SifBindRpc(&cd, 0x3603A001, 0) >= 0 && cd.server != 0) { ready = 1; break; }
        for (volatile int d = 0; d < 200000; d++) {}
    }
    return ready;
}

// Converte a manete de Xbox 360 para o formato do controle de PS2.
// pad = bits PAD_*, analogicos de 0 a 255 (128 = centro). Retorna 1 se ha manete conectada.
int x360_read(unsigned *pad, int *lx, int *ly, int *rx, int *ry) {
    if (!ready) return 0;
    if (SifCallRpc(&cd, 0, 0, buf, 32, buf, 32, NULL, NULL) < 0) return 0;
    unsigned connected = *(unsigned *)buf;
    lastConn = connected ? 1 : 0;
    if (!connected) return 0;

    const unsigned char *r = buf + 8; // relatorio de 20 bytes
    unsigned char b2 = r[2], b3 = r[3];
    unsigned b = 0;
    if (b2 & 0x01) b |= PAD_UP;
    if (b2 & 0x02) b |= PAD_DOWN;
    if (b2 & 0x04) b |= PAD_LEFT;
    if (b2 & 0x08) b |= PAD_RIGHT;
    if (b2 & 0x10) b |= PAD_START;
    if (b2 & 0x20) b |= PAD_SELECT;
    if (b2 & 0x40) b |= PAD_L3;
    if (b2 & 0x80) b |= PAD_R3;
    if (b3 & 0x01) b |= PAD_L1;
    if (b3 & 0x02) b |= PAD_R1;
    if (b3 & 0x10) b |= PAD_CROSS;    // A
    if (b3 & 0x20) b |= PAD_CIRCLE;   // B
    if (b3 & 0x40) b |= PAD_SQUARE;   // X
    if (b3 & 0x80) b |= PAD_TRIANGLE; // Y
    if (r[4] > 40) b |= PAD_L2;       // gatilhos
    if (r[5] > 40) b |= PAD_R2;

    short x1 = (short)(r[6] | (r[7] << 8));
    short y1 = (short)(r[8] | (r[9] << 8));
    short x2 = (short)(r[10] | (r[11] << 8));
    short y2 = (short)(r[12] | (r[13] << 8));
    *lx = 128 + (x1 >> 8);
    *ly = 127 - (y1 >> 8); // no Xbox, para cima e positivo; no PS2, e 0
    *rx = 128 + (x2 >> 8);
    *ry = 127 - (y2 >> 8);
    *pad = b;
    return 1;
}
