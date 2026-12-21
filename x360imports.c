#include <irx.h>
#include <loadcore.h>
#include <thbase.h>
#include <sifcmd.h>
#include <stdio.h>
#include <sysclib.h>
#include <usbd.h>

thbase_IMPORTS_start
I_CreateThread
I_StartThread
I_GetThreadId
thbase_IMPORTS_end

sifcmd_IMPORTS_start
I_sceSifInitRpc
I_sceSifSetRpcQueue
I_sceSifRegisterRpc
I_sceSifRpcLoop
sifcmd_IMPORTS_end

stdio_IMPORTS_start
I_printf
stdio_IMPORTS_end

sysclib_IMPORTS_start
I_memcpy
I_memset
sysclib_IMPORTS_end

usbd_IMPORTS_start
I_sceUsbdRegisterLdd
I_sceUsbdScanStaticDescriptor
I_sceUsbdOpenPipe
I_sceUsbdClosePipe
I_sceUsbdTransferPipe
I_sceUsbdControlTransfer
usbd_IMPORTS_end
