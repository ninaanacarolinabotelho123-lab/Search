EE_BIN = besouro.elf
EE_OBJS = main.o
EE_INCS = -I$(GSKIT)/include
EE_LDFLAGS = -L$(GSKIT)/lib
EE_LIBS = -lgskit -ldmakit -lpad -lm

GSKIT ?= $(PS2DEV)/gsKit

all: $(EE_BIN)

main.o: sprites.h

clean:
	rm -f $(EE_OBJS) $(EE_BIN)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
