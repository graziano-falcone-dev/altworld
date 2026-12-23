# usage: shots.sh name hour wx
S="mariadb --no-defaults --socket=run/db/mysqld.sock -u root altworld"
bin/altclient --connect 127.0.0.1:7777 --name provagfx --config build/tmp/v.cfg --frames 50 --shot build/tmp/$1.bmp >/dev/null 2>&1
