#!/bin/bash
# Istanza MariaDB privata per i test: tutto dentro il progetto (build/testdb), solo socket locale.
# uso: scripts/testdb.sh start|stop|status
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
D="$ROOT/build/testdb"
SOCK="$D/mysqld.sock"
export TMPDIR="$ROOT/build/tmp"
mkdir -p "$TMPDIR"
case "$1" in
start)
  if [ ! -d "$D/data/mysql" ]; then
    mkdir -p "$D/data"
    mariadb-install-db --no-defaults --datadir="$D/data" --auth-root-authentication-method=normal \
        --skip-test-db >"$D/install.log" 2>&1 || { cat "$D/install.log"; exit 1; }
  fi
  if [ -S "$SOCK" ]; then echo "gia' avviato"; exit 0; fi
  # --debug-no-sync: dati usa e getta; senza, ogni prova ricrea lo schema con un fsync per DDL (lento e instabile)
  nohup /usr/sbin/mariadbd --no-defaults --datadir="$D/data" --socket="$SOCK" --skip-networking \
      --pid-file="$D/mysqld.pid" --tmpdir="$TMPDIR" --innodb-buffer-pool-size=16M --innodb-flush-log-at-trx-commit=0 \
      --innodb-doublewrite=0 --innodb-flush-method=nosync --debug-no-sync \
      >"$D/server.log" 2>&1 &
  for i in $(seq 1 60); do [ -S "$SOCK" ] && break; sleep 0.5; done
  [ -S "$SOCK" ] && echo "avviato: $SOCK" || { echo "avvio fallito"; tail -20 "$D/server.log"; exit 1; }
  ;;
stop)
  [ -f "$D/mysqld.pid" ] && kill "$(cat "$D/mysqld.pid")" && sleep 2
  ;;
status)
  [ -S "$SOCK" ] && echo up || echo down
  ;;
esac
