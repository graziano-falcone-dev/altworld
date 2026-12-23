-- Un lupo vicino alla casa di prova (respawn rapido per i test).
DELETE FROM spawns;
INSERT INTO spawns (gx, gy, kind, count, level, respawn_s) VALUES (14, 12, 'lupo', 1, 1, 2);
