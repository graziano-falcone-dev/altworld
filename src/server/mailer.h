/* mailer.h - invio dei messaggi (codici di reset). Modalita': spool (file) o comando locale `mail`. */
#ifndef ALTW_MAILER_H
#define ALTW_MAILER_H

#include "../logic/logic.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int  use_command;          /* 0 = spool su file, 1 = comando */
    char command[96];          /* es. "mail"; ricevera' -s "oggetto" -- indirizzo, corpo su stdin */
    char outbox[200];          /* directory dello spool */
    char subject_prefix[32];
} mail_config;

/* 0 ok. `to` deve superare auth_valid_email (altrimenti -1): nessun carattere di shell passa. */
LG_API int mail_send(const mail_config *c, const char *to, const char *subject, const char *body);

#ifdef __cplusplus
}
#endif
#endif
