#!/bin/bash
# Prova di fumo: client + server integrato (finestra X11) per 20 frame, database di prova.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 1
export TMPDIR="$ROOT/build/tmp"
# dal Makefile: CLIENT (programma), TESTDB (socket o host:porta), RUN (lanciatore, es. wine)
CLIENT="${CLIENT:-bin/altclient}"
TESTDB="${TESTDB:-build/testdb/mysqld.sock}"
case "$TESTDB" in */*) case "$TESTDB" in /*) ;; *) TESTDB="$ROOT/$TESTDB" ;; esac ;; esac
cat > test/server_smoke.cfg <<CFG
port=0
db_socket=$TESTDB
db_user=root
db_pass=
db_name=altworld_t_inn
tick_ms=20
CFG
timeout 30 $RUN "$CLIENT" --host test/server_smoke.cfg --name smoke --frames 40 --scale 1 --assets data --shot test/smoke.bmp \
  && echo "client+server: OK" || { echo "client+server: FALLITO"; exit 1; }
