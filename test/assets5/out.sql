INSERT INTO cells (gx, gy, block_mask) VALUES (9, 10, 255) ON DUPLICATE KEY UPDATE block_mask=VALUES(block_mask);
REPLACE INTO triggers (gx, gy, kind, name) VALUES (10, 10, 'step', 'entrata1');
INSERT INTO objects (name, layer, blocking, gx, gy) VALUES ('porta1', 1, 1, 10, 10);
INSERT INTO spawns (gx, gy, kind, count, level, respawn_s) VALUES (5, 5, 'lupo', 3, 2, 300);
