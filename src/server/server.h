/* server.h - server autoritativo TCP. Stesso codice per server dedicato e client+server.
 *
 * Protocollo (testo, una riga per messaggio, '\n'):
 *   C->S  REGISTER <utente> <password> <email> <chiave-macchina>
 *         LOGIN <utente> <password> <chiave-macchina>
 *         RESETREQ <utente> <chiave-macchina>              (invia un codice all'e-mail dell'account)
 *         RESETDO <utente> <codice> <nuova-password> <chiave-macchina>
 *         MOVE <dir> | ACTION <dir> | QUIT        dir: 0 su, 1 giu', 2 destra, 3 sinistra
 *   S->C  OK <testo> | ERR <testo> alle quattro richieste di accesso
 *   S->C  WELCOME <id> <gx> <gy> <dir> | ADD <id> <nome> <gx> <gy> <dir> | POS <id> <gx> <gy> <dir>
 *         DEL <id> | EV <testo> | ERR <testo>
 *         HP <attuali> <massimi> | STATE incap <secondi> | STATE alive | VOTE <id-mob>
 *   C->S  VOTE <id-mob> <0-7>
 *         STATS <forza> <agilita'> <destrezza> <intelletto> <fortuna> <passi>
 *   C->S  INV | CRAFT <oggetto> <materiale> | FUSE <id> <id>   (CRAFT e FUSE vicino a un "banco")
 *   S->C  INV <voce> <qta> | ITEM <id> <tipo> <materiale> <livello> | INVEND | OK CRAFT <id> | OK FUSE <id> <livello>
 *         SKILL <nome> <livello> <punti> | CLOCK <ora> <stagione> <meteo>
 *   C->S  CUTGEM <gemma> (rawgem_<g> -> gem_<g>) | SOCKET <id-oggetto> <gemma>   (vicino a un "banco")
 *   S->C  GEM <id-oggetto> <slot> <gemma> | BAG <livello> <oggetti> <capacita'> <riduzione-peso-%> <slot-pietre>
 *         OK CUTGEM <gemma> | OK SOCKET <id> <pietre> ; CRAFT puo' rispondere "ERR borsa piena"
 *   C->S  HIRE <mercenary|slave|golem> <nome>  (vicino a "taverna", "schiavista", "banco" + golem_core)
 *         CARE <id-npg> <0-4> | FOLLOW <id-npg> <0|1> | DISMISS <id-npg> | NPCS
 *   S->C  NPC <id> <oggetto> <nome> <tipo> <fedelta'> <compagno> <cura> <segue> ... NPCEND
 *         OK HIRE <id> | OK CARE <id> <cura> | OK FOLLOW <id> <0|1> | OK DISMISS <id>
 *         Gli NPG in mappa sono attori "npc_<nome>" (ADD/POS/DEL come i giocatori).
 *   C->S  SOW <dir> <specie> (seed_<specie> sul giardino di fronte) | EXTRACT <specie> (vicino a "estrattore")
 *         la raccolta e' ACTION verso la pianta matura: fruit_<specie> nell'inventario
 *   S->C  PLANT <gx> <gy> <specie> <stadio 0 cresce,1 matura,2 a riposo> | UNPLANT <gx> <gy>
 *         OK SOW <gx> <gy> | OK EXTRACT <specie> <semi> | EV HARVEST:<specie>:<qta>
 *   C->S  REFINE <prodotto>   (raw_hide->leather->strips, wood->planks al "banco"; minerali e leghe al "forno")
 *         ACTION verso un albero o una roccia: taglio (wood/dry_wood/humus) o scavo (stone, ore_*, rawgem_*)
 *   S->C  RES <gx> <gy> <albero|quercia|roccia> <stadio> <presente> | EV GATHER:<voce>:<qta> | EV MINE:stone:<n>[:ore][:gem]
 *         OK REFINE <prodotto> <qta>   stadio alberi: 0 giovane, 1 secco, 2 humus, 3 secolare, 4 millenario
 *   C->S  EQUIP <id> | UNEQUIP <id>   (uno per slot; scudo solo con spada; peso <= carico)
 *   S->C  OK EQUIP <id> <slot> | OK UNEQUIP <id> | EQUIPPED <id> (dopo gli ITEM) | GEAR <oggetto> <maschera-slot>
 *         LOAD <peso-indossato> <carico> <bonus-forza-%>
 *   C->S  USE <voce>   cibo e pozioni: cura, buff temporaneo, antidoto
 *   S->C  OK USE <voce> | BUFF <stat> <+punti> <secondi> | BUFFEND <stat> | DOT <tipo> <secondi> | DOTEND
 *   C->S  PICKUP <dir>   raccoglie gli oggetti a terra di fronte (o sul proprio riquadro)
 *   S->C  GROUND <gx> <gy> <voci> (0 = vuoto) | GROUNDRESET | OK PICKUP <gx> <gy> <voci> | EV LOST:<gx>:<gy>
 *         alla sconfitta le materie prime (e le chiavi) cadono a terra
 *   C->S  PROPS | GIVEKEY <prop> <nome> | REVOKEKEY <prop> <nome> | GUARD <prop> <id-npg> <parola|-> | UNGUARD <prop>
 *         PASSWORD <prop> <parola>     (le chiavi sono key_<prop> nell'inventario)
 *   S->C  PROP <id> <nome> <mia> <chiave> <npg-guardiano> <hp> <scudo> ... PROPEND | EV KEY:<prop> | EV KEYREVOKED:<prop>
 *         MOVE verso un ingresso controllato senza chiave (o senza parola d'ordine): ERR serve la chiave / ERR il guardiano ...
 */
#ifndef ALTW_SERVER_H
#define ALTW_SERVER_H

#include "db.h"
#include "../common/config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct server server;

typedef struct {
    int  port;                 /* 0 = scelta dal sistema */
    int  world_w, world_h;     /* in mappe */
    int  spawn_x, spawn_y;
    int  tick_ms;
    int  move_ticks;           /* tick di attesa fra due passi */
    int  agility_steps;        /* passi per guadagnare 1 punto di agilita' */
    int  clock_s;              /* intervallo (secondi) del messaggio CLOCK */
    int  weather_code;         /* codice WMO se weather_mode e' fisso */
    int  weather_random;       /* 1 = meteo casuale (default) finche' non c'e' il servizio online */
    int  weather_change_s;     /* intervallo di aggiornamento del meteo casuale */
    int  weather_http;         /* 1 = meteo reale dal servizio (weather_mode=open-meteo) */
    char weather_host[64];     /* api.open-meteo.com */
    int  weather_port;         /* 80 (HTTP semplice) */
    char weather_path[192];    /* vuoto = costruito da weather_lat/weather_lon */
    char weather_lat[16], weather_lon[16];
    int  weather_refresh_s;    /* ogni quanto chiedere il meteo (900) */
    int  climate_zone;         /* 0 temperata, 1 fredda, 2 calda */
    int  mob_vote_ms;          /* cadenza del voto sui mob (mossa speciale; l'orso il doppio) */
    int  inn_room_price;       /* monete per una stanza alla locanda (5) */
    int  inn_room_s;           /* durata della stanza, secondi reali (3600) */
    int  inn_rest_mult;        /* a letto: guarigione e ripresa dell'energia moltiplicate (6) */
    int  mob_attack_pct;       /* cadenza dell'attacco normale dei mob, % della tabella (100; 0 = spento) */
    int  vote_window_ms;       /* tempo concesso ai client per votare */
    int  attack_ticks;         /* attesa fra due attacchi del giocatore */
    int  player_hp;            /* 0 = derivata dalla vitalita' */
    int  stamina_base;         /* stamina massima (specifica: base 100) */
    int  stamina_attack;       /* costo di un colpo (PLACEHOLDER 8; 0 = gratis) */
    int  stamina_heavy;        /* costo di scavo e taglio (PLACEHOLDER 6) */
    int  hp_regen_permille;    /* guarigione naturale: millesimi della vita massima al secondo (PLACEHOLDER 5) */
    int  stamina_regen;        /* punti al secondo prima del moltiplicatore delle stat (PLACEHOLDER 4) */
    int  stamina_run;          /* stamina per passo di corsa (PLACEHOLDER 2) */
    int  run_speed_pct;        /* velocita' di corsa in % del passo (PLACEHOLDER 160) */
    int  require_login;        /* 1: HELLO non esiste, solo account (sempre vero; campo per test futuri) */
    int  mail_command;         /* 0 spool su file, 1 comando `mail` */
    char mail_cmd[96];
    char mail_outbox[200];
    int  web_port;             /* 0 = interfaccia web disattivata; mai 80/8080 */
    char web_bind[48];         /* 127.0.0.1 di default */
    int  reset_minutes;        /* validita' del codice di reset */
    int  price_mercenary, price_slave;   /* monete per assoldare (PLACEHOLDER 50 e 100) */
    int  combat_random;        /* 1 = colpo a segno, parata, critico e colpo extra casuali; 0 = sempre a segno (prove) */
    int  buff_time_pct;        /* scala della durata dei buff (100 = valori delle regole; le prove la accorciano) */
    int  drop_expire_s;        /* dopo quanto spariscono gli oggetti a terra (PLACEHOLDER: 24 ore) */
    int  strength_actions;     /* azioni faticose (scavo, taglio, zappa) per +1 forza (PLACEHOLDER: 20) */
    int  npc_hour_s;           /* secondi reali per un'"ora" di lavoro degli NPG (3600; le prove la accorciano) */
    int  npc_day_s;            /* secondi reali per un "giorno" di fedelta' degli NPG (86400) */
    int  hand_slots;           /* oggetti costruiti portati senza borsa (PLACEHOLDER: 5) */
    int  incap_override_s;     /* 0 = durata dalla gravita' (giorni reali); >0 forza i secondi (prove) */
    char script[256];
    char db_host[64], db_socket[256], db_user[64], db_pass[64], db_name[64];
    int  db_port;
} server_config;

LG_API void    server_config_defaults(server_config *c);
LG_API void    server_config_from(server_config *c, const config *cfg);
/* Apre database, carica il mondo e lo script, mette in ascolto. NULL se errore (err compilato). */
LG_API server *server_create(const server_config *c, char *err, size_t errn);
LG_API int     server_port(const server *s);
LG_API int     server_web_port(const server *s);    /* 0 se l'interfaccia web e' disattivata */
/* Ciclo principale: ritorna dopo server_stop. Va chiamato dal thread del server. */
LG_API void    server_run(server *s);
LG_API void    server_stop(server *s);
LG_API void    server_destroy(server *s);

#ifdef __cplusplus
}
#endif
#endif
