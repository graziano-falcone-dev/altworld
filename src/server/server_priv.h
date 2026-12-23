/* server_priv.h - strutture interne del server, condivise fra server.c e web.c. Non e' API pubblica. */
#ifndef ALTW_SERVER_PRIV_H
#define ALTW_SERVER_PRIV_H

#include "server.h"
#include "mailer.h"
#include "../logic/script.h"
#include "../rules/life.h"

#define MAX_CLIENTS 32
#define LINE_MAX_LEN 256
#define SAVE_EVERY_TICKS 200

typedef struct {
    plat_sock *sock;
    char       rbuf[LINE_MAX_LEN];
    int        rlen;
    int        obj;              /* id oggetto logico, 0 = non ancora loggato */
    char       name[32];
    db_character ch;
    int        want_dir;         /* ultimo MOVE richiesto, -1 nessuno */
    int        want_run;         /* il MOVE richiesto e' di corsa ("MOVE d 1") */
    uint64_t   run_ms;           /* ultimo passo di corsa: la stamina non si ricarica mentre si corre */
    int        cooldown;
    int        dir;
    int        sent_x, sent_y, sent_dir;   /* ultima posizione trasmessa agli altri */
    int        dead;
    db_stats   st;
    int        walk_level;
    long       walk_points;
    double     hp, maxhp;
    double     sta, stamax;      /* stamina: si spende colpendo e faticando, si rigenera nel tempo */
    int        sta_sent;
    double     move_frac;
    int        help_sent;
    uint64_t   hurt_ms;          /* ultimo danno subito: la guarigione naturale aspetta la fine del combattimento */        /* richiesta di soccorso annunciata (HELP) */        /* resto dei tick di attesa tra due passi (velocita' dall'agilita') */
    int        attack_cd;
    int        incap;            /* 1 = inabile */
    int        pending_vote;     /* id mob per cui e' atteso il voto (0 = nessuno) */
    int        authed;
    int        web;              /* 1 = sessione dell'interfaccia web (nessun socket) */
    char       user[40];
    char       weblog[6][96];    /* ultimi messaggi per la pagina */
    int        weblog_n;
    int        fails;            /* tentativi di accesso falliti su questa connessione */
    struct { int stat, amount; uint64_t until_ms; } buff[6];   /* buff attivi (stat -1 = slot libero) */
    int        dot_kind;         /* -1 nessun effetto nel tempo */
    double     dot_dps;
    uint64_t   dot_until_ms, dot_next_ms;
    int        gear_mask;        /* slot equipaggiati (bit equip_slot), per i paperdoll degli altri client */
    signed char gear_mat[EQ_COUNT]; /* materiale per slot (-1 nessuno): aspetto dei pezzi (GEARMAT) */
    int        weapon_level;     /* 0 = a mani nude */
    int        weapon_kind;      /* item_kind dell'arma impugnata, -1 a mani nude (WEAPON agli altri client) */
    double     attack, defense;  /* dagli oggetti indossati, con gemme e bonus di forza in eccesso */
    int64_t    inn_until;        /* stanza presa alla locanda fino a (unix) */
    int        resting;          /* a letto: recupero e guarigione accelerati, finisce al primo passo o azione */
    int        heavy;            /* azioni faticose (scavo, taglio, zappa) verso il prossimo punto di forza */
    int        pw_ok[4];         /* proprieta' per cui il guardiano ha accettato la parola d'ordine */
} client_t;

typedef struct { char user[32]; int fails; int64_t until; } lockout_t;
#define MAX_LOCKOUTS 64

typedef struct {
    int      used, obj, level, spawn;
    char     kind[16];
    double   hp, maxhp;
    int      home_x, home_y;
    int      alive;
    uint64_t respawn_at_ms;
    int      wander_cd;
    int      vote_cd;             /* tick al prossimo voto */
    uint64_t next_step_ms, next_hit_ms;   /* inseguimento e attacco normale (autonomi, senza voto) */
    uint64_t vote_deadline_ms;    /* 0 = nessun voto aperto */
    int      votes[32];           /* per indice client: -1 non votato, 0-7 */
    int      sent_x, sent_y, sent_dir, dir;
} mob_t;

/* NPG al servizio di un giocatore collegato: presenti in mappa solo mentre il proprietario e' in gioco. */
typedef struct {
    int      used;
    int      owner;               /* indice del client proprietario */
    int      obj;                 /* oggetto logico */
    db_npc   d;
    int      dir, sent_x, sent_y, sent_dir, step_cd;
} npc_t;
#define MAX_NPCS 64
#define MAX_NPCS_PER_OWNER 4      /* PLACEHOLDER: la specifica non fissa un limite */

/* Piante seminate: lo stadio si ricava dal tempo; `stage` e' l'ultimo inviato ai client. */
typedef struct { int used; db_plant d; const plant_species *sp; int stage; } plant_t;
#define MAX_PLANTS 512

/* Risorse in memoria: obj = oggetto logico (tronco o roccia) se presente. */
typedef struct { int used, obj, present, stage; db_resource d; } res_t;
#define MAX_RES 256

#define MAX_PROPS 64
#define MAX_SAFE 64
#define MAX_PCELLS 256
#define GUARD_BASE_HP 30          /* PLACEHOLDER: valori dell'esempio della specifica (30 HP, 20 scudo) */
#define GUARD_BASE_SHIELD 20

#define MAX_MOBS 64

/* NPG del paese (locandiere, cameriera...): nascono dagli oggetti "png_<tipo>" del mondo, di nessun giocatore. */
typedef struct {
    int      used, obj;
    char     kind[16];
    int      home_x, home_y, dir, sent_x, sent_y, sent_dir;
    int      goal_x, goal_y, has_goal, stuck;
    uint64_t next_ms;
    int      tables[8][2], ntables;   /* tavoli da servire (cameriera) */
} folk_t;
#define MAX_FOLK 16
#define MAX_SPAWNS 32

struct server {
    server_config cfg;
    altdb       *db;
    lworld      *lw;
    script      *sc;
    plat_sock   *listener;
    int          port;
    client_t     cl[MAX_CLIENTS];
    int          stop;
    plat_mutex  *mx;
    unsigned     ticks;
    mob_t        mob[MAX_MOBS];
    npc_t        npc[MAX_NPCS];
    folk_t       folk[MAX_FOLK];
    plant_t      plant[MAX_PLANTS];
    res_t        res[MAX_RES];
    db_property  prop[MAX_PROPS];
    db_safezone  safe[MAX_SAFE];
    int          nsafe;
    int          nprop;
    db_property_cell pcell[MAX_PCELLS];
    int          npcell;
    db_spawn     spawn[MAX_SPAWNS];
    int          nspawn;
    unsigned     rng;
    int          wx_cur;          /* meteo corrente (weather) */
    int64_t      wx_next;         /* prossimo cambio, secondi Unix */
    int          wx_dirty;
    int          wx_http_code;    /* ultimo codice WMO dal servizio, -1 nessuno (sotto mx) */
    plat_thread *wx_thread;
    lockout_t    lock[MAX_LOCKOUTS];
    mail_config  mail;
    struct web  *web;
    int          web_port;
};


/* Funzioni interne usate dall'interfaccia web (stesse regole dei client TCP). */
int  srv_account_register(server *s, const char *user, const char *pw, const char *email, const char *key,
                          char *err, size_t errn);
int  srv_account_check_login(server *s, const char *user, const char *pw, char *err, size_t errn);
void srv_account_reset_request(server *s, const char *user, const char *key);
int  srv_account_reset_do(server *s, const char *user, const char *code, const char *newpw, const char *key,
                          char *err, size_t errn);
void srv_login_client(server *s, client_t *c, const char *user);
void srv_handle_line(server *s, client_t *c, char *line);
void srv_drop_client(server *s, client_t *c);
client_t *srv_alloc_web_client(server *s);
int  srv_mob_at(server *s, int gx, int gy, char *kind, size_t kn, double *hp);

#endif
