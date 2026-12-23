EE_BIN = mercado.elf
EE_OBJS = main.o
GSKIT ?= $(PS2DEV)/gsKit
EE_CFLAGS += -O2 -I$(GSKIT)/include
EE_LDFLAGS += -L$(GSKIT)/lib
EE_LIBS = -lgskit_toolkit -lgskit -ldmakit -lpad -lm

all: $(EE_BIN)
clean:
	rm -f $(EE_BIN) $(EE_OBJS)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
