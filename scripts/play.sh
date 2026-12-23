#!/bin/bash
# Gioco in locale: database MariaDB privato e persistente in run/ (separato da quello dei test), server
# dedicato in background e client con la schermata di accesso/registrazione.
#
# uso: scripts/play.sh            avvia quel che manca (DB, server) e apre il client
#      scripts/play.sh server     avvia solo DB e server (porta ALTWORLD_PORT, predefinita 2912)
#      scripts/play.sh client     apre solo il client
#      scripts/play.sh stop       ferma server e database (il mondo resta salvato in run/db)
#      scripts/play.sh status
#      scripts/play.sh reset-world  ricarica mappe/oggetti/risorse dai file .ev (account e personaggi restano)
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 1
R="$ROOT/run"
D="$R/db"
SOCK="$D/mysqld.sock"
PORT="${ALTWORLD_PORT:-2912}"
# il client usa l'indirizzo scelto nelle sue opzioni (predefinito localhost:2912); con ALTWORLD_PORT impostata
# si collega invece al server locale su quella porta
CLIENT_ARGS=()
[ -n "$ALTWORLD_PORT" ] && CLIENT_ARGS=(--connect "127.0.0.1:$PORT")
export TMPDIR="$ROOT/build/tmp"
mkdir -p "$TMPDIR" "$R/outbox"
chmod +x bin/* build/bin/* scripts/*.sh 2>/dev/null          # MEGA puo' togliere i bit di esecuzione

sql() { mariadb --no-defaults --socket="$SOCK" -u root "$@"; }

world_sql() {
  # tabelle del mondo svuotate e ricaricate dai file eventi generati con le mappe (scripts/genart.py --maps)
  echo "DELETE FROM cells; DELETE FROM triggers; DELETE FROM objects; DELETE FROM spawns;"
  echo "DELETE FROM resources; DELETE FROM garden_cells; DELETE FROM safe_zones;"
  [ -x build/bin/mapsql ] || make build/bin/mapsql >&2 || exit 1
  build/bin/mapsql data/maps/map_*.ev
}

db_start() {
  if [ ! -d "$D/data/mysql" ]; then
    echo "prima installazione del database in run/db..."
    mkdir -p "$D/data"
    mariadb-install-db --no-defaults --datadir="$D/data" --auth-root-authentication-method=normal \
        --skip-test-db >"$D/install.log" 2>&1 || { cat "$D/install.log"; exit 1; }
  fi
  if [ ! -S "$SOCK" ]; then
    nohup /usr/sbin/mariadbd --no-defaults --datadir="$D/data" --socket="$SOCK" --skip-networking \
        --pid-file="$D/mysqld.pid" --tmpdir="$TMPDIR" --innodb-buffer-pool-size=32M \
        >"$D/server.log" 2>&1 &
    for i in $(seq 1 60); do [ -S "$SOCK" ] && break; sleep 0.5; done
    [ -S "$SOCK" ] || { echo "database non avviato"; tail -20 "$D/server.log"; exit 1; }
  fi
  if ! sql -e "USE altworld" 2>/dev/null; then
    echo "creo il mondo (schema e mappe)..."
    sql -e "CREATE DATABASE altworld CHARACTER SET utf8mb4" || exit 1
    sql altworld < data/database/schema.sql || exit 1
    world_sql | sql altworld || exit 1
  fi
}

server_running() { [ -f "$R/server.pid" ] && kill -0 "$(cat "$R/server.pid")" 2>/dev/null; }

server_start() {
  [ -x bin/altserver ] || make || exit 1
  db_start
  server_running && return 0
  # configurazione del server di gioco: quella di config/ con il database privato e la porta scelta
  # dimensioni del mondo e punto di comparsa vengono dalle mappe generate (data/maps/world.cfg)
  grep -v -E '^(port|db_[a-z]+|mail_outbox|world_[wh]|spawn_[xy])=' config/server.cfg > "$R/server.cfg"
  grep -E '^(world_[wh]|spawn_[xy])=' data/maps/world.cfg >> "$R/server.cfg"
  cat >> "$R/server.cfg" <<CFG
port=$PORT
db_socket=$SOCK
db_user=root
db_pass=
db_name=altworld
mail_outbox=$R/outbox
CFG
  nohup bin/altserver "$R/server.cfg" >"$R/server.log" 2>&1 &
  echo $! > "$R/server.pid"
  for i in $(seq 1 40); do
    (exec 3<>"/dev/tcp/127.0.0.1/$PORT") 2>/dev/null && break     # porta aperta: server pronto
    server_running || { echo "il server si e' fermato:"; tail -20 "$R/server.log"; exit 1; }
    sleep 0.25
  done
  echo "server avviato sulla porta $PORT (log: run/server.log)"
}

stop_all() {
  if server_running; then kill "$(cat "$R/server.pid")"; sleep 1; fi
  rm -f "$R/server.pid"
  [ -f "$D/mysqld.pid" ] && kill "$(cat "$D/mysqld.pid")" 2>/dev/null && sleep 2
  echo "fermato"
}

case "${1:-play}" in
play)    server_start && exec bin/altclient "${CLIENT_ARGS[@]}" ;;
server)  server_start ;;
client)  exec bin/altclient "${CLIENT_ARGS[@]}" ;;
stop)    stop_all ;;
status)  echo -n "database: "; [ -S "$SOCK" ] && echo attivo || echo fermo
         echo -n "server:   "; server_running && echo "attivo (porta $PORT)" || echo fermo ;;
reset-world)
         db_start
         if server_running; then echo "ferma prima il server: scripts/play.sh stop"; exit 1; fi
         world_sql | sql altworld && echo "mondo ricaricato" ;;
*)       sed -n 2,11p "$0"; exit 1 ;;
esac
