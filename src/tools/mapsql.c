/* mapsql.c - converte file .ev in SQL per il database del server.
 * uso: mapsql file.ev [altri.ev ...] > eventi.sql */
#include <stdio.h>
#include <stdlib.h>
#include "../logic/evfile.h"

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "uso: %s file.ev...\n", argv[0]); return 1; }
    evfile *e = calloc(1, sizeof *e);
    for (int i = 1; i < argc; i++) {
        int rc = ev_load(e, argv[i]);
        if (rc != 0) { fprintf(stderr, "%s: errore (%s %d)\n", argv[i], rc < 0 ? "file" : "riga", rc < 0 ? 0 : rc); return 1; }
    }
    ev_to_sql(e, stdout);
    free(e);
    return 0;
}
