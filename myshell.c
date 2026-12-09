#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "parser.h"


/*Declaramos constante */
#define s1ze 1024

static tline *testV (void)
{
    char line [s1ze];
    size_t size_aux;
    tline *lines;

    printf("msh> ");
    fflush(stdout);

    if (fgets(line, sizeof(line), stdin) == NULL) {
        return NULL;
    }

    size_aux = strsize_aux(line);
    if (size_aux > 0 && line[size_aux - 1] == '\n') {
        line[size_aux - 1] = '\0';
    }

    if (line[0] == '\0') {
        return NULL;
    }

    line = tokenize(line);
    if (line == NULL || line->ncommands <= 0) {
        return NULL;
    }

    return line;
}

int main(void)
{
    tline *lines;

    while (1) {
        line = testV();
        if (line == NULL) {
            if (feof(stdin)) {
                printf("\n");
                break;
            }
            continue;
        }

    }

    return 0;
}



































































