-- Schema altworld: lo stato del mondo sta nel database del server.
-- cells: collisioni e passabilita' per riquadro globale. block_mask: un bit per livello (0-5).
-- terrain: 0 normale, 1 strada, 2 fango, 3 acqua (percorsi; effetti da definire).
CREATE TABLE IF NOT EXISTS cells (
  gx INT NOT NULL, gy INT NOT NULL,
  block_mask TINYINT UNSIGNED NOT NULL DEFAULT 0,
  terrain TINYINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (gx, gy)
) ENGINE=InnoDB;

-- triggers: eventi legati a un riquadro. kind: step | touch | action. name = suffisso di ON_<KIND>_<name>.
CREATE TABLE IF NOT EXISTS triggers (
  gx INT NOT NULL, gy INT NOT NULL,
  kind ENUM('step','touch','action') NOT NULL,
  name VARCHAR(47) NOT NULL,
  PRIMARY KEY (gx, gy, kind)
) ENGINE=InnoDB;

-- objects: oggetti fissi del mondo (porte, casse) con nome = evento.
CREATE TABLE IF NOT EXISTS objects (
  id INT AUTO_INCREMENT PRIMARY KEY,
  name VARCHAR(47) NOT NULL,
  layer TINYINT UNSIGNED NOT NULL,
  blocking TINYINT UNSIGNED NOT NULL DEFAULT 1,
  gx INT NOT NULL, gy INT NOT NULL
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS characters (
  id INT AUTO_INCREMENT PRIMARY KEY,
  name VARCHAR(24) NOT NULL UNIQUE,
  gx INT NOT NULL, gy INT NOT NULL,
  dir TINYINT UNSIGNED NOT NULL DEFAULT 1,
  updated TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB;

-- spawns: punti di comparsa di nemici/risorse per mappa (usati dal sistema di respawn).
CREATE TABLE IF NOT EXISTS spawns (
  id INT AUTO_INCREMENT PRIMARY KEY,
  gx INT NOT NULL, gy INT NOT NULL,
  kind VARCHAR(32) NOT NULL,
  count TINYINT UNSIGNED NOT NULL DEFAULT 1,
  level SMALLINT UNSIGNED NOT NULL DEFAULT 1,
  respawn_s INT UNSIGNED NOT NULL DEFAULT 300
) ENGINE=InnoDB;

-- Statistiche e abilita' crescono con l'uso (nessun livello del personaggio).
CREATE TABLE IF NOT EXISTS character_stats (
  char_id INT NOT NULL PRIMARY KEY,
  strength INT NOT NULL DEFAULT 10, agility INT NOT NULL DEFAULT 10,
  dexterity INT NOT NULL DEFAULT 10, intellect INT NOT NULL DEFAULT 10, luck INT NOT NULL DEFAULT 0,
  steps BIGINT NOT NULL DEFAULT 0
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS character_skills (
  char_id INT NOT NULL, skill VARCHAR(32) NOT NULL,
  level INT NOT NULL DEFAULT 0, points BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (char_id, skill)
) ENGINE=InnoDB;

-- Materie prime e oggetti costruiti. inventory.item: ingot_<materiale>, strips, planks, leather.
CREATE TABLE IF NOT EXISTS inventory (
  char_id INT NOT NULL, item VARCHAR(32) NOT NULL, qty BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (char_id, item)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS items (
  id INT AUTO_INCREMENT PRIMARY KEY,
  char_id INT NOT NULL,
  kind VARCHAR(16) NOT NULL, material VARCHAR(24) NOT NULL, level TINYINT UNSIGNED NOT NULL DEFAULT 1,
  KEY (char_id)
) ENGINE=InnoDB;

-- Inabilita' dopo la sconfitta: inizio (secondi Unix) e durata in giorni. Il timer scorre anche offline.
ALTER TABLE characters ADD COLUMN IF NOT EXISTS incap_start BIGINT NOT NULL DEFAULT 0;
ALTER TABLE characters ADD COLUMN IF NOT EXISTS incap_days DOUBLE NOT NULL DEFAULT 0;
-- Marchio (chi infierisce su un inabile): scade a mark_until (secondi Unix), 0 = nessun marchio.
ALTER TABLE characters ADD COLUMN IF NOT EXISTS mark_until BIGINT NOT NULL DEFAULT 0;
-- Zone consacrate (chiese, templi, santuari, aree di riposo): rettangoli di riquadri globali senza PvP.
CREATE TABLE IF NOT EXISTS safe_zones (
  id INT AUTO_INCREMENT PRIMARY KEY,
  x1 INT NOT NULL, y1 INT NOT NULL, x2 INT NOT NULL, y2 INT NOT NULL,
  name VARCHAR(24) NOT NULL DEFAULT ''
) ENGINE=InnoDB;

-- Account: la password e la chiave della macchina sono salvate solo come hash salati.
-- machine_hash lega l'account alla macchina che l'ha creato: da li' si puo' reimpostare la password
-- (con il codice inviato all'e-mail). Il personaggio ha lo stesso nome dell'account.
CREATE TABLE IF NOT EXISTS accounts (
  id INT AUTO_INCREMENT PRIMARY KEY,
  username VARCHAR(24) NOT NULL UNIQUE,
  pass_hash VARCHAR(128) NOT NULL,
  email VARCHAR(80) NOT NULL,
  machine_hash VARCHAR(128) NOT NULL,
  reset_hash VARCHAR(128) NOT NULL DEFAULT '',
  reset_expires BIGINT NOT NULL DEFAULT 0,
  reset_tries TINYINT UNSIGNED NOT NULL DEFAULT 0,
  created TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  UNIQUE KEY (email)
) ENGINE=InnoDB;

-- Pietre incastonate negli oggetti (armi, armature, borse). slot da 0; gem = nome della gemma lavorata.
CREATE TABLE IF NOT EXISTS item_gems (
  item_id INT NOT NULL, slot TINYINT UNSIGNED NOT NULL, gem VARCHAR(24) NOT NULL,
  PRIMARY KEY (item_id, slot)
) ENGINE=InnoDB;

-- Gemme composte: una riga per configurazione (gemme rare ordinate, separate da virgola). La rosa ha il nome
-- scelto dal primo creatore; chi crea poi la stessa configurazione riceve una gemma con quel nome.
-- In inventario la gemma e' gem_c<id>; incastonata, in item_gems compare come c<id>.
CREATE TABLE IF NOT EXISTS composite_gems (
  id INT AUTO_INCREMENT PRIMARY KEY,
  config VARCHAR(255) NOT NULL UNIQUE,
  gems TINYINT UNSIGNED NOT NULL,
  name VARCHAR(24) NOT NULL DEFAULT '',
  creator_id INT NOT NULL DEFAULT 0
) ENGINE=InnoDB;

-- NPG al servizio di un personaggio. type: 0 mercenario, 1 schiavo, 2 golem. care: livello di cura (0-4).
-- La fedelta' cresce per differenza di tempo: loyalty vale al momento care_since (secondi Unix).
CREATE TABLE IF NOT EXISTS npcs (
  id INT AUTO_INCREMENT PRIMARY KEY,
  owner_id INT NOT NULL,
  name VARCHAR(24) NOT NULL,
  type TINYINT UNSIGNED NOT NULL,
  loyalty DOUBLE NOT NULL DEFAULT 0,
  companion TINYINT UNSIGNED NOT NULL DEFAULT 0,
  care TINYINT UNSIGNED NOT NULL DEFAULT 0,
  care_since BIGINT NOT NULL DEFAULT 0,
  follow TINYINT UNSIGNED NOT NULL DEFAULT 1,
  KEY (owner_id)
) ENGINE=InnoDB;
-- Esperienza: crescita per differenza di tempo dal momento task_since con il compito task (0 nessuno, 1 miniera,
-- 2 caccia). hp e resistance sono anche la base del guardiano (x1000).
ALTER TABLE npcs ADD COLUMN IF NOT EXISTS hp DOUBLE NOT NULL DEFAULT 30;
ALTER TABLE npcs ADD COLUMN IF NOT EXISTS resistance DOUBLE NOT NULL DEFAULT 20;
ALTER TABLE npcs ADD COLUMN IF NOT EXISTS agility DOUBLE NOT NULL DEFAULT 10;
ALTER TABLE npcs ADD COLUMN IF NOT EXISTS task TINYINT UNSIGNED NOT NULL DEFAULT 0;
ALTER TABLE npcs ADD COLUMN IF NOT EXISTS task_since BIGINT NOT NULL DEFAULT 0;

-- Agricoltura. garden_cells: riquadri coltivabili (creati dall'editor); owner_id 0 = pubblico.
-- plants: una pianta per riquadro; lo stadio si calcola dal momento della semina (sown) e dall'ora reale.
-- last_harvest: momento dell'ultimo raccolto (uno per stagione agricola).
CREATE TABLE IF NOT EXISTS garden_cells (
  gx INT NOT NULL, gy INT NOT NULL, owner_id INT NOT NULL DEFAULT 0,
  PRIMARY KEY (gx, gy)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS plants (
  id INT AUTO_INCREMENT PRIMARY KEY,
  gx INT NOT NULL, gy INT NOT NULL,
  species VARCHAR(24) NOT NULL,
  owner_id INT NOT NULL DEFAULT 0,
  sown BIGINT NOT NULL,
  last_harvest BIGINT NOT NULL DEFAULT 0,
  UNIQUE KEY (gx, gy)
) ENGINE=InnoDB;

-- Proprieta' private (case, giardini). Le chiavi sono oggetti fisici nell'inventario: key_<id>.
-- property_cells: riquadri d'ingresso controllati (porte). guardian_npc: NPG guardiano (0 = nessuno);
-- guard_hash: hash della parola d'ordine del guardiano ('' = nessuna).
CREATE TABLE IF NOT EXISTS properties (
  id INT AUTO_INCREMENT PRIMARY KEY,
  name VARCHAR(24) NOT NULL,
  owner_id INT NOT NULL,
  guardian_npc INT NOT NULL DEFAULT 0,
  guard_hash VARCHAR(128) NOT NULL DEFAULT ''
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS property_cells (
  gx INT NOT NULL, gy INT NOT NULL, property_id INT NOT NULL,
  PRIMARY KEY (gx, gy)
) ENGINE=InnoDB;

-- Risorse del mondo: alberi ('albero' comune, 'quercia') e rocce ('roccia'). planted: nascita dell'albero
-- (eta' = 1 anno al minuto). regrow_at > adesso: tagliata o esaurita, ricompare in quel momento.
CREATE TABLE IF NOT EXISTS resources (
  id INT AUTO_INCREMENT PRIMARY KEY,
  gx INT NOT NULL, gy INT NOT NULL,
  kind VARCHAR(16) NOT NULL,
  planted BIGINT NOT NULL DEFAULT 0,
  regrow_at BIGINT NOT NULL DEFAULT 0,
  respawn_s INT NOT NULL DEFAULT 300,
  UNIQUE KEY (gx, gy)
) ENGINE=InnoDB;

-- Oggetti a terra (drop alla sconfitta): chiunque li raccoglie. owner_id: chi li ha persi. Scadono dopo un tempo.
CREATE TABLE IF NOT EXISTS ground_items (
  id INT AUTO_INCREMENT PRIMARY KEY,
  gx INT NOT NULL, gy INT NOT NULL,
  item VARCHAR(32) NOT NULL, qty BIGINT NOT NULL,
  owner_id INT NOT NULL DEFAULT 0,
  dropped_at BIGINT NOT NULL,
  KEY (gx, gy)
) ENGINE=InnoDB;

-- Oggetti indossati (paperdoll). Uno per slot, controllato dal server.
ALTER TABLE items ADD COLUMN IF NOT EXISTS equipped TINYINT UNSIGNED NOT NULL DEFAULT 0;
