#define _POSIX_C_SOURCE 200809L
#include "mailer.h"
#include "../common/auth.h"
#include "../platform/platform.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#define popen  _popen
#define pclose _pclose
#endif

static int safe_cmd(const char *s)
{
    if (!*s) return 0;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || strchr("/_.-", *s))) return 0;
    return 1;
}

int mail_send(const mail_config *c, const char *to, const char *subject, const char *body)
{
    if (!auth_valid_email(to)) return -1;
    char subj[160];
    snprintf(subj, sizeof subj, "%s%s", c->subject_prefix, subject);
    for (char *p = subj; *p; p++) if (*p == '"' || *p == '\\' || *p == '$' || *p == '`' || *p == '\n') *p = ' ';

    if (c->use_command) {
        if (!safe_cmd(c->command)) return -1;
#ifdef _WIN32
        /* cmd.exe espande %NOME% anche fra virgolette: con un '%' il messaggio non parte */
        if (strchr(to, '%') || strchr(subj, '%')) return -1;
#endif
        char cmd[400];
        snprintf(cmd, sizeof cmd, "%s -s \"%s\" -- %s", c->command, subj, to);
        FILE *p = popen(cmd, "w");
        if (!p) return -1;
        fputs(body, p);
        return pclose(p) == 0 ? 0 : -1;
    }

    /* spool: un file .eml per messaggio, leggibile da un MTA o dall'amministratore */
    char path[300];
    unsigned char r[4];
    plat_random(r, sizeof r);
    plat_mkdir(c->outbox);
    snprintf(path, sizeof path, "%s/%lld-%02x%02x%02x%02x.eml", c->outbox, (long long)plat_time_unix(), r[0], r[1], r[2], r[3]);
    FILE *f = plat_file_create_private(path);
    if (!f) return -1;
    fprintf(f, "To: %s\nSubject: %s\nContent-Type: text/plain; charset=utf-8\n\n%s\n", to, subj, body);
    return fclose(f) == 0 ? 0 : -1;
}
