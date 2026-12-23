# Domande e richieste (notte del 22 dicembre 2026)

Rispondi pure qui sotto, dopo ogni domanda, scrivendo il numero dell'opzione o due righe tue.
Le migliorie le ho fatte direttamente, come mi hai chiesto: sono elencate nella sezione 1. Se qualcosa non ti
piace, dimmelo e la tolgo o la cambio.

## 1. Cosa ho fatto stanotte (senza chiederti)

- **Finestra ridimensionabile.** Trascinando il bordo, tutto il disegno si ingrandisce o si rimpicciolisce. Le
  proporzioni restano giuste: se la finestra è più larga o più alta del disegno, compaiono bande nere.
- **Risoluzione nelle opzioni** (menu, voce "risoluzione"). Da 640x360 a 2560x1440: più è alta, più celle del
  mondo vedi (a 1920x1080 sono 30 x 16,8). Si applica subito e resta salvata.
- **Carattere gotico** per il titolo "Altworld" e le intestazioni dei pannelli: UnifrakturMaguntia, licenza
  libera SIL OFL, in `data/fonts`.
- **Personaggi in 3D renderizzati con Blender**:
  - un modello originale fatto a pezzi (corpo, ogni pezzo d'armatura in metallo e in cuoio, scudo, spada);
  - renderizzato in 4 direzioni e ridotto ai riquadri 64x128;
  - il metallo esce grigio e il client lo tinge per materiale come prima (rame, oro, acciaio bianco...);
  - anche lupo, orso e ragno sono in 3D, con le pose d'attacco: il lupo si raccoglie e salta mordendo, l'orso
    si impenna e dà la zampata, il ragno alza le zampe e scatta. L'NPG ha la stessa animazione del giocatore.
  - Comandi: `make chars3d` rifà i render (circa un'ora), `make art` monta i fogli.
- **Animazioni di lavoro** (la specifica le chiede):
  - taglio con l'ascia sugli alberi, scavo con il piccone su rocce, humus e semina;
  - lavoro a mano chinato per raccolto, forgia, cucina, gemme e fusione.

  Il server le annuncia a tutti (riga `WORKANIM`), quindi le vedono anche gli altri giocatori.
- **Stamina** (la specifica la prevede: base 100, rigenerazione con forza, agilità e intelletto). Ogni colpo e
  ogni scavo o taglio la consumano; quando finisce compare "sei senza fiato". L'ampolla di destra ora è il
  vigore, in verde. Il carico resta scritto nella borsa.
- **L'interfaccia cresce con la risoluzione.** A 1920x1080 menu e testo restano grandi come a 960x544 (prima
  diventavano minuscoli); i caratteri si generano a più misure.
- **Velocità dall'agilità** (specifica): +0,1% per punto, al massimo +60% (numero mio, la specifica non lo dà).
- **Guarigione naturale** (la specifica dice che l'intelletto la accelera): 10 secondi dopo l'ultimo colpo
  subito la vita risale dello 0,5% al secondo.
- **Richiesta di soccorso** (specifica): quando qualcuno diventa inabile, gli altri leggono "X chiede soccorso!"
  e sopra di lui lampeggia SOCCORSO.
- **Camminata più fluida**: 4 pose per passo invece di 2 (la gamba dietro passa sotto il corpo).
- **Lupo, orso e ragno non sono più tagliati** di profilo: i loro fogli ora hanno riquadri da 96 px.
- **Corsa** con Maiusc (vedi domanda 2).
- **Coniglio**: una preda che scappa (va rincorsa correndo) e dà carne e pelle. Lo trovi nei campi a sud del
  villaggio, nel prato a est e nella foresta.
- **Oggetti del mondo in 3D**: rocce, ceppi, sacchi, piante e alberi ora escono dallo stesso Blender dei
  personaggi, così hanno la stessa luce.
- **Cintura a scelta.** In borsa, su un cibo o una pozione, compare "metti nella cintura 1-4". I posti lasciati
  vuoti si riempiono da soli come prima.
- **Vista isometrica: NON fatta.** La specifica dice "Vista top-down ortogonale... Scartati isometrico" (vedi la
  domanda 1).

## 2. Domande

### 1. Vista isometrica o dall'alto?
Nella notte precedente te l'avevo proposta e hai risposto "procedi con tutte le proposte". La specifica però la
esclude esplicitamente, quindi mi sono fermato.
- **A. Restare dall'alto (come la specifica).**
  - Pro: niente da rifare: mappe, editor, collisioni e scorrimento restano come sono. I personaggi 3D danno già
    profondità.
  - Contro: l'aspetto resta più "RPG Maker" che "action RPG".
- **B. Passare all'isometrico.**
  - Pro: è l'aspetto classico degli action RPG gotici.
  - Contro: vanno rifatti terreni, mappe, generatore del mondo, editor, ordine di disegno e puntamento del mouse
    (settimane di lavoro). Inoltre la specifica va cambiata.
- Mia proposta: **A**.

### 2. Stamina: quanto costa e cosa la consuma?
Oggi: colpo 8, scavo o taglio 6, rigenerazione 4 al secondo × (1 + 0,3% per punto di forza, agilità e
intelletto). Camminare non costa nulla.
- **A. Lasciare così.**
  - Pro: semplice, si nota solo nei combattimenti lunghi.
  - Contro: poco "tattica".
- **B. Aggiungere la corsa** (tenendo premuto un tasto: più veloce, consuma stamina).
  - Pro: dà senso all'agilità e alla stamina, ed è utile per inseguire le prede (la specifica lo cita).
  - Contro: il server deve gestire due velocità.
- **C. Far costare anche il crafting.**
  - Contro: rallenta il gioco senza un vero motivo.
- Mia proposta: **B** (con corsa a ×1,6 e costo 3 al secondo).
- **Fatto intanto B** (lo tolgo facilmente se non ti piace): tenendo premuto Maiusc (tasto "corri", rimappabile)
  si va a ×1,6 e ogni passo costa 2 di stamina; mentre si corre la stamina non si ricarica. A meno di 2 si cammina.

### 3. Armi oltre la spada
La specifica elenca molte categorie (archi, balestre, lance, asce, mazze, pugnali, corpo a corpo...). Oggi c'è
solo la spada.
- **A. Aggiungere prima le armi da mischia** (ascia, mazza, lancia, pugnale), ognuna con la sua posa d'attacco
  in 3D.
  - Pro: si fa in fretta, le regole del combattimento esistono già.
- **B. Aggiungere prima l'arco.**
  - Pro: cambia davvero il modo di combattere.
  - Contro: servono frecce, gittata, linea di tiro nel server e un proiettile disegnato.
- **C. Aspettare.**
- Mia proposta: **A**, poi l'arco.
- **Fatto intanto A** (22 dicembre, pomeriggio): ascia, mazza, pugnale e lancia, dal rame all'acciaio bianco.
  - Ascia e mazza: colpi pesanti ma lenti, niente scudo; la mazza ignora metà della difesa.
  - Pugnale: leggero e rapido, con un po' di critico in più. Lancia: arriva a due riquadri, con l'affondo.
  - Ogni arma ha la sua abilità, che cresce con l'uso. Ricette, pesi e danni sono provvisori (`WEAPON` in `rules.c`).

### 4. Incastonature sul cuoio
Oggi il cuoio prende incastonature come i metalli (0 al livello 1, +1 per livello). La specifica le dà solo ai
metalli.
- **A. Toglierle.**
  - Pro: fedele alla specifica; il metallo diventa più desiderabile.
- **B. Lasciarle.**
  - Pro: chi gioca leggero non resta indietro.
- Mia proposta: **A**.

### 5. Arrampicata, scale, ponti e cadute
La specifica prevede livelli 2-4 (scale, ponti, casse), animazioni di arrampicata e danno da caduta. Le regole
della caduta ci sono già, ma nel mondo non c'è niente da scalare.
- **A. Farle ora:** un ponte sul fiume, una scala alla torre, una sporgenza da cui cadere, più le pose 3D
  dell'arrampicata.
  - Pro: completa una parte della specifica.
  - Contro: servono le regole su quali riquadri sono scale (nel database) e i disegni.
- **B. Rimandare.**
- Mia proposta: **A**, partendo da scala e ponte.

### 6. Cosa cade alla morte
Oggi cadono le materie prime, non gli oggetti costruiti né l'equipaggiamento.
- **A. Lasciare così.**
  - Pro: perdere l'armatura è frustrante.
- **B. Cade anche una parte dell'equipaggiamento** (per esempio un pezzo a caso).
  - Pro: il PvP conta di più.
  - Contro: punisce molto.
- **C. Cade tutto.**
- Mia proposta: **A** (oppure B solo per i marchiati).

### 7. Tetto delle abilità
La specifica dice che oltre il tetto i livelli passano a forza, fortuna, agilità, destrezza o intelletto, ma
non dice dove sta il tetto.
- **A. Tetto 100 per tutte**, con la tabella abilità → attributo: armi da mischia → forza, distanza →
  destrezza, scavo e taglio → forza, cucina e alchimia → intelletto, gioielleria → fortuna.
- **B. Tetti diversi per abilità.**
- Mia proposta: **A**.

### 8. Suoni e musica
La specifica li mette tra i "moduli futuri". Oggi il gioco è muto.
- **A. Aggiungere il suono:**
  - uscita audio nel layer `platform.h` (ALSA su Linux);
  - effetti generati a programma (passi, colpi, scavo, fuoco) e un sottofondo cupo.
  - Pro: fa molta atmosfera.
  - Contro: un'altra dipendenza su Linux; su EX-OS andrà rifatto.
- **B. Rimandare.**
- Mia proposta: **A**, solo effetti per cominciare.

### 9. Personaggi più grandi
Oggi il riquadro è 64x128 e il personaggio è alto circa 90 pixel. Con il 3D potrei renderizzarli più grandi,
per esempio 96x192.
- **A. Lasciare 64x128.**
  - Pro: tutto il resto (mappe, case) è già in proporzione.
- **B. Ingrandire** (con le case e i riquadri a 96).
  - Pro: si vedono i dettagli dell'armatura.
  - Contro: va rifatta la scala di tutto il mondo.
- Mia proposta: **A**. Se ti sembrano piccoli, alzo la risoluzione del disegno, non la scala del mondo.

### 10. Missioni
La specifica le cita tra i moduli futuri.
- **A. Missioni semplici dagli NPG del villaggio** (porta 5 pelli, uccidi 3 lupi), con ricompensa in monete,
  scritte in gf_basic.
- **B. Rimandare.**
- Mia proposta: **A**.

### 11. Valori provvisori
Ricette del cuoio e dei piatti, rese, prezzi, costi della stamina e danni sono tutti segnaposto (README,
"Interpretazioni e segnaposto"). Vuoi rivederli tu, oppure li bilancio io giocando con dei bot che simulano un
giocatore?

### 12. Eventi del meteo
La specifica dice che il meteo può far comparire mob, world boss, funghi e piante selvatiche, ma che la logica
"sarà definita in seguito". Oggi non succede niente.
- **A. Cominciare dai funghi:** dopo la pioggia spuntano funghi nei boschi da raccogliere (cibo e ingrediente).
  - Pro: dà vita al mondo con poco.
- **B. Un mob speciale nei temporali** (per esempio un lupo nero più forte).
- **C. Aspettare la tua logica generale.**
- Mia proposta: **A**, poi B.

### 13. Pietre di stat nella borsa
Ai livelli 10, 15 e 20 la borsa ha un posto per una pietra di stat, "con le stesse gemme di armi e armature".
Nelle armi e armature la gemma è una percentuale sulle stat dell'oggetto, ma la borsa non ha stat proprie.
- **A. Bonus diretto al personaggio** (per esempio un quarzo +1 punto a forza).
- **B. Percentuale sulla riduzione del peso della borsa.**
- **C. Percentuale su tutte le stat del personaggio** (molto forte).
- Mia proposta: **A**.

## 3. Richieste

- Gioca un po' e dimmi cosa stona ancora, soprattutto nei personaggi 3D: proporzioni, colori, pose.
- Se hai immagini di riferimento tue (atmosfere, armature che ti piacciono), mettile in `riferimenti/`: le uso
  come guida, senza copiarle.
