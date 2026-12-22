EE_BIN = PS2SEARCH.ELF
EE_OBJS = main.o
EE_LIBS =
EE_INCS =
EE_CFLAGS = -O2 -G0 -Wall

# PS2SDK padrão
include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
