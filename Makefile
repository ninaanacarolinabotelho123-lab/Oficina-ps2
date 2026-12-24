GSKIT ?= $(PS2DEV)/gsKit

EE_BIN = oficina.elf
EE_OBJS = main.o x360.o audio.o save.o usbd_irx.o x360pad_irx.o audsrv_irx.o
EE_INCS += -I$(GSKIT)/include
EE_LDFLAGS += -L$(GSKIT)/lib
EE_LIBS = -lgskit -ldmakit -lpad -laudsrv -lm -lc -lkernel

all: $(EE_BIN)

# driver IOP da manete de Xbox 360 (x360pad.irx)
x360pad.irx: x360pad.c x360imports.lst Makefile.iop
	$(MAKE) -f Makefile.iop

# embute os modulos IOP dentro do ELF
x360pad_irx.c: x360pad.irx
	$(PS2SDK)/bin/bin2c x360pad.irx x360pad_irx.c x360pad_irx

usbd_irx.c:
	$(PS2SDK)/bin/bin2c $(PS2SDK)/iop/irx/usbd.irx usbd_irx.c usbd_irx

audsrv_irx.c:
	$(PS2SDK)/bin/bin2c $(PS2SDK)/iop/irx/audsrv.irx audsrv_irx.c audsrv_irx

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
