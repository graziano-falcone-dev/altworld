/* client_net.h - libreria di rete del client (stesso protocollo per tutti i modi di esecuzione). */
#ifndef ALTW_CLIENT_NET_H
#define ALTW_CLIENT_NET_H

#include "../logic/logic.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CN_MAX_ACTORS 64
#define CN_MAX_PLANTS 128
#define CN_MAX_RES 256
#define CN_MAX_GROUND 64

typedef struct {
    int  used, id, gx, gy, dir;
    char name[32];
    int  gear;          /* maschera degli slot equipaggiati (GEAR) */
    unsigned char gear_mat[8];  /* materiale+1 per slot (GEARMAT; 0 = sconosciuto: aspetto predefinito) */
    int  weapon;        /* item_kind + 1 dell'arma impugnata (WEAPON), 0 nessuna o sconosciuta */
    int  help;          /* inabile che chiede soccorso (HELP/HELPEND) */
} cn_actor;

typedef struct cnet cnet;

/* Risorsa del mondo (albero o roccia) dall'ultimo RES. */
typedef struct { int gx, gy, stage, present; char kind[16]; } cn_res;
LG_API const cn_res *cn_res_at(const cnet *c, int gx, int gy);
/* Voci a terra nel riquadro (0 se niente). */
LG_API int   cn_ground_at(const cnet *c, int gx, int gy);

/* Proprieta' di cui si e' proprietari o si ha la chiave (risposta a PROPS). */
typedef struct {
    int  id, mine, has_key, guardian_npc;
    long guardian_hp, guardian_shield;
    char name[24];
} cn_prop;

/* NPG del proprio personaggio (risposta a NPCS). */
typedef struct {
    int    id, obj, companion, care, follow;
    char   name[24], type[12];
    double loyalty;
    double hp, resistance, agility;      /* esperienza */
    char   task[8];                      /* "none", "mine", "hunt" */
} cn_npc;

/* Accesso in passi separati: apre la connessione, poi registra / accede / reimposta.
 * Le funzioni di richiesta ritornano 0 se ok; altrimenti -1 e il motivo in err. */
LG_API cnet *cn_open(const char *host, int port, char *err, size_t errn);
LG_API int   cn_register(cnet *c, const char *user, const char *pw, const char *email, const char *machine_key,
                         char *err, size_t errn);
LG_API int   cn_login(cnet *c, const char *user, const char *pw, char *err, size_t errn);
LG_API int   cn_reset_request(cnet *c, const char *user, const char *machine_key, char *err, size_t errn);
LG_API int   cn_reset_confirm(cnet *c, const char *user, const char *code, const char *newpw, const char *machine_key,
                              char *err, size_t errn);

/* Solo per i test: accede con una password derivata dal nome e, se l'utente non esiste, lo registra.
 * Si collega e fa il login; attende WELCOME fino a 3 s. NULL se errore (err compilato). */
LG_API cnet *cn_connect(const char *host, int port, const char *name, char *err, size_t errn);
LG_API void  cn_close(cnet *c);
/* Legge e applica i messaggi in arrivo, attendendo al piu' timeout_ms. -1 se disconnesso. */
LG_API int   cn_pump(cnet *c, int timeout_ms);
LG_API void  cn_move(cnet *c, int dir);
LG_API void  cn_move_run(cnet *c, int dir, int run);   /* run: corsa (MOVE d 1) */
LG_API void  cn_action(cnet *c, int dir);
LG_API int   cn_self(const cnet *c);
/* Salute, stato e voto sui mob. Con auto-voto il client risponde a VOTE con un numero casuale a 3 bit. */
LG_API int   cn_hp(const cnet *c, double *cur, double *max);
/* Stamina (riga STA): -1 se il server non l'ha ancora mandata. */
LG_API int   cn_stamina(const cnet *c, double *cur, double *max);
LG_API int   cn_incapacitated(const cnet *c);
LG_API int   cn_dead(const cnet *c);
LG_API void  cn_set_auto_vote(cnet *c, int on);
LG_API int   cn_votes_sent(const cnet *c);
/* Primo evento "EV ..." che inizia per prefisso e' stato visto? (cn_event_seen azzera il contatore). */
LG_API int   cn_event_seen(cnet *c, const char *prefix);
/* Dialogo con un NPG del paese arrivato per intero (TALK ... TALKEND): chi parla, la frase e le proposte
 * (comando da inviare, etichetta). -1 se non c'e' nulla di nuovo; il dialogo si consuma. "#CLOSE" = chiudi. */
#define CN_TALK_MAX 8
LG_API int   cn_talk_take(cnet *c, char *who, size_t wn, char *text, size_t tn, char (*cmd)[48], char (*label)[32], int max);
LG_API int   cn_resting(const cnet *c);       /* 1 = a letto (riposo alla locanda) */
/* Come sopra, ma conta solo gli eventi che finiscono anche per 'suffix'. */
LG_API int   cn_event_seen_end(cnet *c, const char *prefix, const char *suffix);
LG_API void  cn_request_inventory(cnet *c);
LG_API void  cn_craft(cnet *c, const char *kind, const char *material);
LG_API void  cn_fuse(cnet *c, int id_a, int id_b);
/* Quantita' di una materia prima dall'ultimo INV (0 se assente). */
LG_API long  cn_inv_qty(const cnet *c, const char *item);
typedef struct { int id, level; char kind[16], material[24]; int ngems; char gem[10][16]; int equipped; } cn_item;
/* Gemma composta posseduta (CGEM dall'ultimo INV): in inventario gem_c<id>, incastonata come c<id>.
 * name vuoto se non e' una rosa; points = stat della composta. */
typedef struct { int id, gems, points; char name[25]; } cn_cgem;
LG_API const cn_cgem *cn_cgem_by_id(const cnet *c, int id);
/* Comando per la voce `entry` dell'inventario (prima le materie prime, poi gli oggetti, come nell'ultimo INV),
 * usato dal pannello del client: semi -> SOW verso facing, cibo e pozioni -> USE, gemma grezza -> CUTGEM,
 * oggetto indossabile -> EQUIP/UNEQUIP. Ritorna 1 e scrive la riga in out, 0 se la voce non ha un'azione. */
LG_API int   cn_entry_command(const cnet *c, int entry, int facing, char *out, size_t n);
/* Lavori possibili (indipendenti dall'inventario): REFINE di ogni ricetta, CRAFT di ogni oggetto/materiale con
 * ricetta e BUY delle merci del mercante. Riempie fino a max righe e ritorna quante. */
LG_API int   cn_work_list(char (*out)[40], int max);
/* Azioni proposte dal menu NPG per un NPG: comando di protocollo e descrizione (seguire, restare, miniera,
 * caccia, richiamare, le cinque cure, congedo). Ritorna quante. */
LG_API int   cn_npc_actions(const cn_npc *n, char (*cmd)[40], char (*label)[32], int max);
/* Voce di un menu di azioni: se needs_text il client chiede un testo (prompt) e invia "cmd testo". */
typedef struct { char cmd[200]; char label[32]; int needs_text; char prompt[32]; } cn_menu_act;
/* Azioni per la voce `entry` dell'inventario. Materie prime: l'azione di cn_entry_command; gemme rare: anche le
 * composte possibili con le rare possedute (la rosa chiede il nome). Oggetti: indossa/togli, fusione con il
 * gemello (stesso tipo, materiale, livello), incastonatura di ogni gemma lavorata posseduta se c'e' uno slot. */
LG_API int   cn_item_actions(const cnet *c, int entry, int facing, cn_menu_act *out, int max);
/* Azioni su una proprieta': per il proprietario chiavi (nome), guardiano (un NPG, parola d'ordine), togli
 * guardiano; per chi ha la chiave la parola d'ordine. */
LG_API int   cn_prop_actions(const cnet *c, const cn_prop *p, cn_menu_act *out, int max);
/* Buff attivo su una statistica ("strength"...): punti, 0 se nessuno. Effetto nel tempo attivo: nome o "". */
LG_API int   cn_buff(const cnet *c, const char *stat);
LG_API const char *cn_dot(const cnet *c);
/* Peso indossato, carico massimo e bonus di forza in eccesso (LOAD): 0 se ricevuto. */
LG_API int   cn_load(const cnet *c, double *weight, double *capacity, double *bonus_pct);
/* Attacco e difesa dagli oggetti indossati, gemme comprese (ARMS): 0 se ricevuti. */
LG_API int   cn_arms(const cnet *c, double *attack, double *defense);
/* 1 se il riquadro e' in una zona consacrata (SAFE: niente PvP). */
LG_API int   cn_in_safe_zone(const cnet *c, int gx, int gy);
/* Secondi di marchio rimasti (STATE mark), 0 se non marchiati. */
LG_API long  cn_mark_seconds(const cnet *c);
/* Riepilogo della borsa dall'ultimo INV: 0 se ricevuto. */
LG_API int   cn_bag(const cnet *c, int *level, int *items, int *capacity, double *weight_red, int *stone_slots);
LG_API int   cn_bags_worn(const cnet *c);   /* borse indossate (al massimo 2) */
/* Invia una riga di protocollo qualsiasi (senza '\n'). Le risposte "OK ..." si leggono con cn_last_ok_text. */
LG_API void  cn_send(cnet *c, const char *line);
LG_API const char *cn_last_ok_text(const cnet *c);
/* Pianta nota nel riquadro (da PLANT/UNPLANT): 0 se c'e'. stage: 0 cresce, 1 matura, 2 a riposo. */
LG_API int   cn_plant_at(const cnet *c, int gx, int gy, char *species, size_t n, int *stage);
LG_API void  cn_request_props(cnet *c);
LG_API int   cn_props_ready(const cnet *c);
LG_API int   cn_prop_count(const cnet *c);
LG_API const cn_prop *cn_prop_at(const cnet *c, int i);
LG_API void  cn_request_npcs(cnet *c);
LG_API int   cn_npcs_ready(const cnet *c);
LG_API int   cn_npc_count(const cnet *c);
LG_API const cn_npc *cn_npc_at(const cnet *c, int i);
/* Prossimo colpo visto (SWING: giocatori e mob che attaccano), 0 se non ce ne sono. */
LG_API int   cn_swing_pop(cnet *c, int *id, int *dir);
/* Prossimo lavoro visto (WORKANIM: 0 taglio, 1 scavo, 2 lavoro a mano), 0 se non ce ne sono. */
LG_API int   cn_work_pop(cnet *c, int *id, int *kind, int *dir);
/* Prossimo avviso testuale per il registro (es. "x chiede soccorso"), 0 se non ce ne sono. */
LG_API int   cn_notice_pop(cnet *c, char *out, size_t n);
LG_API int   cn_item_count(const cnet *c);
LG_API const cn_item *cn_item_at(const cnet *c, int i);
/* Ultima risposta OK/ERR a CRAFT/FUSE e il suo id/livello (-1 = nessuna). Azzerata da cn_clear_reply. */
LG_API const char *cn_last_error(const cnet *c);
LG_API int   cn_last_ok(const cnet *c, int *id, int *level);
LG_API void  cn_clear_reply(cnet *c);
LG_API int   cn_inventory_ready(const cnet *c);
/* Statistiche e abilita' del proprio personaggio, e orologio di gioco inviati dal server. */
LG_API int   cn_stats(const cnet *c, int *str, int *agi, int *dex, int *intel, int *luck, long *steps);
LG_API int   cn_skill(const cnet *c, const char *name, int *level, long *points);   /* 0 se nota */
LG_API int   cn_clock(const cnet *c, int *hour, int *season, int *weather);        /* 0 se ricevuto */
LG_API const cn_actor *cn_actor_by_id(const cnet *c, int id);
LG_API int   cn_actor_count(const cnet *c);
/* Scorrimento per indice (0..CN_MAX_ACTORS-1): NULL per gli slot vuoti. */
LG_API const cn_actor *cn_actor_at(const cnet *c, int i);
/* Materie prime dall'ultimo INV, per indice: nome (NULL fuori intervallo) e quantita'. */
LG_API int   cn_inv_count(const cnet *c);
LG_API const char *cn_inv_at(const cnet *c, int i, long *qty);
/* Estrae il prossimo evento dello script ("EV ..."); ritorna 0 se la coda e' vuota. */
LG_API int   cn_pop_event(cnet *c, char *buf, size_t n);

#ifdef __cplusplus
}
#endif
#endif
