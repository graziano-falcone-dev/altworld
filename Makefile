# altworld - build GCC/C. Tutto resta dentro il progetto (build/, test/).

.DEFAULT_GOAL := all

# ---- sistema ----
# Linux, oppure Windows con MSYS2: nelle shell MINGW32, MINGW64 e UCRT64 basta `make` (vedi README, "Windows").
# Ogni ambiente ha le sue cartelle (bin/ucrt64, build/ucrt64, ...): la stessa copia del progetto serve a tutti.
# Da Linux con un compilatore incrociato: make WIN=ucrt64 CC=x86_64-w64-mingw32ucrt-gcc MARIADB_DIR=...
ifeq ($(OS),Windows_NT)
ifneq ($(filter MINGW32 MINGW64 UCRT64,$(MSYSTEM)),)
WIN ?= $(shell echo $(MSYSTEM) | tr A-Z a-z)
else
$(error Ambiente MSYS2 "$(MSYSTEM)" non adatto: apri la shell UCRT64, MINGW64 o MINGW32)
endif
endif
WIN ?=
ifneq ($(WIN),)
include win.mk
else
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -fPIC -fvisibility=hidden
BUILD   := build
BIN     := bin
LIB     := lib
EXE     :=
SO      := .so
LDLIBS  := -lpthread -lm
RPATH   := -Wl,-rpath,'$$ORIGIN/../lib'
TRPATH  := -Wl,-rpath,'$$ORIGIN/../../lib'
SOPATH  := -Wl,-rpath,'$$ORIGIN'
PLAT_SYS  := src/platform/platform_posix.c
WIN_SYS   := src/platform/platform_x11.c
PLAT_LIBS := -lcrypt
build/bin/test_crypt: TRPATH += -lcrypt
GFX_LIBS  := -lX11
endif
export TMPDIR := $(CURDIR)/build/tmp
# programmi di servizio (test, strumenti, demo fase 1): fuori da bin/, che tiene solo server, client, editor
TBIN    := $(BUILD)/bin

LINK_PLAT  := -L$(LIB) -laltplat
LINK_ENG   := -L$(LIB) -laltengine
LINK_LOGIC := -L$(LIB) -laltlogic
LINK_SERVER := -L$(LIB) -laltserver


PLAT_SRC   := $(PLAT_SYS) src/common/config.c src/common/auth.c src/common/sha512crypt.c
PLAT_OBJ   := $(PLAT_SRC:%.c=$(BUILD)/%.o)
PLAT_SO    := $(LIB)/libaltplat$(SO)

ENGINE_SRC := src/engine/gfx.c src/engine/bmp.c src/engine/map.c src/engine/sprite.c \
              src/engine/actor.c src/engine/render.c src/engine/input.c src/engine/mapedit.c src/engine/text.c src/engine/keymenu.c src/engine/light.c src/engine/font.c $(WIN_SYS)

LOGIC_SRC  := src/logic/logic.c src/logic/script.c src/logic/evfile.c src/rules/rules.c src/rules/life.c src/rules/npc.c src/gfbasic/gf_basic.c
LOGIC_OBJ  := $(LOGIC_SRC:%.c=$(BUILD)/%.o)
LOGIC_SO   := $(LIB)/libaltlogic$(SO)

SERVER_SRC := src/server/db.c src/server/server.c src/server/client_net.c src/server/mailer.c src/server/web.c src/server/wxfetch.c
SERVER_OBJ := $(SERVER_SRC:%.c=$(BUILD)/%.o)
SERVER_SO  := $(LIB)/libaltserver$(SO)
ifeq ($(WIN),)
# Header MariaDB: quelli di sistema (libmariadb-dev) se ci sono, altrimenti il connettore C locale.
# Libreria: libmariadb.so se esiste il link di sviluppo, altrimenti direttamente la runtime libmariadb.so.3.
MARIADB_LOCAL ?= $(HOME)/MEGA/Sviluppo/GCC/LibrerieGCC/mariadb-connector-c-3.4.8/install
ifeq ($(wildcard /usr/include/mariadb/mysql.h),)
MARIADB_CFLAGS := -I$(MARIADB_LOCAL)/include
else
MARIADB_CFLAGS :=
endif
ifeq ($(wildcard /usr/lib/x86_64-linux-gnu/libmariadb.so /usr/lib/libmariadb.so),)
MARIADB_LIBS := -l:libmariadb.so.3
else
MARIADB_LIBS := -lmariadb
endif
endif
$(BUILD)/src/server/db.o: CFLAGS += $(MARIADB_CFLAGS)
ENGINE_OBJ := $(ENGINE_SRC:%.c=$(BUILD)/%.o)
ENGINE_SO  := $(LIB)/libaltengine$(SO)

APPS := $(BIN)/altserver$(EXE) $(BIN)/altclient$(EXE) $(BIN)/alteditor$(EXE)
TOOLS := $(TBIN)/phase1_demo$(EXE) $(TBIN)/genbmp$(EXE) $(TBIN)/genassets$(EXE) $(TBIN)/mapsql$(EXE)
TESTS := $(TBIN)/test_phase2$(EXE) $(TBIN)/test_phase3$(EXE) $(TBIN)/test_phase4$(EXE) $(TBIN)/test_input$(EXE) $(TBIN)/test_phase5$(EXE) $(TBIN)/test_phase6$(EXE) $(TBIN)/test_phase7$(EXE) $(TBIN)/test_phase8$(EXE) $(TBIN)/test_mobs$(EXE) $(TBIN)/test_auth$(EXE) $(TBIN)/test_items$(EXE) $(TBIN)/test_npc$(EXE) $(TBIN)/test_farm$(EXE) $(TBIN)/test_property$(EXE) $(TBIN)/test_world$(EXE) $(TBIN)/test_equip$(EXE) $(TBIN)/test_effects$(EXE) $(TBIN)/test_compose$(EXE) $(TBIN)/test_pvp$(EXE) $(TBIN)/test_weather$(EXE) $(TBIN)/test_stamina$(EXE) $(TBIN)/test_inn$(EXE) $(TBIN)/test_weapons$(EXE) $(TBIN)/test_crypt$(EXE)

.PHONY: all clean test dirs
ifneq ($(WIN),)
win-dlls: $(APPS)
endif
all: dirs $(ALL_EXTRA) $(PLAT_SO) $(ENGINE_SO) $(LOGIC_SO) $(SERVER_SO) $(APPS) $(TOOLS) $(TESTS) $(ALL_LAST)

dirs:
	@mkdir -p build/tmp $(BUILD)/tmp $(BIN) $(TBIN) $(LIB) test

$(BUILD)/src/gfbasic/gf_basic.o: CFLAGS += -fvisibility=default -w

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@) $(BUILD)/tmp
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# dipendenze dagli header: .d per gli oggetti delle librerie; i programmi si ricompilano se cambia un header
-include $(wildcard $(BUILD)/src/*/*.d)
$(APPS) $(TOOLS) $(TESTS): $(wildcard src/*/*.h)

$(PLAT_SO): $(PLAT_OBJ)
	$(CC) -shared $^ -o $@ $(LDLIBS) $(PLAT_LIBS)

$(ENGINE_SO): $(ENGINE_OBJ) $(PLAT_SO)
	$(CC) -shared $(ENGINE_OBJ) -o $@ $(LINK_PLAT) $(GFX_LIBS) -lm $(SOPATH)

$(LOGIC_SO): $(LOGIC_OBJ) $(PLAT_SO)
	$(CC) -shared $(EXPORT_ALL) $(LOGIC_OBJ) -o $@ $(LINK_PLAT) -lm $(SOPATH) $(LDLIBS)

$(SERVER_SO): $(SERVER_OBJ) $(LOGIC_SO) $(PLAT_SO)
	$(CC) -shared $(SERVER_OBJ) -o $@ $(LINK_LOGIC) $(LINK_PLAT) $(MARIADB_LIBS) $(SOPATH) $(LDLIBS)

$(BIN)/altserver$(EXE): src/apps/altserver.c $(SERVER_SO)
	$(CC) $(CFLAGS) $< -o $@ $(LINK_SERVER) $(LINK_LOGIC) $(LINK_PLAT) $(RPATH)

$(BIN)/altclient$(EXE): src/apps/altclient.c $(SERVER_SO) $(ENGINE_SO)
	$(CC) $(CFLAGS) $< -o $@ $(LINK_SERVER) $(LINK_SERVER) $(LINK_LOGIC) $(LINK_ENG) $(LINK_PLAT) $(RPATH) -lm $(CLIENT_GUI)

$(BIN)/alteditor$(EXE): src/apps/alteditor.c $(ENGINE_SO) $(LOGIC_SO)
	$(CC) $(CFLAGS) $< -o $@ $(LINK_LOGIC) $(LINK_ENG) $(LINK_PLAT) $(RPATH) $(CLIENT_GUI)

$(TBIN)/phase1_demo$(EXE): src/apps/phase1_demo.c $(ENGINE_SO) $(LOGIC_SO) $(SERVER_SO)
	$(CC) $(CFLAGS) $< -o $@ $(LINK_SERVER) $(LINK_LOGIC) $(LINK_ENG) $(LINK_PLAT) $(TRPATH)

$(TBIN)/mapsql$(EXE): src/tools/mapsql.c $(LOGIC_SO)
	$(CC) $(CFLAGS) $< -o $@ $(LINK_LOGIC) $(LINK_PLAT) $(TRPATH)

$(TBIN)/genbmp$(EXE): src/tools/genbmp.c
	$(CC) $(CFLAGS) $< -o $@

# regola generica per tool e test collegati al motore
$(TBIN)/gen%$(EXE): src/tools/gen%.c $(ENGINE_SO) $(LOGIC_SO) $(SERVER_SO)
	$(CC) $(CFLAGS) $< -o $@ $(LINK_SERVER) $(LINK_LOGIC) $(LINK_ENG) $(LINK_PLAT) $(TRPATH)

$(TBIN)/test_%$(EXE): src/tests/test_%.c $(ENGINE_SO) $(LOGIC_SO) $(SERVER_SO)
	$(CC) $(CFLAGS) $< -o $@ $(LINK_SERVER) $(LINK_LOGIC) $(LINK_ENG) $(LINK_PLAT) $(TRPATH)

# Prove: ogni test su MariaDB ha il suo database (altworld_t_<nome>), quindi girano insieme (TEST_JOBS alla volta;
# per lo piu' aspettano). `make run-inn` ne lancia uno solo; la prova di fumo riusa il mondo di test_inn.
# TESTDB = socket o host:porta di una MariaDB di prova con root senza password. Su Linux si avvia da sola; su Windows
# va indicata (make test TESTDB=127.0.0.1:3307), altrimenti girano solo le prove che non usano il database.
TEST_JOBS ?= 6
DBTESTS := phase4 mobs auth items npc farm property world equip effects compose pvp weather stamina inn weapons
RUN_DB  := $(DBTESTS:%=run-%)
RUN_LOC := run-engine run-phase3 run-input run-phase5 run-phase6 run-phase7 run-phase8 run-crypt
ifeq ($(WIN),)
TESTDB  ?= build/testdb/mysqld.sock
else
TESTDB  ?=
endif
.PHONY: run-tests run-db run-smoke $(RUN_DB) $(RUN_LOC)
test: all
	@$(MAKE) --no-print-directory -k -j$(TEST_JOBS) --output-sync=target run-tests

ifeq ($(TESTDB),)
run-tests: $(RUN_LOC)
	@echo "prove con il database: saltate (indicare TESTDB=host:porta)"
else
run-tests: $(RUN_LOC) $(RUN_DB) run-smoke
endif

run-db:
ifeq ($(TESTDB),build/testdb/mysqld.sock)
	scripts/testdb.sh start
else
	@test -n "$(TESTDB)" || { echo "serve TESTDB=host:porta"; exit 1; }
endif
$(RUN_DB): run-%: run-db
	$(RUN) $(TBIN)/test_$*$(EXE) $(TESTDB)
run-smoke: run-inn
	RUN="$(RUN)" CLIENT="$(BIN)/altclient$(EXE)" TESTDB="$(TESTDB)" scripts/smoke_client.sh
run-engine:
	$(RUN) $(TBIN)/genbmp$(EXE) test/sprite.bmp
	$(RUN) $(TBIN)/phase1_demo$(EXE) test/sprite.bmp --frames 30
	@echo "fase 1: OK"
	@mkdir -p test/assets2
	$(RUN) $(TBIN)/genassets$(EXE) test/assets2
	$(RUN) $(TBIN)/test_phase2$(EXE) test/assets2
run-phase5: run-engine
	@mkdir -p test/assets5 && cp test/assets2/tiles.bmp test/assets5/
	$(RUN) $(TBIN)/test_phase5$(EXE) test/assets5
run-phase3:
	@mkdir -p test/assets3
	$(RUN) $(TBIN)/test_phase3$(EXE) test/assets3
run-input run-phase6 run-phase7 run-phase8 run-crypt: run-%:
	$(RUN) $(TBIN)/test_$*$(EXE)

# Grafica definitiva (Python 3 + Pillow): fogli e mappe decorate in data/maps, anteprima in build/.
.PHONY: art
art:
	python3 scripts/genart.py data/maps --maps --preview $(BUILD)/art_preview.png

# personaggi 3D con Blender (lungo: circa un'ora con 4 core), poi `make art` monta i fogli
chars3d:
	python3 scripts/art_chars3d.py data/maps --render

clean:                        # su Windows solo le cartelle dell'ambiente in uso
	rm -rf $(BUILD) $(BIN) $(LIB) $(if $(WIN),,test)

# Controllo sintattico del backend EX-OS contro gli header reali (non produce binari).
# uso: make check-exos EXOS_ROOT=/percorso/exa_os
EXOS_ROOT ?= $(HOME)/MEGA/Sviluppo/EXA_OS/exa_os_2026_07_16_225/exa_os
.PHONY: check-exos testdb-stop
check-exos:
	$(CC) -std=gnu11 -fsyntax-only -Wall -Wextra -I$(EXOS_ROOT)/lib/exwin -I$(EXOS_ROOT)/drivers/kbd \
	    src/platform/platform_exos.c
	@echo "platform_exos.c: sintassi OK"

testdb-stop:
	scripts/testdb.sh stop
