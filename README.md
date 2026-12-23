# altworld

RPG 2D multiplayer persistente in C (GCC). Specifica: `Specifica_tecnica_del_gioco.md`.

## Build e test
    make            # libreria (header MariaDB: di sistema o connettore locale, vedi MARIADB_LOCAL nel Makefile), server, client ed editor in bin/, librerie in lib/, test e strumenti (genbmp, genassets, mapsql, phase1_demo) in build/bin/
    # client, server ed editor si possono lanciare da qualsiasi cartella (anche doppio clic in bin/): trovano da soli il progetto
    make test       # fasi 1-8 e test del server (oggetti, NPG, agricoltura, proprieta') (in parallelo; avvia una MariaDB privata in build/testdb, tutto dentro il progetto; `make run-inn` lancia una sola prova)
    make check-exos # controllo sintattico del backend EX-OS
    make testdb-stop

Temporanei e dati di prova stanno solo in `build/` e `test/` (TMPDIR e' forzato a `build/tmp`).

## Windows (MSYS2: MINGW32, MINGW64, UCRT64)
Aprire la shell dell'ambiente voluto (quella "MSYS" non va bene) e installare gli strumenti:

    pacman -S --needed make diffutils                                                              # in tutte
    pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-libmariadbclient            # UCRT64 (consigliato)
    pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja          # MINGW64
    pacman -S --needed mingw-w64-i686-gcc mingw-w64-i686-cmake-bootstrap mingw-w64-i686-ninja      # MINGW32

Poi `make`. Ogni ambiente ha le sue cartelle, quindi la stessa copia del progetto serve a tutti e anche a Linux:
programmi e DLL in `bin/<ambiente>/` (si avviano anche con doppio clic), oggetti, test e strumenti in `build/<ambiente>/`.

Connettore C di MariaDB: MSYS2 ha il pacchetto solo per UCRT64. Per MINGW64 e MINGW32 si compila una volta dai sorgenti
(mariadb-connector-c 3.4.8), dalla shell dell'ambiente e in una cartella di build vuota:

    cmake /percorso/mariadb-connector-c-3.4.8 -G Ninja -DCMAKE_BUILD_TYPE=Release -DWITH_SSL=SCHANNEL \
      -DWITH_CURL=OFF -DWITH_UNIT_TESTS=OFF -DCLIENT_PLUGIN_PARSEC=OFF -DCLIENT_PLUGIN_REMOTE_IO=OFF \
      -DCMAKE_INSTALL_PREFIX=/percorso/altworld/ext/mariadb-mingw64     # oppure ext/mariadb-mingw32
    ninja install

Se c'e' gia' una cartella `install` del connettore: `make MARIADB_DIR=/percorso/install_mingw64`.

Prove: `make test` esegue quelle senza database; con `make test TESTDB=127.0.0.1:3307` girano tutte (serve una MariaDB
**di prova**, con `root` senza password: crea e cancella i database `altworld_t_*`). `TESTDB` vale anche su Linux.

Server di gioco: `scripts/play.sh` e `scripts/testdb.sh` sono solo per Linux. Su Windows si installa MariaDB, si crea il
database con l'utente indicato in `config/server.cfg` (`db_host`, `db_port`, `db_user`, `db_pass`, `db_name`) e si carica il mondo:

    mariadb -h 127.0.0.1 -u UTENTE -p altworld < data/database/schema.sql
    build/ucrt64/bin/mapsql.exe data/maps/map_*.ev | mariadb -h 127.0.0.1 -u UTENTE -p altworld
    bin/ucrt64/altserver.exe        # e in un'altra finestra bin/ucrt64/altclient.exe

`db_socket` accetta anche `host:porta`. Il connettore 3.4 pretende un certificato TLS valido per i database su altre macchine
(su 127.0.0.1 no). Il client da solo non ha bisogno di MariaDB installata, solo delle DLL che stanno in `bin/<ambiente>/`.

Compilazione incrociata da Linux: `make WIN=ucrt64 CC=x86_64-w64-mingw32ucrt-gcc OBJDUMP=x86_64-w64-mingw32ucrt-objdump
MARIADB_DIR=... DLL_DIRS=...`; con `RUN=<lanciatore wine>` anche `make test`.

## Giocare
    scripts/play.sh          # avvia database di gioco (run/db, persistente) e server, poi apre il client
    scripts/play.sh stop     # ferma server e database; status, server, client, reset-world: vedi lo script

Al primo avvio il client mostra la registrazione (nome utente 3-24 caratteri, password 8-64, e-mail); poi propone
l'accesso con l'ultimo nome usato (`login.user` in `config/altworld.cfg`, chiave macchina in `config/machine.key`).
Comandi: frecce o WASD per muoversi, Z azione (davanti al personaggio), X menu (inventario, lavora, compagni,
proprieta', tasti), Esc esce. Mondo di 3x3 mappe all'aperto (`scripts/art_world.py`): al centro il villaggio
(zona consacrata) con locanda, casa e cappella in cui si entra dalla porta (trigger `entra_*`/`esci_*`, script
generato `data/scripts/mondo.bas`; gli interni stanno nella mappa 0,3, raggiungibile solo dalle porte), mercante,
cassa con materiali iniziali, banco, forno fusorio (lingotti e carbone), fuoco, alambicco e orto; intorno foresta (lupi, orso), bosco oscuro e palude
(ragni), colline rocciose con stagni, cimitero (lupi forti), campi con orti pubblici, valle degli orsi.
Il mondo viene da `scripts/genart.py --maps` (aspetto `.map`, regole `.ev`, `world.cfg` con dimensioni e punto di
comparsa letto da client e `play.sh`); `scripts/play.sh reset-world` lo ricarica nel DB.
Tasti: Esc apre il menu (borsa, equipaggiamento, lavora, compagni, proprieta', opzioni tasti, torna al gioco,
esci dal gioco); scorciatoie B borsa, E equipaggiamento, L lavora, C compagni, P proprieta', cambiabili da
"opzioni tasti" (`key.bag`, `key.equip`, `key.work`, `key.party`, `key.property`). L'equipaggiamento mostra un posto
per riga (elmo, corazza, gambali, stivali, guanti, spallacci, scudo, arma) e con Invio si sceglie l'oggetto.
Grafica del client: luce dinamica e meteo (`src/engine/light.c`), carattere con antialiasing e pannelli
(`src/engine/font.c`, atlante da `scripts/art_font.py`), icone degli oggetti (`scripts/art_icons.py`) nel menu
"lavora" con anteprima delle caratteristiche. Prove: `--hour H --weather W --ui work --sel N`.
Animazione: il server manda solo i riquadri; il client fa scorrere gli sprite e anima il passo (ciclo 1-0-2-0
alla RPG Maker), e l'azione fa uno slancio verso la direzione guardata. `bin/altclient --name X` resta l'accesso automatico di prova.
Altri giocatori sulla rete: l'indirizzo del server si sceglie nel client (campo "server" della schermata di
accesso, o menu > "server"; si salva in `server.address`, predefinito `localhost:2912`). `--connect host:porta`
lo sostituisce per una volta. Il server ascolta sulla porta `ALTWORLD_PORT` (predefinita 2912).

## Struttura
| Percorso | Contenuto |
| --- | --- |
| `src/platform/` | `platform.h`; `platform_posix.c` (memoria, file, thread, TCP); `platform_x11.c` (Linux); `platform_win32.c` e `platform_gdi.c` (Windows); `platform_exos.c` (EX-OS) |
| `src/engine/` | libaltengine: BMP, blit, mappe a livelli, sprite/paperdoll, render, input/rebind, editing mappe |
| `src/logic/` | libaltlogic: griglia a slot, collisioni, trigger, script gf_basic (INCLUDE, SUB), file `.ev` |
| `src/rules/` | statistiche, abilita', crafting, gemme, borsa; agricoltura, alberi, meteo; NPG, voto, morte, marchio |
| `src/server/` | libaltserver: MariaDB, server autoritativo TCP, libreria di rete del client |
| `src/apps/` | `altserver` (dedicato), `altclient` (`--connect` o `--host`), `alteditor`, `phase1_demo` |
| `config/` | `server.cfg`, `altworld.cfg` (tasti, un file per installazione) |
| `data/` | schema e dati SQL, script `.bas`, mappe e tileset di prova |

## Protocollo (testo, una riga per messaggio)
Elenco completo in `src/server/server.h`.
Client -> server: `REGISTER`, `LOGIN`, `RESETREQ`, `RESETDO`, `MOVE dir [1]` (1 = corsa), `ACTION dir`, `INV`, `CRAFT oggetto materiale`,
`FUSE id id`, `CUTGEM gemma`, `SOCKET id gemma|c<id>`, `COMPOSE g1,g2,... [nome_rosa]`, `HIRE tipo nome`, `CARE id 0-4`, `FOLLOW id 0|1`, `TASK id none|mine|hunt`, `DISMISS id`,
`NPCS`, `SOW dir specie`, `EXTRACT specie`, `REFINE prodotto`, `PICKUP dir`, `EQUIP id`, `UNEQUIP id`, `USE consumabile`, `PROPS`, `GIVEKEY`, `REVOKEKEY`, `GUARD`, `UNGUARD`, `PASSWORD`,
`RESCUE dir`, `BUY merce [n]`, `INN room` / `INN buy piatto` (locanda), `VOTE mob 0-7`, `QUIT`.
Server -> client: `WELCOME`, `ADD`, `POS`, `DEL`, `EV`, `ERR`, `STATS`, `SKILL`, `CLOCK`, `HP`, `STATE`, `VOTE`,
`INV`, `ITEM`, `GEM`, `CGEM`, `BAG`, `INVEND`, `NPC`, `NPCEND`, `PLANT`, `UNPLANT`, `RES`, `GROUND`, `GROUNDRESET`, `EQUIPPED`, `GEAR`, `GEARMAT <obj> <materiale per slot o ->` (aspetto dei pezzi), `SWING <obj> <dir>` (colpo, per l'animazione d'attacco), `WORKANIM <obj> <tipo> <dir>` (0 taglio, 1 scavo, 2 lavoro a mano), `STA <attuale> <massima>` (stamina), `HELP <obj> <nome>` / `HELPEND <obj>` (richiesta di soccorso di un inabile), `LOAD`, `ARMS`, `BUFF`, `BUFFEND`, `DOT`, `DOTEND`, `PROP`, `PROPEND`, `SAFE`, `TALK <chi> <frase>` + `OFFER <comando>|<etichetta>` ... `TALKEND` (dialogo con un NPG del paese: il client apre l'elenco; `#CLOSE` chiude), `STATE rest 0|1` (a letto), `OK <comando> ...`. `dir`: 0 su, 1 giu', 2 destra, 3 sinistra.

## Gia' collegato al server (tutto testato: `make test`)
Statistiche e abilita' per uso (passi -> agilita', abilita' walk/unarmed/craft), orologio con stagione e meteo,
inventario e costruzione al banco di lavoro (`CRAFT`, `FUSE`), gemme (grezza `rawgem_<g>` -> `CUTGEM` -> `gem_<g>`
-> `SOCKET` negli slot dell'oggetto; le pietre del gemello passano all'oggetto fuso; le rare si tagliano solo da
una non comune di grossa taglia `rawgem_big_<g>` trovata scavando), gemme composte (`COMPOSE`: 3/4/5/6/8/15 gemme
rare con il livello del gioielliere della tabella; la rosa inedita prende il nome dal primo creatore, con filtro
anti-offese e nome unico, e chi ricrea la stessa configurazione la riceve con quel nome; `gem_c<id>` in
inventario, `c<id>` incastonata), borsa (posti = `hand_slots` (tasche)
+ slot delle borse indossate, al massimo 2; occupa un posto ogni pila e ogni oggetto non indossato, non monete e chiavi; fusione fino al livello 20, pietre di stat dai livelli 10/15/20),
NPG (mercenario alla "taverna", schiavo dallo "schiavista", golem al banco con `golem_core`; fedelta' per cura
calcolata per differenza di tempo anche offline, compagno al 100%, seguono il proprietario e non lo bloccano;
esperienza con `TASK`: in miniera HP e resistenza, a caccia agilita', HP e resistenza, anche offline; il golem non
cresce; HP e resistenza dell'NPG sono la base del guardiano x1000),
agricoltura (giardini `garden_cells` pubblici o privati, `SOW` per stagione, stadio calcolato dalla semina,
raccolta con ACTION una volta per stagione agricola, estrattore di semi, piante morte rimosse),
equipaggiamento (uno per slot del paperdoll, scudo solo con spada, pugnale e lancia, peso indossato entro il carico, bonus di
forza in eccesso, `GEAR` agli altri client; l'arma usa l'abilita' `sword`),
risorse del mondo (`resources`: alberi comuni che seccano a 50 anni e diventano humus, querce secolari/millenarie
con livello minimo di taglio, rocce con minerali e gemme non comuni; ricrescita a timer solo su riquadro libero;
le azioni faticose alzano la forza), raffinazione (`REFINE`: pelliccia -> cuoio -> 5 strisce, legno -> tavole,
minerali -> lingotti, ottone, carbone, acciaio, acciaio bianco e prezioso; zuppa al "fuoco", pozioni e antidoto
all'"alambicco"), consumabili (`USE`: frutti e zuppa curano e danno buff temporanei, pozioni di forza/agilita';
un buff per statistica, il nuovo rinnova senza sommare; la forza del buff conta per carico e danno),
veleno e sanguinamento dei mob (ragno, serpente, orso; durata ridotta dall'intelletto, `antidoto`),
proprieta' (ingressi `property_cells`, chiavi fisiche `key_<id>` consegnate/revocate dal proprietario, guardiano NPG
con parola d'ordine salvata come hash, HP e scudo x1000; gli NPG che seguono passano solo dove passa il padrone), mob dal database con vagare e inseguimento,
combattimento, drop, respawn, attacco autonomo dei mob (tabella MOB_KINDS in server.c, mob_attack_pct) e voto distribuito sulla mossa speciale, HP, inabilita' con timer reale (anche offline),
soccorso con benda (`RESCUE dir`, dall'inventario del client), morte definitiva dopo 5 giorni, drop a terra alla
sconfitta (materie prime e chiavi; chiunque le raccoglie con `PICKUP` o con l'azione sul sacco nel client;
spariscono dopo `drop_expire_s`), PvP (deciso dall'utente: sempre attivo tranne nelle zone consacrate `safe_zones`,
cioe' chiese, templi, santuari, aree di riposo; l'azione su un giocatore adiacente lo colpisce, anche se inabile),
marchio (colpire un inabile allunga la sua inabilita' fino a 5 giorni e da' a chi colpisce altrettanti giorni di
marchio, cumulativi e in tempo reale `characters.mark_until`; il marchiato non assolda ne' compra NPG).
Locanda: gli oggetti `png_<tipo>` del file eventi diventano NPG del paese (locandiere fermo dietro al bancone,
cameriera che gira fra gli oggetti `tavolo`); l'azione su di loro o sul bancone (`taverna`) apre il dialogo: stanza
(`inn_room_price` monete per `inn_room_s` secondi) e piatti caldi; la scala porta alle camere, e l'azione su un
`letto` con la stanza presa mette a letto: guarigione e stamina x `inn_rest_mult`, subito (senza i 10 s dopo il
danno); un passo, un'azione o un colpo svegliano.

## Editor e file eventi
`alteditor dir mx my`: tile per livello (T), blocchi (B), giardini (G), risorse (R: albero/quercia/roccia),
porte delle proprieta' (P, +/- numero), zone consacrate (Z: due click = angoli, destro toglie); S salva `map_X_Y.map` e `map_X_Y.ev`. `mapsql *.ev > mondo.sql` converte i file
eventi in SQL: `block`, `trigger`, `object`, `spawn`, `garden`, `resource`, `scatter mx my tipo % respawn`
(densita' di rocce e alberi per mappa, distribuzione stabile sui riquadri liberi), `property`, `door`,
`safezone x1 y1 x2 y2 nome` (zona consacrata senza PvP).

## Scripting
Funzioni del motore: `ACTOR() FINDOBJ(n$) TELEPORT(id,x,y) MOVE(id,dir) SETBLOCK(id,0|1) OBJX(id) OBJY(id)
GAMELOG(t$) ANIMATION(n$)`. Possono essere usate come istruzioni (`ANIMATION("OPEN_DOOR")`).
Le subroutine sono `SUB ON_<STEP|TOUCH|ACTION>_<nome>() ... END SUB`; `LOG` e' gia' una funzione matematica BASIC,
per questo il messaggio di log si chiama `GAMELOG`.

## Interpretazioni e segnaposto (da confermare)
Vedi la sezione "Punti ancora aperti" della specifica. Scelte fatte nel codice:
- Esperienza: il livello 0 costa 30 punti, poi `xp(n)` con `xp(1)=30` (lettura letterale del testo).
- Caduta: tabella 10/20/30/60/110%; effetto agilita' segnaposto (-1 m ogni 100 punti).
- Carico: `30 + forza` e tavole dello scudo (3) sono segnaposto; spada di acciaio prezioso senza ricetta.
- Durata DOT: -0,3 secondi ogni 6 punti di intelletto (la specifica ammette anche -0,3%), minimo 1 s.
- Consumabili: cure, entita' e durata dei buff dei frutti, della zuppa e delle pozioni sono segnaposto
  (`consumable_find` in `src/rules/rules.c`); veleno 1/s per 8 s, sanguinamento 2/s per 5 s.
- Alberi secolari/millenari a 100/1000 anni; stagioni agricole: primavera 0-6h UTC.
- Gemme (deciso dall'utente): il bonus e' una percentuale sulle statistiche dell'oggetto in cui la gemma e'
  incastonata, cioe' su quanto l'oggetto da' al personaggio: quarzo +1%, ambra +5%, diamante +5%; composte
  stat_base + stat_bonus in % (a tre 4%, rosa 20%). Si sommano al bonus di forza in eccesso e moltiplicano
  attacco e difesa dell'oggetto (`ARMS` al client). Segnaposto: attacco dell'arma per livello (`weapon_find` in rules.c: spada 2, ascia 3,5, mazza 4, pugnale 1, lancia 1,8), difesa di
  armature e scudo peso x livello / 2, danno subito x 100 / (100 + difesa), percentuali di onice, pietre fluviali,
  rubino, berillo, quarzo pregiato e delle rare diverse dal diamante. Le pietre nella borsa non hanno ancora
  effetto. Lavorazione e incantamento sono un solo passo (`CUTGEM`, abilita' `jeweler`). Rare: diamante (da quarzo pregiato grosso), rubino
  stellato (rubino), smeraldo (berillo), abbinamenti segnaposto. Composte: "oltre 50" letto come livello 50;
  stat della rosa letta come 15 + 5 = 20 punti (punto aperto); filtro dei nomi: elenco minimo in `name_offensive`. Senza borsa si portano `hand_slots` oggetti (5, segnaposto).
- NPG: nessun costo in denaro (manca la valuta), al massimo 4 per personaggio; premi, lodi e compiti non
  ancora quantificati. Il "giorno" di fedelta' e' `npc_day_s` (86400).
- Esperienza NPG: partenza 30 HP, 20 resistenza, 10 agilita'; per ora di compito (`npc_hour_s`, 3600) miniera
  +0,5 HP +0,3 resistenza, caccia +0,4 agilita' +0,3 HP +0,2 resistenza, crescita lineare (segnaposto). Il compito
  e' astratto: l'NPG resta dov'e' e non produce ancora materie prime.
- Peso: pantaloni come stivali, spada 4, ascia 5, mazza 6, pugnale 1,5, lancia 5, scudo 6 (segnaposto); danno +2 per livello dell'arma (segnaposto).
- Drop: cadono le materie prime (inventario), non gli oggetti costruiti; il drop dei mob va al killer.
- Risorse: humus a 60 anni e rinnovo a 70 (segnaposto), probabilita' dei minerali segnaposto (oro = argento / 2
  come da specifica), minerale 2:1 per lingotto, forza +1 ogni 20 azioni faticose, resa del taglio 3/6/10.
- Agricoltura: raccolto 3 frutti (annuali) o 5 (perenni), segnaposto; l'estrattore consuma il frutto.
- Proprieta': il proprietario entra sempre, anche senza chiave; HP/scudo base del guardiano 30/20 (esempio della
  specifica); la morte per fame del guardiano non e' ancora simulata.
- Guarigione naturale: 10 s dopo l'ultimo danno, 0,5% della vita massima al secondo (`hp_regen_permille`, segnaposto) x la velocita' di guarigione dell'intelletto.
- Coniglio: preda che scappa entro 3 riquadri, 6 HP per livello, carne e pelle (segnaposto).
- Corsa: Maiusc, x1,6 la velocita' (`run_speed_pct` 160), 2 di stamina per passo (`stamina_run`); segnaposto.
- Stamina: massima 100 (`stamina_base`), un colpo costa 8, scavo o taglio 6, rigenerazione 4/s x il moltiplicatore della specifica (`stamina_attack`, `stamina_heavy`, `stamina_regen` nel `server.cfg`; segnaposto).
- Combattimento (scelto da Claude su richiesta dell'utente, valori provvisori in `src/rules/rules.c`): colpo a
  segno 75% + 0,2% x destrezza effettiva + bonus dell'intelletto + 0,5% x livello dell'abilita' - 0,1% x
  agilita' del bersaglio (5-95%); parata con arma 5% + 0,1% x destrezza + bonus dell'intelletto (max 75%, meta'
  danno); danno 5 + attacco dell'arma + forza/5 in mischia (destrezza/5 a distanza, (forza+agilita')/10 a mani
  nude) + 0,5 x livello dell'abilita'; critico fortuna x 0,1% (danno x2); colpo extra con la probabilita'
  dell'agilita'. Il mob ha agilita' 5 x livello, colpisce al 75% + 0,5% x livello - 0,1% x agilita', danno
  5 x livello. Poi la difesa (armor_reduce). `combat_random=0` nel `server.cfg` rende i colpi sempre a segno.
- Valuta (scelta provvisoria): monete `coin` in inventario; i mob ne lasciano livello x 2; il "mercante" vende
  bende (5), pietra del soccorso (30), antidoto (8); mercenario 50 e schiavo 100 monete (`price_mercenary`,
  `price_slave`). La pietra del soccorso si usa da inabili e riporta al punto di comparsa con 1/4 della vita;
  il marchiato non compra, non assolda e non usa la pietra. Locanda: stanza 5 monete per un'ora reale, zuppa 3,
  polenta 2, carne arrosto 4, stufato 5; a letto x6.
- PvP e marchio: il colpo su un inabile aggiunge danno / vita massima giorni di inabilita' (segnaposto); il
  marchio vale i giorni effettivamente inflitti (quindi nulla oltre il tetto dei 5 giorni). Sconfiggere un
  giocatore vivo non marchia. Il golem si costruisce anche da marchiati (non e' commercio).
- Meteo (scelta provvisoria): servizio Open-Meteo (gratuito, senza chiave) con `weather_mode=open-meteo`; un
  thread chiede `current=weather_code` ogni `weather_refresh_s` a `weather_lat/weather_lon` (oggi Milano per
  tutto il mondo: le localita' per mappa restano da decidere). HTTP semplice sulla porta 80, niente TLS.
  Predefinito `random` (nessuna rete).

## Non ancora collegato
- Client grafico: HUD minimo (salute, orologio, messaggi, nomi, piante, risorse, sacchi a terra), menu X con
  inventario (voce scelta con su/giu', Z per usare, seminare, tagliare gemme, indossare/togliere), "lavora"
  (raffinazioni e costruzioni), "compagni" (NPG: seguire, compiti, cura, congedo; assoldare con il nome scritto
  in un campo di testo), "proprieta'" (chiavi, guardiano con parola d'ordine, parola d'ordine per entrare) e
  opzioni dei tasti (salvate in `config/altworld.cfg`); sugli oggetti l'azione apre gli ordini (indossa/togli,
  fondi con il gemello, incastona, componi gemme rare). Mouse che orienta il personaggio, elmo nel paperdoll.
  Tutti i pezzi indossati si vedono sul personaggio (strati del paperdoll per slot). Sprite dedicati: `maps/npc.bmp` per gli NPG e `maps/mob_<tipo>.bmp` per i mob (oggi `mob_lupo.bmp`), caricati
  se presenti, altrimenti il corpo base tinto; rocce, ceppi, alberi, piante e sacchi da `maps/props.bmp`.
  Backend EX-OS compilato solo come controllo di sintassi.
- Risoluzione: il lato del riquadro viene dalle mappe (`tile N` nei file `.map`; l'editor lo legge dalle mappe o
  da `--tile N` per un mondo nuovo) e le dimensioni dei fogli sprite da un file `.meta` accanto al BMP
  (`frame_w`, `frame_h`, `frames`, `anchor_x` = spostamento a sinistra dei riquadri piu' larghi, come i mob da 96 px; senza file: 1 x 2 riquadri, 3 frame). La risoluzione del disegno si sceglie nel
  menu ("risoluzione", da 640x360 a 2560x1440, salvata in `video.resolution`): decide quante celle si vedono
  (960x544 = 15 x 8,5 con riquadri da 64). HUD e menu sono uno strato a meta' risoluzione ingrandito di tile/32.
  La finestra si ridimensiona liberamente e il disegno la riempie mantenendo le proporzioni (bande nere);
  `window.scale` o `--scale N` danno solo la misura iniziale (0 = la piu' grande che entra nel 90% dello schermo). Grafica definitiva (decisione dell'utente):
  riquadri 64x64 e personaggi 64x128, con possibilita' di salire in futuro (riquadro fino a 256 px). La grafica
  di `data/maps` e' disegnata da `scripts/genart.py` (`make art`, Python 3 + Pillow): personaggi in stile Diablo 1
  (toni cupi, retinatura, volumi), paesaggi a griglia alla RPG Maker con la stessa tavolozza. Tileset da 8 colonne:
  1 erba, 2 tronco, 3 e 9-16 chioma 3x3, 4 prato, 5 terra, 6 ciottolato, 7-8 erba con fiori/sassi, 17 acqua,
  18-22 decorazioni (ciuffo, lapide, ossa, funghi, cespuglio secco), 23-26 frange d'erba sulla terra (N, S, O, E),
  27-28 prato con fiori/sassi, 29-32 varianti di erba e prato, 33-36 muri (pietra, graticcio, porta, finestra
  illuminata, liv. 3), 37-42 tetto di paglia 3x2 (liv. 4), 43-50 rive sull'acqua (lati e angoli tondi, liv. 1).
  Le mappe decorate sono solo aspetto: le collisioni restano nel DB (case e stagni vanno quindi messi con
  l'editor insieme ai blocchi). Paperdoll: `body.bmp` e' il corpo base (tunica, brache, scarpe) e ogni slot
  della maschera GEAR ha il suo strato (`helmet`, `chest` con mantello e tabarro, `pants`, `boots`, `gloves`,
  `pauldrons`, `shield`, `weapon`), ricavato da genart come differenza tra corpo base e corpo vestito. Il metallo degli strati e' grigio puro e il client lo tinge col materiale indossato (`GEARMAT`); il cuoio ha i fogli `<pezzo>_leather.bmp`. I fogli del personaggio hanno 11 frame: 3 di passo, carica e fendente, taglio (2), scavo (2), lavoro a mano (2); i mob 5. I personaggi e i mob sono modelli 3D originali renderizzati con Blender (`scripts/blender_chars.py`, `make chars3d`, render in `build/chars3d`), ridotti e montati da `scripts/art_chars3d.py` dentro `make art`; senza render restano i fogli disegnati a programma. `genassets` resta per i segnaposto (`test/assets2` a 32 per i test del motore).
