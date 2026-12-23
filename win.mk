# win.mk - parte Windows del Makefile (MSYS2: mingw32, mingw64, ucrt64). Incluso quando WIN non e' vuoto.
ifeq ($(filter $(WIN),mingw32 mingw64 ucrt64),)
$(error WIN=$(WIN): valori ammessi mingw32, mingw64, ucrt64)
endif
ifeq ($(origin CC),default)
CC := gcc
endif

# __USE_MINGW_ANSI_STDIO: printf/scanf C99 (%zu, %lld) anche con la vecchia msvcrt di MINGW32 e MINGW64
CFLAGS ?= -std=gnu11 -O2 -Wall -Wextra
ifeq ($(WIN),mingw32)
# i 32 bit userebbero la FPU x87, che arrotonda diversamente: con SSE2 i conti del gioco sono uguali ovunque
CFLAGS += -msse2 -mfpmath=sse
endif
CFLAGS += -D_WIN32_WINNT=0x0601 -D__USE_MINGW_ANSI_STDIO=1

# Windows cerca le DLL accanto al programma: librerie e programmi stanno insieme
BUILD := build/$(WIN)
BIN   := bin/$(WIN)
LIB   := $(BIN)
EXE   := .exe
SO    := .dll

# nessuna DLL del compilatore da portarsi dietro; gf_basic.c usa i pthread, presi dalla libreria statica
LDLIBS := -static-libgcc -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
# pila di 8 MB come su Linux (di suo Windows ne da' 1)
RPATH  := -static-libgcc -Wl,--stack,8388608
TRPATH := $(RPATH)
SOPATH := -static-libgcc
EXPORT_ALL := -Wl,--export-all-symbols
PLAT_SYS  := src/platform/platform_win32.c
WIN_SYS   := src/platform/platform_gdi.c
PLAT_LIBS := -lws2_32 -lbcrypt -lwinmm
GFX_LIBS  := -lgdi32 -luser32
# client ed editor aperti con doppio clic non mostrano la console; da una shell MSYS2 i messaggi si vedono lo stesso
CLIENT_GUI := -mwindows

# Connettore C di MariaDB, il primo che c'e' fra: MARIADB_DIR (cartella "install"), ext/mariadb-<ambiente>
# (compilata a mano, vedi README "Windows"), il pacchetto MSYS2 (esiste solo per UCRT64).
MARIADB_DIR ?= $(firstword $(patsubst %/include/mariadb/mysql.h,%,$(wildcard \
    ext/mariadb-$(WIN)/include/mariadb/mysql.h $(MINGW_PREFIX)/include/mariadb/mysql.h)))
MARIADB_CFLAGS := -I$(MARIADB_DIR)/include
MARIADB_LIBS   := -L$(MARIADB_DIR)/lib/mariadb -L$(MARIADB_DIR)/lib -L$(MARIADB_DIR)/bin -lmariadb

ALL_EXTRA := check-mariadb
ALL_LAST  := win-dlls
.PHONY: check-mariadb win-dlls
check-mariadb:
	@test -f "$(MARIADB_DIR)/include/mariadb/mysql.h" || { \
	  echo "Manca il connettore C di MariaDB per $(WIN)."; \
	  echo "  UCRT64:            pacman -S mingw-w64-ucrt-x86_64-libmariadbclient"; \
	  echo "  MINGW64, MINGW32:  va compilato in ext/mariadb-$(WIN): vedi README.md, sezione Windows"; \
	  echo "  oppure:            make MARIADB_DIR=/percorso/della/cartella/install"; exit 1; }
$(BUILD)/src/server/db.o: | check-mariadb

# copia accanto ai programmi le DLL che non sono di Windows (libmariadb e le sue)
win-dlls:
	@sh scripts/win_dlls.sh $(BIN) "$(OBJDUMP)" "$(MARIADB_DIR)/lib/mariadb" "$(MARIADB_DIR)/bin" "$(MARIADB_DIR)/lib" $(DLL_DIRS)
OBJDUMP ?= objdump
DLL_DIRS ?= $(MINGW_PREFIX)/bin

# prove: le DLL stanno in bin/<ambiente>. RUN = eventuale lanciatore (es. wine da Linux)
RUN ?=
export PATH := $(CURDIR)/$(BIN):$(PATH)
