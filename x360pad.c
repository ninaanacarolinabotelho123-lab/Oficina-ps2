// x360pad.irx - driver IOP para a manete de Xbox 360 com fio (USB)
// Escrito do zero para o projeto Oficina PS2.
//
// Como funciona:
//  1. Se registra no usbd.irx como driver de dispositivo.
//  2. Reconhece a manete pela interface USB: classe 0xFF, subclasse 0x5D, protocolo 0x01.
//  3. Configura o dispositivo, abre o endpoint de interrupcao (entrada) e le relatorios de 20 bytes.
//  4. Guarda o ultimo relatorio e entrega ao EE por RPC (id X360_RPC_ID).
//
// Relatorio da manete (20 bytes):
//  [0] tipo (0)   [1] tamanho (20)
//  [2] direcional/start/back/L3/R3   [3] LB/RB/guia/A/B/X/Y
//  [4] LT   [5] RT   [6..7] LX   [8..9] LY   [10..11] RX   [12..13] RY  (int16 little-endian)
#include <types.h>
#include <irx.h>
#include <loadcore.h>
#include <thbase.h>
#include <sifcmd.h>
#include <sifrpc.h>
#include <stdio.h>
#include <sysclib.h>
#include <usbd.h>
#include <usbd_macro.h>

IRX_ID("x360pad", 1, 0);

#define X360_RPC_ID 0x3603A001

// Estado entregue ao EE (32 bytes, mesmo layout em x360.c)
typedef struct {
    u32 connected;
    u32 counter;
    u8 report[20];
    u32 pad;
} X360State;

static X360State st __attribute__((aligned(64)));
static u8 rbuf[32] __attribute__((aligned(4)));      // buffer de leitura USB
static u8 ledcmd[4] __attribute__((aligned(4))) = {0x01, 0x03, 0x06, 0x00}; // LED do jogador 1

static int devId_ = -1;
static int ctrlPipe = -1, inPipe = -1, outPipe = -1;
static UsbEndpointDescriptor *inEp = NULL, *outEp = NULL;
static int cfgValue = 1;

// ---------- Leitura continua ----------
static void in_done(int result, int bytes, void *arg) {
    if (result != USB_RC_OK) return;            // desconectou ou erro: para de pedir
    if (bytes >= 14 && rbuf[0] == 0x00) {       // relatorio de entrada
        memcpy(st.report, rbuf, 20);
        st.counter++;
    }
    if (st.connected && inPipe >= 0)
        sceUsbdTransferPipe(inPipe, rbuf, 20, NULL, in_done, NULL);
}

static void out_done(int result, int bytes, void *arg) {}

// ---------- Procura da interface da manete ----------
static UsbInterfaceDescriptor *find_pad_interface(int devId) {
    UsbDeviceDescriptor *dev = sceUsbdScanStaticDescriptor(devId, NULL, USB_DT_DEVICE);
    if (!dev) return NULL;
    UsbConfigDescriptor *cfg = sceUsbdScanStaticDescriptor(devId, dev, USB_DT_CONFIG);
    if (!cfg) return NULL;
    cfgValue = cfg->bConfigurationValue;
    UsbInterfaceDescriptor *ifc = sceUsbdScanStaticDescriptor(devId, cfg, USB_DT_INTERFACE);
    while (ifc) {
        if (ifc->bInterfaceClass == 0xFF && ifc->bInterfaceSubClass == 0x5D && ifc->bInterfaceProtocol == 0x01)
            return ifc;
        ifc = sceUsbdScanStaticDescriptor(devId, ifc, USB_DT_INTERFACE);
    }
    return NULL;
}

static int x360_probe(int devId) {
    return find_pad_interface(devId) != NULL;
}

// ---------- Depois da configuracao USB: abre os endpoints e comeca a ler ----------
static void cfg_done(int result, int bytes, void *arg) {
    if (result != USB_RC_OK) { printf("x360pad: falha ao configurar (%d)\n", result); return; }
    if (inEp) inPipe = sceUsbdOpenPipe(devId_, inEp);
    if (outEp) outPipe = sceUsbdOpenPipe(devId_, outEp);
    if (inPipe < 0) { printf("x360pad: sem endpoint de entrada\n"); return; }
    st.connected = 1;
    if (outPipe >= 0) sceUsbdTransferPipe(outPipe, ledcmd, 3, NULL, out_done, NULL); // acende o LED 1
    sceUsbdTransferPipe(inPipe, rbuf, 20, NULL, in_done, NULL);
    printf("x360pad: manete conectada\n");
}

static int x360_connect(int devId) {
    if (st.connected || devId_ >= 0) return 0;  // so uma manete por vez
    UsbInterfaceDescriptor *ifc = find_pad_interface(devId);
    if (!ifc) return -1;

    inEp = outEp = NULL;
    UsbEndpointDescriptor *ep = sceUsbdScanStaticDescriptor(devId, ifc, USB_DT_ENDPOINT);
    for (int k = 0; k < ifc->bNumEndpoints && ep; k++) {
        if ((ep->bmAttributes & 0x03) == 0x03) {           // interrupcao
            if (ep->bEndpointAddress & 0x80) inEp = ep;    // entrada
            else outEp = ep;                               // saida
        }
        ep = sceUsbdScanStaticDescriptor(devId, ep, USB_DT_ENDPOINT);
    }
    if (!inEp) return -1;

    devId_ = devId;
    ctrlPipe = sceUsbdOpenPipe(devId, NULL);                // pipe de controle
    if (ctrlPipe < 0) { devId_ = -1; return -1; }
    sceUsbdSetConfiguration(ctrlPipe, cfgValue, cfg_done, NULL);
    return 0;
}

static int x360_disconnect(int devId) {
    if (devId != devId_) return 0;
    st.connected = 0;
    memset(st.report, 0, sizeof(st.report));
    if (inPipe >= 0) sceUsbdClosePipe(inPipe);
    if (outPipe >= 0) sceUsbdClosePipe(outPipe);
    if (ctrlPipe >= 0) sceUsbdClosePipe(ctrlPipe);
    inPipe = outPipe = ctrlPipe = -1;
    devId_ = -1;
    printf("x360pad: manete removida\n");
    return 0;
}

static UsbDriver drv = {NULL, NULL, "x360pad", x360_probe, x360_connect, x360_disconnect};

// ---------- RPC para o EE ----------
static SifRpcDataQueue_t qd;
static SifRpcServerData_t sd;
static u8 rpcbuf[64] __attribute__((aligned(64)));

static void *rpc_func(int cmd, void *data, int size) {
    memcpy(data, &st, sizeof(st));
    return data;
}

static void rpc_thread(void *arg) {
    sceSifInitRpc(0);
    sceSifSetRpcQueue(&qd, GetThreadId());
    sceSifRegisterRpc(&sd, X360_RPC_ID, rpc_func, rpcbuf, NULL, NULL, &qd);
    sceSifRpcLoop(&qd);
}

int _start(int argc, char *argv[]) {
    iop_thread_t t;
    memset(&st, 0, sizeof(st));

    t.attr = TH_C;
    t.option = 0;
    t.thread = rpc_thread;
    t.stacksize = 0x800;
    t.priority = 0x28;
    int id = CreateThread(&t);
    if (id < 0) return MODULE_NO_RESIDENT_END;
    StartThread(id, NULL);

    if (sceUsbdRegisterLdd(&drv) != 0) {
        printf("x360pad: erro ao registrar no usbd\n");
        return MODULE_NO_RESIDENT_END;
    }
    printf("x360pad: driver carregado\n");
    return MODULE_RESIDENT_END;
}
