#!/bin/sh
# Copia in una cartella di programmi Windows le DLL che servono e che non fanno parte di Windows.
# uso: win_dlls.sh cartella objdump dir-dove-cercare...
BIN="$1"; OBJDUMP="$2"; shift 2
fatti=" "
giro=1
while [ "$giro" = 1 ]; do                          # anche le dipendenze delle DLL appena copiate
  giro=0
  for f in "$BIN"/*.exe "$BIN"/*.dll; do
    [ -f "$f" ] || continue
    case "$fatti" in *" $f "*) continue ;; esac
    fatti="$fatti$f "
    for d in $("$OBJDUMP" -p "$f" | sed -n 's/.*DLL Name: *//p' | tr -d '\r'); do
      for dir in "$@"; do
        [ -n "$dir" ] && [ -f "$dir/$d" ] || continue
        if ! cmp -s "$dir/$d" "$BIN/$d"; then
          case "$d" in libalt*) continue ;; esac   # le nostre non si toccano
          cp -f "$dir/$d" "$BIN/$d" && chmod u+w "$BIN/$d" && echo "copiata $d"
          giro=1
        fi
        break
      done
    done
  done
done
exit 0
