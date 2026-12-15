#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include "parser.h"




#define Tam_Linea 1024




static tline *testV(void) {                                      /* Definimos una función para comprobar los argumentos recibidos */
    
    char linea[Tam_Linea];                                       /* Usamos la constante de tamaño de línea y definimos un char linea con ese tamaño */
    size_t aux_1;                                                /* Definimos un auxiliar con size_t, el cual hemos incluido más arriba */
    tline *lineas;                                               /* Definimos un puntero auxiliar de tline */

    printf("msh> ");                                             /* Imprimimos msh> en la salida normal, en la estándar */
    fflush(stdout);                                              /* Se muestra msh> en pantalla de inmediato, sí o sí */

    if (fgets(linea, sizeof(linea), stdin) == NULL) {            /* Leemos desde stdin el tamaño de linea; si hay error o EOF, salimos */
        
        return NULL;                                             /* Devuelve NULL */
    
    }

    aux_1 = strlen(linea);                                       /* Cuántos caracteres tiene linea */

    if (aux_1 > 0 && linea[aux_1 - 1] == '\n') {                 /* Comprueba que no esté vacía y que lo último sea un salto de línea */
        
        linea[aux_1 - 1] = '\0';                                 /* Limpiamos el salto de línea final */
    
    }

    if (linea[0] == '\0') {                                      /* Comprobamos si la línea quedó vacía (por ejemplo, solo un salto de línea) */
        
        return NULL;                                             /* Devuelve NULL si no hay nada que analizar */
    
    }

    lineas = tokenize(linea);                                    /* Usamos tokenize() pasando linea para separar mandatos, tuberías, redirecciones y fondo */
    
    if (lineas == NULL || lineas->ncommands <= 0) {              /* Comprobamos si tokenize() devolvió NULL o si no detectó ningún mandato */
        
        return NULL;                                             /* Devuelve NULL */
    
    }

    return lineas;                                               /* Devuelve la estructura lineas ya validada */

}






static void arreglar_tuberias (int (*tubos)[2], int aux_tuberias) {   /* Cierra los extremos de las tuberías */
    
    int aux_2;                                                   /* variable puesta para recorrer, es como un indie */

    for (aux_2 = 0; aux_2 < aux_tuberias; aux_2++) {             /* Recorremos las tuberias con un for */
        
        close(tubos[aux_2][0]);                                  /* Cerramos la lectura */
        
        close(tubos[aux_2][1]);                                  /* Cerramos la escritura */
    
    }

}






static int ejecutar(const tline *lineas) {                       /* Ejecuta los mandatos enlazados por tuberías si ncommands > 1 */
    
    int aux_3;                                                   /* Índice para recorrer cada mandato de lineas->commands */
    pid_t aux_pid;                                               /* el deuvelto por fork */
    int aux_estado;                                              /* aux_estado de finalización devuelto por waitpid() */
    int aux_tuberias;                                            /* numero de tuberias que necesitamos */
    int tubos[Tam_Linea][2];                                     /* Arreglo de descriptores para las tuberías */
    const char *aux_dir;                                         /* Ruta destino para el mandato interno cd */
    char aux_cwd[Tam_Linea];                                     /* Almacena la ruta absoluta actual tras cd */
    mode_t aux_mask;                                             /* Máscara actual o nueva para umask */
    long aux_val;                                                /* Valor numérico octal leído en umask */
    char *aux_end;                                               /* Puntero de control tras strtol en umask */
    int aux_fd;                                                  /* Descriptor temporal para abrir ficheros de redirección */



    if (lineas == NULL || lineas->ncommands <= 0) {              /* volvemos a comprobar el lineas pasado */
        
        return 0;                                                /* Sale si no hay mandatos */
    
    }



    aux_tuberias = lineas->ncommands - 1;                        /* Estableemos en número de tuberias que necesitamos, que es una menos que los mandatos */
    


    if (aux_tuberias >= Tam_Linea) {                             /* Comprobamos que no se haya ido */
        
        return 0;                                                /* Sale */
    
    }



    for (aux_3 = 0; aux_3 < aux_tuberias; aux_3++) {             /* Creamos las tuberias antes de los hijos */
        
        if (pipe(tubos[aux_3]) < 0) {                            /* Crea lectura en [0] y escritura en [1] */
                                                
            arreglar_tuberias(tubos, aux_3);                     /* Usamos la función, para cerrar ambos extremos de nuestra tuberia */
            
            return 0;                                            /* terminamos */
        
        }
    
    }




    for (aux_3 = 0; aux_3 < lineas->ncommands; aux_3++) {        /* Crea un proceso hijo por cada mandato */
        
        

        if (lineas->commands[aux_3].argv == NULL || lineas->commands[aux_3].argv[0] == NULL) { /* Comprueba que exista el mandato y su nombre */
            
            continue;                                            /* Salta si el mandato está vacío */
        
        }



        if (strcmp(lineas->commands[aux_3].argv[0], "exit") == 0) { /* Comprueba si el mandato interno es exit */
            
            if (aux_3 == 0 && lineas->ncommands == 1) {          /* Solo sale si exit se ejecuta sin tuberías */
                
                arreglar_tuberias(tubos, aux_tuberias);          /* Cierra las tuberías abiertas */
                return 1;                                        /* Indica a main() que debe terminar la minishell */
            
            }
            
            fprintf(stderr, "exit: No se puede ejecutar con pipes\n"); /* Avisa si se intenta usar exit en tubería */
            continue;                                            /* Salta este mandato */
        
        }



        if (strcmp(lineas->commands[aux_3].argv[0], "cd") == 0) { /* Comprueba si el mandato interno es cd */
            
            if (lineas->ncommands > 1) {                         /* cd no debe ejecutarse con pipes */
                
                fprintf(stderr, "cd: No se puede ejecutar con pipes\n"); /* Avisa por stderr */
                continue;                                        /* Salta este mandato */
            
            }

            if (lineas->commands[aux_3].argv[1] == NULL) {       /* Si no recibe argumentos, usa HOME */
                
                aux_dir = getenv("HOME");                        /* Obtiene la ruta de HOME del entorno */
                if (aux_dir == NULL) {                           /* Comprueba si HOME está definido */
                    
                    fprintf(stderr, "cd: HOME no definido\n");   /* Avisa por stderr */
                    continue;                                    /* Vuelve al bucle */
                
                }
            
            } else {                                             /* Si recibe argumento (ruta relativa o absoluta) */
                
                aux_dir = lineas->commands[aux_3].argv[1];       /* Toma la ruta indicada */
            
            }

            if (chdir(aux_dir) < 0) {                            /* Cambia de directorio en el proceso padre */
                
                perror("cd");                                    /* Muestra el error del sistema si falla */
                continue;                                        /* Vuelve al bucle */
            
            }

            if (getcwd(aux_cwd, sizeof(aux_cwd)) != NULL) {      /* Obtiene la ruta absoluta del nuevo directorio */
                
                printf("%s\n", aux_cwd);                         /* Escribe la ruta absoluta por salida estándar */
            
            } else {                                             /* Si getcwd falla */
                
                perror("getcwd");                                /* Muestra el error */
            
            }

            continue;                                            /* No hace fork para cd */
        
        }



        if (strcmp(lineas->commands[aux_3].argv[0], "umask") == 0) { /* Comprueba si el mandato interno es umask */
            
            if (lineas->ncommands > 1) {                         /* umask no debe ejecutarse con pipes */
                
                fprintf(stderr, "umask: No se puede ejecutar con pipes\n"); /* Avisa por stderr */
                continue;                                        /* Salta este mandato */
            
            }

            if (lineas->commands[aux_3].argv[1] == NULL) {       /* Sin argumentos muestra la máscara actual */
                
                aux_mask = umask(0);                             /* Lee la máscara actual */
                umask(aux_mask);                                 /* Restaura la máscara sin modificarla */
                printf("%04o\n", (unsigned int)aux_mask);        /* Imprime la máscara actual en octal */
                continue;                                        /* No hace fork para umask */
            
            }

            aux_end = NULL;                                      /* Inicializa el puntero de fin de conversión */
            aux_val = strtol(lineas->commands[aux_3].argv[1], &aux_end, 8); /* Convierte el argumento en octal */

            if (*lineas->commands[aux_3].argv[1] == '\0' || *aux_end != '\0' || aux_val < 0 || aux_val > 0777) { /* Valida número octal */
                
                fprintf(stderr, "umask: mascara octal no valida\n"); /* Informa si la entrada no es un octal válido */
                continue;                                        /* Vuelve al bucle */
            
            }

            aux_mask = (mode_t)aux_val;                          /* Convierte el valor validado a mode_t */
            umask(aux_mask);                                     /* Establece la nueva máscara en el proceso padre */
            printf("%04o\n", (unsigned int)(0777 & ~aux_mask));  /* Muestra los permisos por defecto de la resta bitwise */
            continue;                                            /* No hace fork para umask */
        
        }



        if (lineas->commands[aux_3].filename == NULL) {          /* Si no existe el ejecutable en el sistema */
            
            fprintf(stderr, "%s: No se encuentra el mandato\n", lineas->commands[aux_3].argv[0]); /* Avisa por stderr */
            
            continue;                                            /* Continúa con el siguiente mandato */
        
        }



        aux_pid = fork();                                        /* Crea el hijo correspondiente al mandato aux_3 */
        


        if (aux_pid < 0) {                                       /* Comprueba si fork() falló */
            
            perror("fork");                                      /* Muestra el error del sistema */
            arreglar_tuberias(tubos, aux_tuberias);              /* Cierra todas las tuberías abiertas */
            
            return 0;                                            /* Aborta el resto de la línea */
        
        }



        if (aux_pid == 0) {                                      /* Rama del proceso hijo */
            
            

            if (aux_3 > 0) {                                     /* Si no es el primer mandato, toma entrada de la tubería anterior */
                
                dup2(tubos[aux_3 - 1][0], STDIN_FILENO);         /* Redirige stdin a lectura de la tubería previa */
            
            }
            


            if (aux_3 < aux_tuberias) {                          /* Si no es el último mandato, envía salida a la tubería actual */
                
                dup2(tubos[aux_3][1], STDOUT_FILENO);            /* Redirige stdout a escritura de la tubería actual */
            
            }



            arreglar_tuberias(tubos, aux_tuberias);              /* Cierra todos los descriptores de tubería heredados */



            if (aux_3 == 0 && lineas->redirect_input != NULL) {   /* Redirección de entrada (<) en el primer mandato */
                
                
                aux_fd = open(lineas->redirect_input, O_RDONLY); /* Abre el fichero de entrada en solo lectura */
                
                
                if (aux_fd < 0) {                                /* Comprueba si falló la apertura */
                    
                    
                    perror(lineas->redirect_input);              /* Muestra el error por stderr */
                    _exit(1);                                    /* Sale del hijo sin ejecutar el mandato */
                
                
                }
                
                
                dup2(aux_fd, STDIN_FILENO);                      /* Conecta la entrada estándar al fichero */
                close(aux_fd);                                   /* Cierra el descriptor original tras duplicar */
            
            
            }



            if (aux_3 == aux_tuberias && lineas->redirect_output != NULL) { /* Redirección de salida (>) en el último mandato */
                
                
                aux_fd = open(lineas->redirect_output, O_WRONLY | O_CREAT | O_TRUNC, 0666); /* Abre/crea y trunca salida */
                
                
                if (aux_fd < 0) {                                /* Comprueba si falló la apertura */
                    
                    
                    perror(lineas->redirect_output);             /* Muestra el error por stderr */
                    _exit(1);                                    /* Sale del hijo sin ejecutar el mandato */
                
                
                }
                
                
                dup2(aux_fd, STDOUT_FILENO);                     /* Conecta la salida estándar al fichero */
                close(aux_fd);                                   /* Cierra el descriptor original tras duplicar */
            
            
            }





            if (aux_3 == aux_tuberias && lineas->redirect_error != NULL) { /* Redirección de error (>&) en el último mandato */
                
                
                aux_fd = open(lineas->redirect_error, O_WRONLY | O_CREAT | O_TRUNC, 0666); /* Abre/crea y trunca error */
                
                
                if (aux_fd < 0) {                                /* Comprueba si falló la apertura */
                    
                    perror(lineas->redirect_error);              /* Muestra el error por stderr */
                    
                    _exit(1);                                    /* Sale del hijo sin ejecutar el mandato */
                
                }
                
                
                dup2(aux_fd, STDERR_FILENO);                     /* Conecta la salida de error al fichero */
                close(aux_fd);                                   /* Cierra el descriptor original tras duplicar */
            
            
            }



            execv(lineas->commands[aux_3].filename, lineas->commands[aux_3].argv); /* Ejecuta el mandato */
            


            _exit(1);                                            /* Termina el hijo sin vaciar búferes heredados */
        


        }
    
    }



    arreglar_tuberias(tubos, aux_tuberias);                      /* El padre cierra sus extremos para que los hijos */



    for (aux_3 = 0; aux_3 < lineas->ncommands; aux_3++) {        /* Esperamos a que terminen todos los hijos */
        

        wait(&aux_estado);                                       /* Recoge el aux_estado de cada hijo */
    

    }

    return 0;                                                    /* Continúa con normalidad en el bucle principal */
    
}







int main(void) {                                                 /* Bucle principal de la minishell */
    
    tline *lineas;                                               /* Puntero donde guardaremos los mandatos usando testV */
    int salir;                                                   /* Indica si se debe salir del bucle de la minishell */

    while (1) {                                                  /* Repite hasta interrumpir o cerrar la entrada */
        
        lineas = testV();                                        /* Lee, limpia y comprueba la línea */
        
        if (lineas == NULL) {                                    /* Si no hay mandatos válidos */
            
            continue;                                            /* Vuelve a mostrar el prompt */
        
        }
        
        salir = ejecutar(lineas);                                /* Ejecuta los mandatos y comprueba si se pidió exit */
        
        if (salir != 0) {                                        /* Si se ejecutó exit */
            
            break;                                               /* Sale del bucle principal */
        
        }
    
    }

    return 0;                                                    /* Fin normal del programa */

}