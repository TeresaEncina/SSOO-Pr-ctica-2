#include <stdio.h>
#include <string.h>
#include "parser.h"

    #define Tam_Linea 1024


static tline *testV(void)                                        /* Definimos una función privada para comprobar los argumentos recibidos */
{
    char linea [Tam_Linea];                                      /* Usamos la variable de tamaño de linea, y deficnimos un char linea con ese tamaño */
    size_t aux_1;                                                /* Definimos un auxiliar con size_t, el cual hemos incluido más arriba */
    tline *lineas;                                               /* Definimos un puntero auxiliar de tline */

    printf("msh> ");                                             /* Imprimimos msh>  en la salida normal, en la estándar. */
    fflush(stdout);                                              /* Se muestra msh>  en pantalla de inmediato, si o si  */

    if (fgets(linea, sizeof(linea), stdin) == NULL) {            /* Leemos desde stdin, el tamaño definido en linea, y luego valoramos, si hay un error, u otra razón que no lo haga valido, termina */

        return NULL;                                             /* Devuelve NULL */

    }

    aux_1 = strlen(linea);                                       /* Cuantos caracteres tiene linea */

    if (aux_1 > 0 && linea[aux_1 - 1] == '\n') {                 /*  */

        linea[aux_1 - 1] = '\0';

    }

    if (linea[0] == '\0') {

        return NULL;

    }

    lineas = tokenize(line);
    if (lineas == NULL || lineas->ncommands <= 0) {

        return NULL;

    }

    return lineas;

}