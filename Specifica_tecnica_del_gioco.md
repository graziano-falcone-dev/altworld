# Specifica tecnica del gioco

Oct 11, 2026 · @Graziano

## Panoramica e decisioni architetturali

RPG 2D multiplayer persistente, vista dall'alto su griglia quadrata con movimento a 4 direzioni, costruito su un motore grafico scritto da zero. Questo documento è il compito completo per l'implementazione in locale con Claude Code: ogni regola e formula è già decisa, tranne quelle elencate in "Punti ancora aperti".

Decisioni fissate:

- Motore grafico da zero, esposto come libreria dinamica condivisibile da più applicazioni (.so su Linux). Nessun motore esistente (Unity e simili scartati).
- Primo ciclo di sviluppo solo su Linux con MariaDB. EX-OS è rimandato, ma il codice deve restare portabile: tutto il codice di sistema passa da un layer `platform.h` con implementazioni separate (`platform_linux.c`, in seguito `platform_exos.c`) per rete, thread e sincronizzazione, file e memoria.
- Linguaggio C, coerente con gf\_basic e con EX-OS.
- Vista top-down ortogonale, 4 direzioni (su, giù, destra, sinistra). Scartati isometrico, rotazione della mappa, esagoni e ottagoni.
- Server completamente autoritativo: logica, collisioni, eventi e stato stanno sul server; il client mostra l'ambiente e invia input. Trasporto TCP.
- Scripting in BASIC classico con l'interprete gf\_basic già esistente.
- Non esiste la magia: al suo posto chimica, fisica e abilità.
- Non esiste il livello del personaggio: statistiche e abilità crescono con l'uso.

Il programma esiste in tre modi di esecuzione, con lo stesso codice di rete:

| Modo | Descrizione | Limite giocatori |
| --- | --- | --- |
| Solo client | Si collega a un server | n/a |
| Client + server | Un client ospita la partita | Basso, condivide le risorse con il rendering |
| Server dedicato | Senza grafica, mondo persistente senza fine | RAM e CPU della macchina |

## Directory, database e configurazione

L'aspetto è modificabile dal client, le regole no: grafica e mappe visive sono file, mentre collisioni e percorsi stanno nel database del server.

```
bin/                  eseguibili (client, server, editor)
lib/                  librerie dinamiche (motore grafico)
data/background/      immagini di sfondo (livello 0, scorrevoli)
data/3dimg/           personaggi, NPG, oggetti, alberi e tutto ciò che ruota (4 viste)
data/database/        dati di gioco (eventi, personaggi, livelli e altro)
```

- **File**: immagini BMP e file delle mappe (tile e layer visivi), impostazioni e configurazioni base di client e server, compresa la configurazione dei tasti.
- **Database MariaDB** (protocollo SQL): tutto l'ambiente di gioco, cioè percorsi e collisioni, eventi, personaggi, NPG, inventari, stato del mondo, piante e timer.
- Il nome "3dimg" indica solo oggetti con più viste (4 direzioni). Sono sprite 2D, non modelli 3D.
- Su EX-OS non c'è ancora un database: la questione è rimandata al porting di MariaDB.

## Motore grafico: livelli, griglia e mappe

Il motore è un tile-engine a più livelli, con sprite che si muovono tra i livelli (sopra il terreno, sotto le chiome). Tenere separati rendering, logica ed eventi, collisioni.

**Livelli**

| Livello | Contenuto | Note |
| --- | --- | --- |
| 0 | Territorio, sfondo scorrevole | Il motore verifica se esiste una mappa adiacente e la carica |
| 1-2 | Terreno, percorsi, strade, fango, acqua | Alcuni sono attraversabili |
| 3 | Rocce, alberi (tronco), casse, oggetti | Interagibili |
| 4-5 | Chiome degli alberi | Il personaggio passa sotto |

Il personaggio si muove tra il livello 0 e il livello 5. Scale, ponti e scatole lo portano ai livelli 2, 3 o 4.

**Livelli logici**, ognuno con eventi propri:

- Punti di sovrapposizione: quando un oggetto vi passa sopra scatta un evento (teletrasporto, entrata, uscita).
- Contatto esterno: scatta all'avvicinamento o a contatto avvenuto. Un oggetto bloccato dal contatto può attivare funzioni prima non disponibili (porta chiusa, oggetto usabile).
- Oggetti casuali sovrapponibili, per esempio una bottiglia con la funzione "raccogli".
- Livello superiore, sopra il personaggio, con eventi automatici.

**Riquadri e slot**

- Ogni riquadro ha 9 sotto-slot per ogni livello, indipendenti tra loro. Il personaggio occupa un riquadro.
- Gli slot funzionano come uno stack libero. Quando un riquadro è pieno, l'oggetto successivo trabocca nel riquadro adiacente libero più vicino, anche a runtime.
- La dimensione in pixel del riquadro dipende dal progetto o dalla mappa.
- Ogni oggetto può avere una funzione, un evento o uno scopo assegnato.

**Mappe**

- Ogni mappa è una griglia fissa di 26x26 riquadri, con coordinate alfanumeriche A1-Z26.
- Il mondo è una griglia quadrata di mappe (3x3 = 9, 4x4 = 16, 5x5 = 25, e così via). Ogni mappa conosce i vicini N/S/E/O dalla propria posizione numerica.
- Una mappa si carica solo quando diventa adiacente, con scorrimento continuo. Se il file adiacente non esiste, il personaggio si ferma al bordo.
- Due mappe adiacenti si comportano come un'unica area continua (per esempio 26x26 e 26x26 diventano un'area contigua più estesa), pur restando file separati.
- Tile e layer visivi sono file (BMP e file mappa). Percorsi e collisioni stanno nel database del server, così il client può cambiare l'aspetto ma non le regole.
- Gli interni delle case sono mappe normali con aspetto diverso, raggiunte da un teletrasporto nascosto dall'animazione di entrata o uscita dalla porta.

**Immagini**: BMP non compresso, con colore chiave puro riservato per la trasparenza (per esempio magenta `#FF00FF`, mai usato nelle palette reali). Il blit salta i pixel di quel colore.

## Sprite, animazioni e paperdoll

Gli sprite sono fogli BMP (sprite sheet) tagliati dal motore a rettangoli fissi. Un BMP non ha facce native: la griglia è una convenzione del motore.

**Formato**

- Riquadro di personaggio, albero e animale in mappa: 32 px di larghezza per 64 px di altezza, rettangolare, con sagoma ritagliata dal colore chiave.
- Quattro direzioni per tre frame di animazione. Convenzione di taglio: la colonna è il frame (`src_x = frame * 32`), la riga è la direzione (`src_y = direzione * 64`). Un foglio di sola camminata misura 96 x 256 px.
- Animali: in mappa hanno le dimensioni del personaggio, ma negli sprite di combattimento e interazione hanno disegno e scala propri (coniglio poco più grande di un piede, lupo quasi come un uomo, orso quattro volte). Servono quindi metadati per ogni asset (larghezza e altezza del riquadro, numero di frame), non dimensioni fisse nel motore.
- Alberi: in mappa occupano due o più riquadri. Tronco interagibile (taglio), chioma attraversabile (livelli 4-5).

**Animazioni richieste** (ogni azione nelle 4 direzioni, salvo dove indicato)

- Camminata.
- Arrampicata su scala, corda e muro (direzioni e varianti da definire, vedi punti aperti).
- Combattimento, diverso per categoria di arma.
- Raccolta, creazione (crafting), scavo, taglio degli alberi.
- Coltivazione: riusa scavo, crafting, taglio e raccolta in base allo stadio di maturazione.

Le animazioni sono divise in 3-4 file BMP per entità (per esempio movimento, azioni di raccolta e produzione, combattimento, arrampicata). Il numero esatto si fissa durante l'implementazione.

**Paperdoll**: corpo base più layer di equipaggiamento sovrapposti per trasparenza, tutti sulla stessa griglia, stessi frame e stesse direzioni, allineati pixel per pixel.

- Armature: 5 layer indipendenti (elmo, corazza, stivali, bracciali, guanti). La corazza copre visivamente anche pantaloni, gonna e spalline, che restano oggetti distinti nell'inventario. Il layer è visibile se il pezzo è equipaggiato.
- Arma: un layer, con animazione di combattimento diversa per categoria.
- Scudo: layer indipendente, utilizzabile solo con spada a una mano, pugnale o lancia.

## Scripting con gf\_basic ed eventi

**Linguaggio**: BASIC classico con tipi obbligati dal suffisso (`nome$` stringa, `nome%` intero), tramite l'interprete gf\_basic già esistente. L'interprete è un oggetto thread-safe con registrazione di funzioni C esterne (`gf_basic_create/destroy`, `gf_basic_run`, `SYSRETURN_STRING`, `SYSRETURN_VALUE`) e un mutex per istanza. Verificare se gestisce già i suffissi `$` e `%`, altrimenti aggiungerli. Su EX-OS il mutex pthread andrà sostituito con primitive proprie.

Il motore espone allo script tutte le sue funzioni (per esempio `MOVE`, `TELEPORT`, `ANIMATION`) come funzioni C registrate.

**Organizzazione**: un file globale come punto d'ingresso, con istruzione `INCLUDE` per spezzarlo in più file (per mappa, categoria o NPG). A runtime tutte le subroutine condividono un solo spazio dei nomi. Le subroutine seguono la convenzione `ON_<TRIGGER>_<nome>()`:

```basic
SUB ON_TOUCH_entratacasa1()
    ANIMATION(OPEN_DOOR)
END SUB
```

**Modello di esecuzione**

- Eventi attivi e autonomi (per esempio un NPG che pattuglia o decide): un processo separato (thread del sistema), che comunica con il motore centrale.
- Eventi chiusi, a singola azione (aprire una porta, raccogliere, combattere): una coroutine leggera.
- Ogni entità attiva (personaggio, NPG, giocatore, nemico) è un processo autonomo sul server.

**Modalità degli eventi**: il tipo di finestra (modale) decide il comportamento, non un semplice flag.

- Modale non bloccante (avvisi, scelte rapide durante il gioco libero, per esempio un attacco di nemici): il mondo continua. Non agire in tempo ha conseguenze, perché i nemici e gli altri giocatori proseguono.
- Modale bloccante (dialoghi di trama, configurazione, scelte obbligate): tutto si ferma, personaggio, NPG ed eventi asincroni, finché il modale non si chiude. In rete questo vale solo per il client del giocatore interessato: il server e gli altri giocatori non possono fermarsi.

## Rete, server e input

**Rete**

- Server autoritativo: il client fa solo ciò che il server permette, mostra l'ambiente e comunica in modo costante. Nessuna predizione lato client e nessuna logica duplicata.
- TCP, per consegna garantita. Se il client non risponde il server prosegue, e il client si aggiorna alla riconnessione.
- Server e client compilabili su Linux ed EX-OS, tramite il layer `platform.h`.
- Mondo persistente senza fine: il server crea la partita e non esiste una fase finale come nel gioco singolo.
- Un client può anche essere un'istanza locale con server integrato (numero di giocatori limitato).

**Carico dei mob e voto distribuito**: vedi la sezione NPG, proprietà e mob.

**Input**

| Azione | Tastiera | Mouse |
| --- | --- | --- |
| Su, giù, sinistra, destra | Frecce oppure W, S, A, D | Il puntatore indica la direzione |
| Azione | Z | Click sinistro |
| Menu e selezione | X | Click destro |

- Il mouse non seleziona un bersaglio a distanza: indica la direzione del personaggio e il click agisce sul riquadro davanti al personaggio, come Z.
- Tastiera e mouse possono essere usati insieme nello stesso istante.
- Menu opzioni con area dedicata per cambiare i tasti di tastiera e mouse. La configurazione si salva nel file di configurazione (un file unico per installazione).
- Il supporto joypad è accantonato ma l'architettura del rebind va predisposta a tre categorie di dispositivo (tastiera, mouse, joypad).

## Statistiche, abilità e progressione

Non esiste un livello del personaggio. Le statistiche crescono compiendo azioni: zappare e scavare minerali alzano forza e stamina, la caccia alza agilità e destrezza. Alcune prede vanno inseguite e la velocità dipende dall'agilità.

**Statistiche**

| Stat | Effetti |
| --- | --- |
| Destrezza | Aumenta la probabilità di parata e di colpo a segno (a breve e a lunga distanza), e la probabilità di stat bonus in crafting, coltivazione e scavo |
| Agilità | 30 punti = +1% di destrezza di base. Velocità di spostamento e lunghezza dei salti. Riduce il danno da caduta. 5 punti = +0,1% al numero di colpi eseguibili e al numero di colpi parabili |
| Forza | Aumenta il carico trasportabile e il peso utilizzabile di armi e armature. Se la forza compensa il peso dell'equipaggiamento, ogni 4 punti in più danno +0,2% alle stat di armatura e arma |
| Intelletto | Aumenta la probabilità di riuscita del crafting (oggetti, armature, strumenti) e la capacità di leggere e scrivere progetti. 3 punti = +0,1% di parata e di colpo a segno. 6 punti = durata dei DOT ridotta di 0,3 secondi. 8 punti = +0,1% di velocità di guarigione e di ripresa di energia |
| Vitalità | Valore derivato: base + 0,3% per punto di forza + 0,2% per punto di intelletto + 0,1% per punto di agilità e di destrezza |
| Stamina | Base 100. Rigenerazione +0,3% per ogni punto di forza, agilità e intelletto, sommati |
| Fortuna | Stat esistente (riceve livelli oltre il cap delle abilità), effetto da definire |

**Effetti nel tempo (DOT)**: veleno, emorragia, ustione e congelamento tolgono vita al secondo in base alla potenza, per una durata limitata. Meno dura l'effetto, meno danno si subisce. Gli stat riducono la durata (vedi intelletto).

**Carico**: capacità base di 30 punti di peso, indipendente dal numero di oggetti. Armi, armature e scudo indossati contano. Pesi per pezzo di armatura:

| Pezzo | Leggera (cuoio) | Ibrida (rinforzata) | Pesante (metallo) |
| --- | --- | --- | --- |
| Elmo | 2 | 5 | 8 |
| Corazza | 4 | 7 | 10 |
| Stivali, guanti, bracciali, spalline | 1 | 3 | 6 |

**Danno da caduta** (percentuale della vita, somma cumulata di 10, 10, 20, 30, 50): 1 m = 10%, 2 m = 20%, 3 m = 30%, 4 m = 60%, 5 m = 110%, cioè morte (tetto al 100%). L'agilità sposta in avanti la soglia: 200 punti permettono di sopravvivere anche a cadute oltre i 6 m, 400 punti a 7 m, e così via (formula esatta da definire).

**Abilità e esperienza**: ogni arma o attività ha il proprio livello, che cresce con l'uso. Categorie di combattimento:

- A distanza: archi, balestre, fucili, pistole, archibugi.
- Mischia a lunga portata: lance, coltelli da lancio, boomerang, spade lunghe.
- Mischia ravvicinata: spade, spade corte, machete, asce, mazze, spada a due mani, bastone, daga, pugnali.
- Corpo a corpo: pugni, calci, testate, morsi, prese.

L'abilità parte da livello 0, dove si accumulano 30 punti esperienza senza alcun effetto (30 colpi andati a segno o mancati). Raggiunti, si passa al livello 1, il primo utile in combattimento. Il costo di ogni livello successivo è il costo precedente più un terzo, arrotondato per difetto a ogni passaggio:

```latex
xp(n) = xp(n-1) + \lfloor xp(n-1) / 3 \rfloor, \quad xp(1) = 30
```

Livelli 1-10: 30, 40, 53, 70, 93, 124, 165, 220, 293, 390. Non c'è un livello massimo: oltre il cap di un'abilità, i livelli aggiuntivi vanno a forza, fortuna, agilità, destrezza o intelletto, secondo l'attributo che serve a quell'abilità.

## Equipaggiamento, crafting, materiali e gemme

**Raccolta delle materie prime**: tagliare alberi (legna), scavare rocce (pietre e minerali), caccia normale, caccia ai mostri. Ogni mappa ha una frequenza di comparsa di rocce e tipi di alberi. Alberi, rocce e animali ricompaiono con lo stesso meccanismo di timer dei nemici, in base alla rarità: alberi e animali ricompaiono più in fretta e sono più diffusi. Argento e oro sono rari, l'oro due volte più raro dell'argento.

**Pelle**: l'animale lascia una pelliccia grezza, che si lavora in 1 pezzo di cuoio (rapporto 1:1). Da 1 pezzo di cuoio si ricavano 5 strisce di pelle. Le strisce servono per i manici; le armature leggere usano i pezzi di cuoio.

**Metalli**: rame, zinco, piombo, argento, oro; leghe: ottone (rame + zinco), acciaio (ferro + carbonio), acciaio bianco (acciaio + argento), acciaio prezioso (acciaio + oro). Acciaio bianco e acciaio prezioso valgono 5 e 10 volte l'acciaio dal venditore.

**Ricette (livello 1)**

| Oggetto | Materiali |
| --- | --- |
| Spada (rame, zinco, piombo, ottone, acciaio) | 5 lingotti + 5 strisce di pelle |
| Spada di acciaio bianco | 5 lingotti di acciaio + 5 lingotti d'argento + 5 strisce di pelle |
| Scudo | Tavole di legno, rinforzato con 3 lingotti |
| Guanti, stivali, spalline | 3 lingotti |
| Corazza (busto), pantaloni | 5 lingotti |
| Elmo | 4 lingotti |
| Borsa | 3 pezzi di cuoio |

Le armature leggere seguono lo stesso conteggio ma con cuoio; i dettagli arrivano in una fase successiva.

**Livelli degli oggetti (1-5) e fusione**: per salire di livello servono un banco di lavoro e un oggetto gemello identico (stesso tipo, materiale e livello). Rame livello 1 + rame livello 1 danno rame livello 2; per il livello 3 servono due oggetti di livello 2, e così via fino a 5. Per scudi e armature servono in più i lingotti e le materie prime della ricetta a ogni fusione.

**Slot per gemme**

| Materiale | Livello 1 | Per livello successivo | Livello 5 |
| --- | --- | --- | --- |
| Rame, zinco, piombo, ottone, acciaio, argento, oro | 0 | +1 | 4 |
| Acciaio bianco | 1 | +1 | 5 |
| Acciaio prezioso | 2 | +2 | 10 |

**Gemme**

- Comuni: ambra, quarzo, onice, pietre fluviali. Si trovano in giro e con la pesca.
- Non comuni: rubini, berilli, quarzi pregiati e altre pietre preziose, solo scavando in miniera.
- Rare: solo dal taglio di gemme non comuni di grossa taglia.
- Le gemme vanno lavorate e incantate prima di essere incastonate. Il bonus è fisso o percentuale: quarzo lavorato +1 punto, ambra lavorata +5 punti, diamante (pietra bianca) lavorato +5%.
- Composte: gemme rare tagliate per combaciare. Il livello è quello del gioielliere.

| Gemma composta | Gemme rare | Livello gioielliere | Stat |
| --- | --- | --- | --- |
| A tre | 3 | oltre 50 | 3 + 1 |
| A quattro | 4 | 75 | 4 + 1 |
| Pentagemma | 5 | 110 | 5 + 1 |
| Esagemma | 6 | 150 | 6 + 1 |
| Octagemma | 8 | 200 | 8 + 1 |
| Rosa | 15 | 250 | 15 + 5 |

La rosa è l'unica che prende un nome: la prima configurazione inedita chiede un nome al creatore, e chiunque crei in seguito la stessa configurazione la riceve con quel nome. Raccomandato un filtro anti-offese, perché il nome è visibile a tutti.

**Buff**: cibo e pozioni danno buff temporanei. Gli oggetti costruiti danno stat maggiorate permanenti finché sono usati o indossati, oppure buff castati con un tempo di ricarica proprio dell'oggetto.

**Borsa**: si costruisce dalla prima caccia con 3 pezzi di cuoio, livello 1, 5 slot. Livello massimo 20. Gli slot crescono con la regola seguente, senza bonus:

```latex
slot(n) = slot(n-1) + n + bonus, \quad slot(1) = 5
```

Senza bonus: livelli 1-5: 5, 7, 10, 14, 19; livelli 6-10: 25, 32, 40, 49, 59; livelli 11-15: 70, 82, 95, 109, 124; livelli 16-20: 140, 157, 175, 194, 214. Il bonus dipende dall'abilità dell'artigiano e dalla qualità della borsa di partenza, e si porta dietro ai livelli successivi. Superato il livello 5 compare una riduzione del peso globale degli oggetti contenuti: 0,6% al livello 6, poi raddoppia a ogni livello (1,2%, 2,4%, 4,8%...) fino al tetto del 100%. Ai livelli 10, 15 e 20 si aggiunge uno slot per una pietra di stat, con le stesse gemme di armi e armature.

## Tempo, stagioni, agricoltura e meteo

Il gioco usa tre scale temporali indipendenti, tutte basate sull'orologio reale del server e valide anche a server spento o giocatore offline.

| Scala | Durata | Governa |
| --- | --- | --- |
| Giorno, notte, stagioni reali, meteo | 1:1 con il tempo reale (le 24 ore reali sono le 24 ore di gioco); le stagioni seguono il calendario del server | Luce, aspetto del paesaggio, meteo |
| Anno agricolo | 1 anno di gioco = 24 ore reali, 4 stagioni (circa 6 ore reali ciascuna) | Semina, crescita e raccolta |
| Alberi | 1 minuto reale = 1 anno | Invecchiamento degli alberi |

Per le piante conviene salvare nel database il momento della semina e calcolare lo stato per differenza con il tempo reale quando serve, senza un ciclo di aggiornamento per ogni pianta.

**Agricoltura**

- Giardini coltivabili si creano con l'editor, anche in gioco. Si pianta un seme e la pianta cresce e dà frutti.
- Piante perenni (alberi): si piantano una volta, impiegano un intero anno di gioco per crescere e dal secondo anno fruttificano ogni anno nella stagione propria. Il melo si semina in qualsiasi stagione, germina in primavera, fruttifica la primavera dopo e dura 20 anni di gioco. Il pino (pinoli) dura 100 anni di gioco e dà anche legna.
- Piante annuali: vanno piantate nella stagione corretta e raccolte nella stagione di riferimento, durano un anno e poi spariscono. Il pomodoro si semina in primavera e si raccoglie in estate e autunno; il cocomero si semina in estate e si raccoglie in autunno e inverno.
- Alcuni alberi fruttificano d'estate, altri d'autunno, altri sono attivi in inverno con semi pronti in primavera.
- Estrattore di semi: macchina posizionabile come il banco di lavoro e costruita al banco di lavoro. La resa varia per frutto: mela 1 seme, cavoli 2, cocomero 5, pomodoro 9, carote 9, pannocchia 9.
- Ogni frutto ha stat diverse, che cambiano in base a come si combinano per fare cibo, pozioni e perfino oggetti costruiti.
- La coltivazione riusa le animazioni di scavo, crafting, taglio e raccolta, secondo la fase di maturazione.

**Alberi spontanei**: le querce invecchiano di 1 anno al minuto. Gli alberi normali a 50 anni seccano, lasciando legna secca, poi marciscono lasciando humus, da cui nascono nuovi alberi. Le querce secolari richiedono livello minimo 50 per essere tagliate, quelle millenarie livello 200. Gli alberi comuni li taglia chiunque.

**Meteo**

- Il server sceglie la località di riferimento e legge il meteo da un servizio pubblico online, replicandolo nel gioco. Tutti i giocatori della zona vedono lo stesso meteo; la località non la decide il client.
- Zone fredde innevate d'inverno; zone calde con alberi spogli anche senza neve. Pioggia e nuvole possono comparire a ogni rotazione giornaliera.
- Il meteo può innescare eventi: comparsa di mob e di world boss, raccolta di funghi e di altre piante selvatiche stagionali.
- La logica che decide gli eventi atmosferici dipenderà da un'analisi dell'intero mondo; sarà definita in seguito.

## NPG, proprietà, mob e voto distribuito

**NPG e fedeltà**

- Tipi: mercenario (assoldato), schiavo (comprato dal venditore di schiavi), golem (costruito con l'alchimia).
- Gli NPG possono diventare compagni o animali al seguito e guadagnano esperienza con le azioni, i combattimenti e gli strumenti usati. Uno schiavo che lavora in miniera guadagna HP e resistenza; un mercenario mandato a caccia guadagna agilità, HP e resistenza.
- Un NPG diventa compagno definitivo quando la fedeltà arriva al 100%. La fedeltà cresce di una percentuale al giorno con compiti, premi, lodi, cibo e giaciglio: più alta la qualità, più veloce la crescita. Esempi giornalieri: solo pane e acqua 0%; giaciglio di paglia con zuppa, pane fresco e succo d'uva 0,98%; letto normale 1,02%; letto di lusso 1,83%; carne e arrosto 2,14%.
- Se la fedeltà scende a 0%, l'NPG torna schiavo o mercenario.
- Il golem non è un essere vivente: parte con fedeltà 100% fissa, non evolve e non cresce di abilità.

**Guardiano**: un NPG (golem, mercenario o schiavo) assegnato a una proprietà. Come guardiano riceve un moltiplicatore x1000 su HP e scudo (30 HP e 20 scudo diventano 30.000 e 20.000). Il proprietario gli imposta una parola d'ordine: chi ha la chiave ma non la conosce non entra. Senza guardiano basta la chiave. Il guardiano si perde se muore di fame o se ferite e DOT lo portano a zero senza cure.

**Proprietà private** (case, giardini)

- Le chiavi sono oggetti fisici, quindi si possono perdere e rubare secondo le regole del drop.
- Con la chiave si entra e si possono prendere tutti gli oggetti, anche tavoli e sedie, e raccogliere i frutti.
- Una proprietà si può condividere tra più giocatori, ma solo il proprietario consegna o revoca le chiavi.
- Costruzione in gioco: lo stesso engine dell'editor permette di arredare, curare il giardino e costruire mura. In gioco ogni elemento ha livello ed effetto fissi; solo nell'editor fuori dal gioco tutto è personalizzabile.

**Mob e zone**

- Niente boss di dungeon classici: al loro posto castelli abbandonati, grotte e antri boschivi con mob autonomi e piante da cui ricavare materie prime.
- A livello grafico i mob sono sprite autonomi. Ogni mappa definisce numero, livello e composizione dei gruppi. Alla sconfitta di un bersaglio scatta l'evento di drop. Il respawn ha un timer diverso per tipologia e rarità.
- Nemici, mostri e giocatori fanno crescere le proprie statistiche con le azioni, non per livello.

**Voto distribuito sui mob**: la logica del mob resta sul server. I client aggiungono solo un numero casuale, che dà un bonus piccolo alla mossa speciale.

1. Il server decide quando votare, con una cadenza per tipo di mob (di base 5 secondi, altri 10 secondi, altri una volta al minuto), e chiede il voto ai client nella zona.
2. Ogni client risponde con un valore casuale a 3 bit (da 0 a 7).
3. Il server raccoglie i voti e sceglie il valore più votato. A parità vince il valore numerico più alto (3 voti per 5 e 3 voti per 6: vince 6).
4. Il server invia la sequenza al mob, che al momento giusto usa la mossa corrispondente al valore votato.
5. Ogni giocatore che ha votato quel valore dà un bonus del 1%. Costo di energia o mana: meno 1 punto percentuale per votante (una mossa da 10% scende a 7% con 3 votanti). Danno o critico: più 1% per votante (100 di danno diventa 103 con 3 votanti).

Con un solo giocatore il bonus è 1%.

## Morte, soccorso e marchio

La sconfitta rende il personaggio inabile per un tempo che dipende dalla gravità del danno, fino a un massimo di 5 giorni reali. Un colpo lacerante di una bestia lascia inabili per 1 ora.

- **Drop**: alla sconfitta il contenuto viene lasciato a terra. Lo può recuperare il proprietario o raccogliere altri giocatori.
- **Morte definitiva**: se il personaggio resta inabile per più di 5 giorni reali muore e il giocatore ne crea uno nuovo. Il timer scorre anche con il giocatore offline.
- **Soccorso da giocatori**: appare una richiesta di soccorso. Altri giocatori intervengono con bende, pozioni e cure.
- **Pietra del soccorso**: ha un costo in denaro e porta il personaggio al villaggio più vicino, dove si cura in una struttura ospedaliera, locanda o dal medico.

**Marchio**: chi continua a infierire su un giocatore sconfitto o inabile, accumulando abbastanza danno da lasciarlo inabile fino a 5 giorni, viene marchiato.

- La durata del marchio è pari ai giorni di inabilità inflitti, ed è cumulativa: due vittime da 5 giorni danno 10 giorni di marchio.
- Un marchiato non può commerciare con gli NPG e non può usare la pietra del soccorso. Può essere aiutato solo da altri giocatori.
- Se il marchio dura più dell'inabilità e nessuno lo soccorre, perde il personaggio in via definitiva (marchio di 6 giorni, inabile per 5 senza pietra).

## Editor mappe

Applicazione grafica autonoma, separata dal gioco, nello stile di RPG Maker. Usa le stesse API grafiche della libreria del motore, così l'aspetto coincide con quello del gioco. Prima versione solo per Linux; il porting su EX-OS viene dopo.

- All'avvio chiede se la mappa è centrale (di partenza) o è l'estensione di una esistente.
- Per un'estensione mostra la miniatura di un riquadro con frecce, per scegliere la posizione. Legge i bordi di tutte le mappe adiacenti esistenti e li ricrea sui lati corrispondenti: con una mappa a sinistra e una sotto, la nuova mappa nasce con il bordo sinistro uguale al bordo destro di quella a sinistra e il bordo inferiore uguale al bordo superiore di quella sotto.
- Piazzamento di tile per livello (0-5), eventi e trigger collegati alle subroutine `.bas`, nemici e punti di respawn con numero, livello, composizione del gruppo e timer, collegamento delle mappe adiacenti.
- Crea case, interni, esterni e giardini coltivabili. Gli interni sono mappe normali con aspetto diverso.
- Fuori dal gioco tutto è personalizzabile, compresi i livelli degli oggetti. L'engine dell'editor è riusabile in gioco con livelli ed effetti fissi (arredo, giardino, mura).

## Piano di sviluppo a fasi

Le fasi 1-4 non dipendono dai punti ancora aperti e vanno fatte per prime; ogni fase si chiude con qualcosa di eseguibile e verificabile.

1. **Fondamenta**: layer `platform.h` con backend Linux, sistema di build, libreria dinamica del motore, caricatore BMP con colore chiave. Verifica: una finestra che mostra un BMP trasparente.
2. **Rendering**: mappa a livelli 0-5 con sprite 32x64, scorrimento, sprite sheet 4 direzioni x 3 frame, ordinamento sotto e sopra il personaggio, mappe adiacenti caricate a richiesta, paperdoll. Verifica: personaggio che cammina sotto una chioma e arriva al bordo di una mappa vicina.
3. **Griglia e logica**: riquadri con 9 sotto-slot per livello e traboccamento, collisioni, punti di sovrapposizione e di contatto, eventi, integrazione di gf\_basic con `INCLUDE` e subroutine `ON_<TRIGGER>_<nome>`. Verifica: porta che si apre e teletrasporto in un interno.
4. **Database e rete**: schema MariaDB (collisioni, percorsi, eventi, personaggi), server autoritativo su TCP, client che mostra e invia input, i tre modi di esecuzione, rebind dei tasti nel file di configurazione. Verifica: due client collegati allo stesso server.
5. **Editor mappe**: creazione di mappe centrali e di estensioni con copia automatica dei bordi, eventi, nemici, interni.
6. **Statistiche, abilità e oggetti**: stat con crescita per uso, tabella esperienza, peso e carico, crafting, fusione al banco di lavoro, slot e gemme, borsa.
7. **Mondo vivo**: orologi di gioco, agricoltura, estrattore di semi, alberi spontanei, meteo.
8. **NPG, mob e conseguenze**: fedeltà, golem, guardiano, mob autonomi con timer di respawn e voto distribuito, drop, morte, soccorso e marchio, proprietà con chiavi.
9. **EX-OS**: backend `platform_exos.c`, sincronizzazione senza pthread, accesso ai dati senza MariaDB.

## Punti ancora aperti

Nessuno blocca le fasi 1-4. Il primo gruppo contiene incoerenze nei numeri dati; il secondo contenuti mancanti.

**Da chiarire nei numeri**

| Punto | Cosa serve |
| --- | --- |
| Borsa | Intervallo del bonus. Con la formula, il livello 5 vale 19 slot (più il bonus), mentre all'inizio erano stati indicati 22 |
| Caduta | "0,01% ogni 50 punti di agilità" non basta per far sopravvivere oltre i 6 m con 200 punti. Serve la regola esatta. La vecchia tabella in danni assoluti (0, 1, 2, 3, 5, 9, 14, 23) è sostituita? |
| Mappe adiacenti | L'esempio "due mappe diventano 32x26" non torna con 26 + 26 = 52 |
| Intelletto | 6 punti riducono la durata dei DOT di 0,3% oppure di 0,3 secondi? |
| Rosa | Stat 15 + 5 = 20, oppure +5 rispetto alle altre composte? |
| Alberi | Secolari a 100 anni (100 minuti) e millenari a 1000 anni (circa 16,7 ore): confermi? Quale abilità richiede livello 50 e 200? |

**Contenuti da definire**

| Punto | Cosa serve |
| --- | --- |
| Abilità | Cap per abilità, tabella abilità-attributo per i livelli oltre il cap, effetto di fortuna |
| Pesi e ricette | Peso di pantaloni, armi e scudi; ricetta dei bracciali; la fusione della spada richiede solo il gemello o anche materiali? |
| Drop | Cosa cade alla morte: inventario intero o anche equipaggiamento? I mob hanno una tabella di drop propria? |
| PvP | Sempre attivo o solo in certe zone? |
| Logout | Cosa succede al personaggio inabile quando il giocatore esce, dato che il timer dei 5 giorni continua |
| Meteo | Servizio pubblico da usare, località per mappa, zona climatica assegnata a ogni mappa dall'editor |
| Animazioni | Frame per azione se diversi da 3; arrampicata (direzioni, varianti scala, corda, muro); numero esatto dei file per entità |
| Estrattore di semi | Il frutto viene consumato? |
| Gemme | Altri tipi oltre agli esempi, processo di lavorazione e incantamento |
| Armature leggere | Ricette dettagliate (rimandate) |
| Combattimento | Formule di danno, parata e colpo a segno per le quattro categorie |
| Backend grafico Linux | SDL2, X11 o framebuffer: da scegliere |
| Editor | L'elenco delle funzioni minime proposto qui non è stato confermato |
| Moduli futuri | Audio, interfaccia (HUD), missioni |
| Modale bloccante in rete | Assunzione: ferma solo il client del giocatore, mai il server |
| Joypad e profili | Joypad accantonato; configurazione unica per installazione, senza profili |
