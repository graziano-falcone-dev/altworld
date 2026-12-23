-- Dati di prova: una casa con porta (10,10), muro (9,10), interno nella seconda mappa.
DELETE FROM cells;
DELETE FROM triggers;
DELETE FROM objects;
DELETE FROM spawns;
INSERT INTO cells (gx, gy, block_mask) VALUES (9, 10, 255);
INSERT INTO triggers (gx, gy, kind, name) VALUES
  (10, 10, 'step', 'entrata1'),
  (30, 6,  'step', 'uscita1');
INSERT INTO objects (name, layer, blocking, gx, gy) VALUES
  ('porta1', 1, 1, 10, 10),
  ('cassa',  3, 1, 11, 9),
  ('banco',  3, 1, 11, 12);
