# Progressi di sviluppo (per riprendere il lavoro)

Ultimo aggiornamento: 2026-12-22. Stato: `make && make test` tutto verde (compreso test_compose).
Per riprendere: leggere questo file, poi `README.md` ("Non ancora collegato") e la specifica.
Il DB di prova va avviato dopo un riavvio: `scripts/testdb.sh start` (lo fa anche `make test`).
Nota: la cartella e' sincronizzata con MEGA, che puo' togliere i bit di esecuzione: `chmod +x bin/* build/bin/* scripts/*.sh`.

## Sessione 2026-10-20
- [x] test_auth: lettura del codice dall'outbox resa robusta (due e-mail nello stesso secondo).
- [x] Makefile: libmariadb-dev non e' piu' installato; header dal connettore locale (MARIADB_LOCAL), link a libmariadb.so.3.
- [x] Gemme e borsa nel server: tabella item_gems, CUTGEM/SOCKET, GEM/BAG nell'inventario, capacita' (test_items).
- [x] NPG nel server: tabella npcs, HIRE/CARE/FOLLOW/DISMISS/NPCS, fedelta' per differenza di tempo, seguito (test_npc).
- [x] Agricoltura nel server: garden_cells, plants, SOW/EXTRACT/raccolta, PLANT/UNPLANT (test_farm).
- [x] Proprieta' con chiavi e guardiano: properties, property_cells, GIVEKEY/REVOKEKEY/GUARD/PASSWORD (test_property).
- [x] Client grafico: font 3x5 nel motore (gfx_text), sprite_tinted, HUD, etichette, piante, pannello inventario,
      auto-voto, --shot file.bmp (usato dalla prova di fumo).
- [x] Risorse (alberi, querce, rocce) e REFINE: tabella resources, RES, forza per azioni faticose (test_world).
      Chiave dell'argento unificata: ingot_silver (prima silver_ingot).
- [x] Drop a terra alla sconfitta: ground_items, PICKUP, GROUND (test_mobs esteso).
- [x] Equipaggiamento: items.equipped, EQUIP/UNEQUIP, LOAD, GEAR, elmo visibile nel client (test_equip).
- [x] Menu opzioni tasti (engine/keymenu.c, test in test_input), menu principale X nel client, mouse = direzione,
      --ui main|inventory|keys per gli screenshot.
- [x] File .ev esteso (garden, resource, scatter, property, door) e editor con modalita' eventi e --shot (fase 5).
- [x] DB di prova piu' veloce (innodb senza flush sincrono): i test a tempo erano instabili.
- [x] Buff da cibo e pozioni, veleno/sanguinamento dei mob (durata ridotta dall'intelletto), antidoto:
      USE, BUFF/BUFFEND/DOT/DOTEND, ricette zuppa (fuoco) e pozioni (alambicco), riga buff nel HUD,
      buff_time_pct in config per le prove (test_effects).
- [x] Gemme rare dal taglio di non comuni grosse (rawgem_big_*), gemme composte (COMPOSE, tabella composite_gems),
      rosa con nome del primo creatore, filtro anti-offese (name_offensive), CGEM al client (test_compose).
- [x] Finestra ingrandita a fattore intero: plat_window_open_scaled (X11; EX-OS lo ignora), window.scale=0 (adatta)
      in config/altworld.cfg, --scale N; mouse riportato alle coordinate logiche. Smoke test con --scale 3.
- [x] Esperienza NPG: colonne hp/resistance/agility/task/task_since, TASK id none|mine|hunt, crescita per
      differenza di tempo (npc_hour_s), NPC con i nuovi campi, guardiano con HP/scudo dell'NPG (test_npc esteso).
- [x] Dimensioni come dati: world_open(tile<=0) legge il lato dalle mappe, sprite_load_meta (file .meta),
      gfx_blit_scaled/gfx_clear_transparent per lo strato HUD; client e editor senza 32 fisso. Provato con
      asset ingranditi a 64 (area 640x480); verifiche in test_phase2.
- [x] Client: inventario con selezione e azione (cn_entry_command), menu "lavora" (cn_work_list), --ui work;
      verifiche in test_effects.
- [x] Client: menu "compagni" (cn_npc_actions), campo di testo modale per i nomi, tasto BackSpace nel layer
      platform; --ui npc|name per gli screenshot; verifiche in test_npc.
- [x] Client: menu "proprieta'" e ordini sugli oggetti (cn_item_actions, cn_prop_actions, cn_menu_act con
      testo opzionale); verifiche in test_compose e test_property.
- [x] Gemme come percentuale sulle stat dell'oggetto (decisione utente): item_attack/item_defense,
      item_stat_mult, armor_reduce, db_item_gems_get, ARMS al client, attacco/difesa nell'inventario (test_equip).
- [x] PvP e marchio (decisioni utente 2026-11-16: PvP sempre attivo tranne nelle zone consacrate; anche sul
      bersaglio inabile si usa l'azione): safe_zones + riga .ev `safezone`, SAFE al client e "zona consacrata"
      nel HUD; ACTION su giocatore adiacente = colpo (armor_reduce); su un inabile allunga l'inabilita'
      (danno/maxhp giorni, tetto 5) e marchia chi colpisce (characters.mark_until, cumulativo, STATE mark,
      "MARCHIATO" nel HUD); il marchiato non fa HIRE di mercenari/schiavi. Soccorso spostato su RESCUE dir
      (benda dall'inventario del client). test_pvp nuovo, test_mobs e test_phase5 aggiornati. `make test` tutto verde.
- [x] Grafica 64x128 (decisione utente): genassets accetta il lato (`genassets dir 64`), data/maps rigenerata a
      64 (client 640x480); smoke test con --scale 1.
- [x] Editor: modalita' Z per le zone consacrate (ev_safezone_add/remove_at, verifiche in test_phase5).
- [x] 20a Combattimento: combat_hit_pct/parry/damage/crit/resolve in rules, player_strike nel server (mob e
      PvP), mob con schivata e parata del giocatore armato; EV MISS/CRIT/PARRY/DODGE; cfg combat_random (0 nei
      test); verifiche in test_phase6.
- [x] 20b Valuta: moneta "coin" in inventario, mob_coin_drop (livello x 2), shop_price/shop_item (bende 5,
      pietra 30, antidoto 8), BUY accanto al "mercante" (non ai marchiati), HIRE mercenario 50 / schiavo 100
      (cfg price_mercenary/price_slave, 0 in test_npc/test_property), USE rescue_stone da inabile -> spawn con
      1/4 di vita (non ai marchiati); client: BUY nella lista "lavora", pietra dall'inventario. test_pvp esteso.
- [x] 20c Meteo reale: wxfetch.c (wx_http_get, wx_fetch_code, wx_openmeteo_path), thread nel server con
      weather_mode=open-meteo, weather_parse_code salta "current_units"; test_weather con finto servizio locale.

## Sessione 2026-12-21
- [x] 18 Grafica (richiesta utente: personaggi stile Diablo 1, paesaggi misto RPG Maker/Diablo): generatore
      procedurale `scripts/genart.py` (+ artlib/art_chars/art_tiles/art_props, solo Pillow), `make art`.
      Scrive in data/maps: tiles.bmp (32 riquadri), body.bmp (guerriero: cotta, tabarro rosso, mantello),
      helmet.bmp (elmo chiuso), npc.bmp (mercenario incappucciato), mob_lupo.bmp, props.bmp (11 oggetti 64x128)
      e map_0_0/map_1_0 decorate (sentiero con frange, albero 3x3 sul muro di prova (9,10), fiori, funghi, ossa).
      Client: mob_<tipo>.bmp per tipo con ripiego sul corpo tinto, npc.bmp, props.bmp per risorse/sacchi/piante.
      `make test` tutto verde, smoke test con la grafica nuova.

- [x] 18b Paperdoll completo: body.bmp ora e' il corpo base; strati chest/pants/boots/gloves/pauldrons/shield/weapon
      (+ helmet) generati come differenza base/vestito (rumore per pixel deterministico in artlib); motore:
      PD_PANTS e PD_PAULDRONS nuovi in sprite.h; client: tabella slot GEAR -> strato -> file.
      Tileset a 50 riquadri: muri (pietra, graticcio, porta, finestra illuminata), tetto di paglia 3x2, rive con
      angoli tondi. L'anteprima di `make art` mostra anche una casupola e uno stagno (non messi nelle mappe di prova
      perche' le collisioni stanno nel DB). `make test` verde.
      Nota: il Makefile non traccia le dipendenze dagli header: dopo aver cambiato un .h toccare i .c (o ricompilare).

- [x] Gioco giocabile (richiesta utente): `scripts/play.sh` (DB persistente in run/db, server in background,
      client); schermata di accesso/registrazione nel client (senza --name), nome ricordato in login.user;
      mondo 2x1 generato da genart (villaggio con taverna/mercante/cassa/banco/fuoco/alambicco, orto, stagno,
      risorse, lupi, cimitero) come .map + .ev coerenti; arredi nuovi nel tileset (51-57); glifo '@' nel font,
      tasto Tab; Makefile con dipendenze dagli header (-MMD); corretto web.c che non compilava da zero
      (_GNU_SOURCE, strings.h). Provato: registrazione + login + movimento sul server vero; `make test` verde.

- [x] Mondo grande e interni (richiesta utente): scripts/art_world.py, 3x3 mappe a tema + interni in map_0_3
      (locanda con bancone "taverna", casa, cappella consacrata); porte = trigger step con TELEPORT in
      data/scripts/mondo.bas (generato, incluso da main.bas); world.cfg (3x4, comparsa 36,38) letto dal client
      e da play.sh; config/server.cfg aggiornato. Nuovi tile 58-80 (interni, cappella, ardesia), mob orso e ragno.
      Provato via protocollo: entrata e uscita dalla locanda. Personaggio dell'utente "graziano" spostato a 36,38.
- [x] Animazione nel client (prima i personaggi scattavano a riquadri con il frame fermo): scorrimento fluido,
      ciclo del passo 1-0-2-0, slancio d'attacco; actor.has_pix/pix_x/pix_y nel motore; sprite_draw ripiega sui
      frame disponibili. Provato con un bot che cammina (screenshot a meta' passo).

- [x] Precisione dei comandi (segnalazione utente: non riusciva a fermarsi davanti a NPG, porte, alberi): un MOVE
      per passo (MOVE_MS 165, prima uno a ogni fotogramma -> passi in coda), il mouse non gira piu' il personaggio
      se non con mouse.facing=1 (il click d'azione orienta verso il puntatore), angoli sul riquadro bersaglio.
- [x] Menu e scorciatoie (richiesta utente): Esc apre il menu (prima chiudeva il gioco), voci "torna al gioco" ed
      "esci dal gioco"; azioni di input ACT_BAG/EQUIP/WORK/PARTY/PROPS (B, E, L, C, P, rimappabili, mostrate nel
      menu); pannello equipaggiamento per posto con scelta dell'oggetto (UI_EQUIP/UI_EQPICK, EQUIP/UNEQUIP).
- [x] Grafica piu' matura (utente: "sembra un disegno delle elementari"):
      * src/engine/light.c: luce dinamica (ambiente per ora/tempo/interni, torcia del personaggio, fuochi, camini,
        candele, finestre accese con tremolio), colori smorzati, vignettatura; meteo: pioggia, neve, nebbia, nuvole,
        lampi. Interni = righe di mappe da indoor_my (world.cfg). Prove: altclient --hour H --weather W.
      * src/engine/font.c: carattere vero con antialiasing (C059 Bold da scripts/art_font.py -> font.bmp/.txt,
        titolo font_title), testo dell'HUD in coda e scritto dopo l'ingrandimento; gfx_panel/gfx_select_bar
        (pannelli scuri con bordo bronzo), gfx_fill_argb e alfa in gfx_blit_scaled.
      * vista piu' larga 15x8.5 riquadri (960x544); case a due piani (proporzioni giuste col personaggio).
- [x] Menu "lavora" con anteprima (richiesta utente): scripts/art_icons.py -> icons.bmp/.txt (armi e armature per
      materiale, lingotti, minerali, materie prime, pozioni, cibo, merci); nomi in italiano, icona, statistiche
      (attacco/difesa, peso, incastonature, livello massimo, effetti) e materiali con posseduto/richiesto.
      Opzione di prova --sel N. NOTA: le ricette "forno" (lingotti) non hanno ancora un forno nel mondo.
- [x] Set di cuoio (segnalazione utente: mancava nell'elenco): recipe_cost_for con MAT_LEATHER per elmo, corazza,
      gambali, stivali, guanti, spallacci (cuoio + strisce, quantita' PLACEHOLDER; niente spada/scudo di cuoio);
      la cassa iniziale da' anche 8 cuoio. Test in test_phase6. Da fare: aspetto del paperdoll per materiale
      (il server manda solo la maschera degli slot, non il materiale).
- [x] Richieste utente: carattere "tipo Times New Roman" (Liberation Serif Regular 17, titoli Bold 30; il C059
      Bold sembrava pixellato), elenco lavori a set per materiale dal cuoio ai metalli pregiati e dalla testa ai
      piedi (poi raffinazioni e mercante), nomi estesi in italiano in borsa/equipaggiamento ("corazza di cuoio,
      livello 1"), pannelli piu' corti per non coprire il registro.
- [x] Elenchi ad albero (richiesta utente) in "lavora" e borsa: gruppi e sottogruppi apribili (invio,
      destra/sinistra), es. Armature -> Armature di cuoio/rame..., Armi -> Spade/Scudi, Materie prime, Cucina,
      Pozioni, Dal mercante; borsa: Indossati, Armature per materiale, Armi, Materie prime, Cibo, Pozioni e cure.
      Prove: --open "Gruppo;Gruppo/Sottogruppo".
- [x] Cucina (richiesta utente): 8 piatti nuovi (carne arrosto, spiedino, stufato x2, polenta, torta di mele,
      macedonia, zuppa di cavolo, pigne tostate) che curano e danno un buff (uno per statistica); carne cruda dai
      lupi (1) e orsi (2); si cucina al fuoco della piazza o ai camini (oggetto "cucina" in locanda e casa).
      Valori PLACEHOLDER. Provato via protocollo: REFINE stufato al camino, USE -> BUFF strength 3 420.
- [x] Fucina: forno fusorio (riquadro 81, foglio tiles 8x11) in piazza accanto alla locanda (oggetto "forno" in
      33,35), luce tremolante nel client. Ora si fanno lingotti, ottone e carbone (prova via protocollo: rame,
      zinco, ottone, carbone OK).
- [x] Aumento di livello degli oggetti (specifica: gemelli identici al banco, 1-5, armature/scudi con i materiali
      della ricetta) reso visibile nel client: gruppo "Aumento di livello" in "lavora" (una voce per coppia di
      gemelli, resta quello indossato) con anteprima livello/attacco o difesa/incastonature prima e dopo e
      materiali; senza coppie la voce spiega la regola. In borsa l'azione si chiama "sali al livello N (gemello)".
      Provato: elmo di cuoio indossato 1->2 (cuoio e strisce consumati, resta indossato), spada di rame 1->2.
- [x] Icone piccole (icons_small.bmp, 20 px, da art_icons.py) nelle righe di borsa, lavora ed equipaggiamento.
- [x] Aspetto per materiale: il server manda "GEARMAT obj m0..m7" (materiale per slot) a tutti; il metallo degli
      strati del paperdoll e' in grigio puro e il client lo tinge per materiale (MAT_RAMP: rame, zinco, piombo,
      ottone, acciaio, argento, oro, acciaio bianco, acciaio prezioso); il cuoio ha fogli propri
      (<pezzo>_leather.bmp, cuffia helmet_leather.bmp).
- [x] Animazione d'attacco: fogli del personaggio a 5 frame (3 di passo + carica e fendente con la lama lungo la
      posa), "SWING obj dir" trasmesso quando un giocatore colpisce (mob o PvP) e quando un mob attacca: gli
      altri client vedono il colpo. Mob e NPG restano a 3 frame (slancio senza frame dedicati).
- [x] Borse e tasche (richiesta utente, scelte confermate): un posto per ogni pila d'inventario e per ogni oggetto
      costruito non indossato (monete e chiavi esclusi); tasche 5 posti (hand_slots) + borse INDOSSATE, al
      massimo 2 (EQUIP/UNEQUIP di una borsa; righe "borsa 1/2" nell'equipaggiamento). Senza posto: ERR borsa
      piena (raccolta, cucina, forgia, acquisto, gemme, semi); drop dei mob e doni a terra ai piedi (EV FULL);
      PICKUP prende solo quello che entra. BAG ha in fondo il numero di borse indossate. test_items aggiornato.
- [x] Lavora: accanto a ogni voce quante se ne possono fare "[N]" (grigio se 0), "con quello che hai: N".
- [x] Grafica in stile gotico (richiesta utente "tipo Diablo 2": stile del genere, disegni originali):
      fusione irregolare dei bordi tra terreni (render.c blend_ground, frange disattivate), macchie di luce a
      grande scala (light_grime), contorni morbidi (artlib SOFT_OUTLINE), pannello di pietra in basso con
      ampolle di vita e carico, cintura 1-4 (ACT_BELT1..4) e registro, pannelli dei menu in cuoio, nomi colorati
      per fascia di materiale, menu tasti in due colonne. Domande aperte in DOMANDE_E_RICHIESTE.md.

## Sessione 2026-12-22 (notte, lavoro autonomo; domande in DOMANDE_E_RICHIESTE.md)
- [x] Finestra ridimensionabile (X11): il disegno si adatta alla finestra mantenendo le proporzioni (bande nere),
      mouse riportato alle coordinate del disegno (platform_x11.c fit/to_buffer, ConfigureNotify);
      plat_window_set_buffer cambia la misura del buffer senza riaprire la finestra (EX-OS: solo misura).
- [x] Opzione "risoluzione" nel menu (UI_RES, --ui res): 640x360 ... 2560x1440 con il numero di celle visibili;
      si applica subito (apply_resolution ricrea scr/hud/luce) e si salva in video.resolution.
- [x] Carattere gotico UnifrakturMaguntia (SIL OFL, data/fonts) per titolo "Altworld" e intestazioni dei pannelli
      (font_head.bmp, gfx_text scala 3 -> ui_head).
- [x] Personaggi 3D renderizzati con Blender (proposta approvata): scripts/blender_chars.py (modello a pezzi rigidi,
      strati del paperdoll come collezioni, corpo in holdout, AOV "metal" -> grigio puro per la tinta del client),
      scripts/art_chars3d.py (riduzione a 64x128, chiave magenta, bordo morbido, ombra), `make chars3d`; genart usa
      i render di build/chars3d se ci sono. Mob 3D (lupo, orso, ragno) con pose d'attacco 3-4 (client: sheet_frames
      anche per mob e NPG). Fogli del personaggio a 11 frame: 5-6 taglio (ascia), 7-8 scavo (piccone), 9-10 a mano.
- [x] Oggetti del mondo in 3D (props.bmp: roccia, macerie, ceppo, albero secco, humus, sacco, pianta 0-2,
      alberello, albero vecchio) dallo stesso script Blender (strati prop_*, una posa); art_chars3d.build_props.
      Opzione di prova del client --send CMD [--send-at N] (comando al server prima della foto).
      Albero grande delle mappe in 3D (strato tile_tree 3x4 riquadri, tagliato in tronco 2 e chioma 3, 9-16 di
      tiles.bmp da art_chars3d.build_tree_tiles).
- [x] Animazioni di lavoro (specifica): WORKANIM obj tipo dir dal server (taglio/scavo in player_gather, scavo
      nella semina, a mano in raccolto/CRAFT/REFINE/CUTGEM/FUSE), cn_work_pop, anim_work nel client (WORK_MS 520);
      nelle pose di lavoro lo strato dell'arma (attrezzo) si disegna anche senza arma.
- [x] Stamina (specifica: base 100, rigenerazione F+A+I): sta/stamax nel server, costi stamina_attack (8) e
      stamina_heavy (6), stamina_regen (4/s) x moltiplicatore x ripresa dell'intelletto; "ERR sei senza fiato";
      riga STA, cn_stamina; ampolla destra = vigore (verde). Test nuovo test_stamina (anche WORKANIM).
- [x] Velocita' dall'agilita' (specifica): move_speed_pct +0,1%/punto max 60% (segnaposto), accumulatore dei tick
      nel server, MOVE e interpolazione del client alla stessa velocita'; verifica in test_phase6.
- [x] Interfaccia che cresce con la risoluzione: g_ui = ui_scale_for(altezza) (2 a 960x544, 4 a 1920x1080),
      caratteri font/font_head/font_title anche _x3.._x6 (art_font.build_all), icone ingrandite (icons_rescale);
      prima a 1920x1080 il testo diventava minuscolo nella finestra.
- [x] Richiesta di soccorso (specifica): il server annuncia "HELP obj nome" quando un giocatore diventa inabile
      e "HELPEND obj" quando si rialza (anche a chi entra dopo); il client scrive "x chiede soccorso!" nel registro
      e fa lampeggiare SOCCORSO sopra l'inabile. Verifica in test_pvp.
- [x] Indirizzo del server nelle opzioni del client: campo "server" nella schermata di accesso e voce "server" nel
      menu (vale dal prossimo accesso); salvato in server.address, predefinito localhost:2912 (porta libera, non in
      /etc/services). --connect lo sostituisce per una volta e non e' piu' obbligatorio. Porta predefinita del
      server e di play.sh: 2912 (ALTWORLD_PORT la cambia, e allora play.sh passa --connect al client).
- [x] Editor con il carattere del client: alteditor carica font.bmp/font.txt dalla cartella del mondo e devia
      gfx_text con gli agganci (senza atlante resta il carattere a pixel).
- [x] Avvio da qualsiasi cartella: plat_chdir_app_root (cartella del programma o bin/..) in client, server senza
      argomenti ed editor; alteditor senza argomenti apre data/maps 0 0 con le dimensioni da world.cfg.
      Nota: il controllo "il coniglio scappa" di test_stamina e' fallito una volta con la macchina carica (4/4 OK dopo).
- [x] Locanda viva: oggetti "png_<tipo>" del file eventi -> NPG del paese (folk_t: locandiere fermo dietro al
      bancone, cameriera che gira fra gli oggetti "tavolo" e si volta a servirli); dialogo TALK/OFFER/TALKEND
      (client: elenco con il nome di chi parla, #CLOSE chiude), INN room / INN buy piatto; scala (tiles 82-83,
      World.stairs, trigger sali_/scendi_ in mondo.bas) verso le camere al piano di sopra (mappa 0,3) con 4
      letti: con la stanza l'azione sul letto mette a riposo (STATE rest, "z z z" nel client), guarigione e
      stamina x inn_rest_mult subito; passo, azione o colpo svegliano, a piene forze ci si sveglia da soli.
      Prova in test_inn; reso robusto il controllo del coniglio in test_stamina (attende fino a 3 s).
- [x] Mob aggressivi davvero: il voto era l'unico attacco (ogni 5 s, solo se adiacenti); ora attacco normale
      autonomo (tabella MOB_KINDS: lupo raggio 6, passo 160 ms, colpo ogni 1,5 s, 2,5 x livello; ragno 5/220/1,8 s/2;
      orso 4/260/2,6 s/4 e voto ogni 10 s) e il voto resta la mossa speciale (5 x livello + effetto nel tempo).
      Inseguimento che aggira gli ostacoli, guinzaglio a 12 riquadri da casa, niente aggressione nelle zone
      consacrate. mob_attack_pct in server.cfg (0 = spento). Verifica in test_mobs (MOBHIT con 0 votanti).
- [x] bin/ contiene solo altserver, altclient, alteditor: test, genbmp, genassets, mapsql e phase1_demo vanno in
      build/bin/ (rpath $ORIGIN/../../lib); make test e play.sh reset-world aggiornati.
- [x] Camminata a 4 tempi: pose 11-12 (gamba che passa sotto il corpo, bacino piu' alto) nei fogli 3D umani e
      NPG; il client cicla 1, 11, 2, 12 e torna a 1, 0, 2, 0 con i fogli che non le hanno (mob, 2D).
- [x] Coniglio (specifica: preda, "poco piu' grande di un piede"): mob passivo, scappa entro 3 riquadri alla velocita'
      del passo (va rincorso correndo), non vota e non attacca, 6 HP per livello, carne + pelle. Spawn nei campi,
      nel prato e nella foresta (art_world). Modello Blender dal quadrupede (orecchie lunghe, coda a batuffolo).
      Nome in color sabbia invece che rosso. Provato in test_stamina.
- [x] Mob con riquadro da 96 px (i quadrupedi di profilo uscivano dai 64 px): sprite_sheet.ox + "anchor_x" nel
      .meta (sprite_load_meta), art_chars3d scrive mob_*.meta quando il render e' piu' largo.
- [x] Corsa: azione ACT_RUN (Maiusc, rimappabile, "corri"), MOVE d 1; server run_speed_pct 160 e stamina_run 2
      per passo (cfg), niente ricarica mentre si corre; il client accelera l'interpolazione. Provata in test_stamina.
- [x] Guarigione naturale (specifica: l'intelletto ne aumenta la velocita'): 10 s dopo l'ultimo danno la vita risale
      di hp_regen_permille (5 = 0,5%/s, segnaposto) x (1 + heal_speed_pct); spenta nei test, provata in test_stamina.
- [x] Cintura a scelta: "metti nella cintura N" sui consumabili in borsa (ordini locali #BELT), belt.1..4 nella
      configurazione; i posti vuoti si riempiono da soli.

## Sessione 2026-12-22 (pomeriggio)
- [x] Prove in parallelo: ogni test ha il suo database (altworld_t_<nome>), `make test` li lancia insieme
      (TEST_JOBS=6), `make run-<nome>` ne lancia uno. DB di prova spostato in build/testdb con --debug-no-sync (prima
      un fsync per ogni DDL: suite di circa 90 s e fallimenti casuali; ora 15-30 s). Il vecchio test/db non serve piu'.
      test_phase4 attende le risposte invece di pause fisse.
- [x] Cameriera: a volte sceglieva come meta il posto in cui era gia' e restava ferma (test_inn instabile).
- [x] Armi da mischia (domanda 3, proposta A): ascia, mazza, pugnale, lancia. Dati in rules.c `weapon_find` (attacco,
      peso, cadenza, stamina, portata, critico, penetrazione, ricetta: PLACEHOLDER); scudo solo con spada, pugnale e
      lancia (ascia e mazza lo fanno riporre); abilita' separata per arma; lancia a 2 riquadri (mob e PvP) se il primo
      e' libero. Protocollo: "WEAPON obj tipo|-". Client: gruppi nel menu "lavora", icone, fogli weapon_<tipo>.bmp.
      Prova nuova test_weapons, regole in test_phase6.
- [x] Pose 13-14 (affondo) nei fogli 3D umani; lancia con riquadri da 192 px (weapon_spear.meta). Per rifare solo
      alcune pose: CH_FRAMES=13,14 blender -b --factory-startup -P scripts/blender_chars.py -- build/chars3d <strati>.
- [x] Aspetto proprio per locandiere e cameriera (build_folk in blender_chars.py, npc_locandiere.bmp e
      npc_cameriera.bmp, folk_sheet nel client). Render ripartibile con CH_RESUME=1; SKIP salta le pose mai mostrate.
      Il server gia' acceso va riavviato (scripts/play.sh stop, poi scripts/play.sh) per avere le armi nuove.

## Prossimi passi (ordine scelto)
18c. Grafica, eventuali: frame d'attacco anche per mob (lupo, orso, ragno) e NPG.
19. Ancora da decidere con l'utente (i valori provvisori sono in README, "Interpretazioni e segnaposto"):
    localita' meteo per mappa, armi a distanza (quelle da mischia ci sono), drop dei mob oltre
    pelliccia e monete, prezzi definitivi. Tutto il punto 20 (combattimento, valuta, meteo) e' fatto e testato.

## Sessione 2026-12-22 (sera): compilazione su Windows (MSYS2)
Richiesta dell'utente: tutto il progetto compilabile in MINGW32, MINGW64 e UCRT64. Istruzioni in README, "Windows".
- [x] `platform_win32.c` (file, tempo, thread, Winsock) e `platform_gdi.c` (finestra GDI, tasti, mouse, rotella).
- [x] `win.mk`, incluso dal Makefile quando si e' in MSYS2 (o con WIN=...): cartelle bin/<ambiente> e build/<ambiente>;
      `scripts/win_dlls.sh` copia accanto ai programmi le DLL non di sistema.
- [x] `common/sha512crypt.c`: hash "$6$" uguali a libcrypt (che MinGW non ha), quindi database condivisibile; test_crypt.
- [x] MINGW32 con SSE2: con la FPU x87 gli arrotondamenti cambiavano le regole (critico dalla fortuna, test_phase6).
- [x] `db_socket=host:porta` (TCP), `TESTDB=host:porta` per `make test`; certificato TLS non richiesto su 127.0.0.1.
- [x] Test resi robusti (non era Windows): test_weather (buffer non inizializzato), test_stamina (coniglio nell'angolo),
      test_npc e test_mobs (attese fisse). Con il disco molto occupato la suite Linux puo' ancora cadere a caso:
      in quel caso usare TESTDB verso una MariaDB con i dati in RAM.
- Verificato da Linux con i compilatori MinGW di Debian e Wine 10: 26 prove su 26 nei tre ambienti, server dedicato e
  client in rete. NON ancora provato in un vero MSYS2 su Windows. MINGW64 provato con il connettore dell'utente
  (install_mingw64), UCRT64 con il pacchetto MSYS2, MINGW32 con il vecchio pacchetto 3.3.8: la compilazione del
  connettore a 32 bit descritta nel README non e' stata eseguita.
