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

typedef struct {
    int id;
    char nombre[Tam_Linea];
    pid_t pid;
    int parado;
    } ttrabajo;

ttrabajo trabajos[Tam_Linea];
int n_trabajos = 0;
int siguiente_id = 1;


pid_t pid_terminado;
int i, j;
int aux_estado;
static tline *testV(void) {                                      /* Definimos una función para comprobar los argumentos recibidos */
    
    char linea[Tam_Linea];                                       
    size_t aux_1;                                                
    tline *lineas;  
    


    printf("msh> ");                                             
    fflush(stdout);                                              

    if (fgets(linea, sizeof(linea), stdin) == NULL) {            /* Leemos desde stdin el tamaño de linea; si hay error o EOF, salimos */
        
        return NULL;                                             
    
    }

    aux_1 = strlen(linea);                                       


    if (aux_1 > 0 && linea[aux_1 - 1] == '\n') {                 /* Comprobamso que no esté vacía y que lo último sea un salto de línea */
        
        linea[aux_1 - 1] = '\0';                                 
    
    }

    if (linea[0] == '\0') {                                      /* Comprobamos si la línea quedó vacía (por ejemplo, solo un salto de línea) */
        
        return NULL;                                             
    
    }

    lineas = tokenize(linea);                                    /* Usamos tokenize() pasando linea para separar mandatos, tuberías, redirecciones y fondo */
    
    if (lineas == NULL || lineas->ncommands <= 0) {              /* Comprobamos si tokenize() devolvió NULL o si no detectó ningún mandato */
        
        return NULL;                                             
    
    }

    return lineas;                                               /* Devuelve la estructura lineas ya validada */

}






static void arreglar_tuberias (int (*tubos)[2], int aux_tuberias) {   /* Cierra los extremos de las tuberías */
    
    int aux_2;                                                   

    for (aux_2 = 0; aux_2 < aux_tuberias; aux_2++) {             /* Recorremos las tuberias con un for */
        
        close(tubos[aux_2][0]);                                  
        
        close(tubos[aux_2][1]);                                  
    
    }                                                           /*Hemso cerrado la escritura... */

}


static void ejecutar_bg(int id)
{
    int k;
    int encontrado = -1;

        if (id == 0) {                                  /* Buscar el último mandato parado */
            k = n_trabajos - 1;

            while (k >= 0 && encontrado == -1) {
                if (trabajos[k].parado == 1) {
                    encontrado = k;
                }
                k--;
            }

        } else {                        /* Buscar por identificador */
            k = 0;

            while (k < n_trabajos && encontrado == -1) {
                if (trabajos[k].id == id && trabajos[k].parado == 1) {
                    encontrado = k;
                }
                k++;
            }
        }

    if (encontrado == -1) {
        return;
    }

    if (kill(trabajos[encontrado].pid, SIGCONT) == 0) {
        trabajos[encontrado].parado = 0;

        printf("[%d] %s ejecutándose en segundo plano\n",
               trabajos[encontrado].id,
               trabajos[encontrado].nombre);
    } else {
        perror("bg");
    }
}



static int ejecutar(const tline *lineas) {                       /* Ejecuta los mandatos enlazados por tuberías si ncommands > 1 */
    
    int cont;
    int aux_3;                                                   
    pid_t aux_pid;   
    pid_t pids[Tam_Linea];
    int n_hijos=0;                                            
    int aux_estado;                                              
    int aux_tuberias;                                            
    int tubos[Tam_Linea][2];                                    
    const char *aux_dir;                                         
    char aux_cwd[Tam_Linea];                                     
    mode_t aux_mask;                                             
    long aux_val;                                                
    char *aux_end;                                               
    int aux_fd;                                                  
    int id = 0;
    char *fin;



    if (lineas == NULL || lineas->ncommands <= 0) {              /* volvemos a comprobar el lineas pasado */
        
        return 0;                                               
    
    }



    aux_tuberias = lineas->ncommands - 1;                        /* Estableemos en número de tuberias que necesitamos, que es una menos que los mandatos */
    


    if (aux_tuberias >= Tam_Linea) {                             /* Comprobamos que no se haya ido */
        
        return 0;                                                
    
    }



    for (aux_3 = 0; aux_3 < aux_tuberias; aux_3++) {             /* Creamos las tuberias antes de los hijos */
        
        if (pipe(tubos[aux_3]) < 0) {                            /* Crea lectura en [0] y escritura en [1] */
                                                
            arreglar_tuberias(tubos, aux_3);                     
            
            return 0;                                            
        
        }
    
    }




    for (aux_3 = 0; aux_3 < lineas->ncommands; aux_3++) {        /* Crea un proceso hijo por cada mandato */
        
        

        if (lineas->commands[aux_3].argv == NULL || lineas->commands[aux_3].argv[0] == NULL) { /* Comprueba que exista el mandato y su nombre */
            
            continue;                                            
        
        }



        if (strcmp(lineas->commands[aux_3].argv[0], "exit") == 0) { /* Comprueba si el mandato interno es exit */
            
            if (aux_3 == 0 && lineas->ncommands == 1) {          /* Solo sale si exit se ejecuta sin tuberías */
                
                arreglar_tuberias(tubos, aux_tuberias);         
                
                return 1;                                        
            
            }
            
            fprintf(stderr, "exit: No se puede ejecutar con pipes\n"); /* Avisa si se intenta usar exit en tubería */
            
            continue;                                            
        
        }
        
            if (strcmp(lineas->commands[aux_3].argv[0], "jobs") == 0) {

            if (lineas->ncommands > 1) {

                

            fprintf(stderr, "jobs: no se puede ejecutar con pipes\n");
            continue;
    }

            
    for (cont = 0; cont < n_trabajos; cont++) {

        printf("[%d] ", trabajos[cont].id);                 /*Bucle para imprimir los mandatos*/

        if (cont == n_trabajos - 1) {
            printf("+ ");
        } else {
            printf("- ");
        }

        if (trabajos[cont].parado == 1) {
            printf("Parado ");
        } else {
            printf("Ejecutándose ");
        }

        printf("%s\n", trabajos[cont].nombre);
    }

            continue;
            }
        if (strcmp(lineas->commands[aux_3].argv[0], "bg") == 0) {

            

            if (lineas->ncommands > 1) {
                fprintf(stderr, "bg: no se puede ejecutar con pipes\n"); /* Avisa si se intenta usar exit en tubería */
                continue;
            }

            if (lineas->commands[aux_3].argv[1] != NULL) {

                long valor = strtol(lineas->commands[aux_3].argv[1], &fin, 10); /*Convierte el argumento a número*/

                if (*fin != '\0' || valor <= 0 || valor > 2147483647) {     /*Comprueba si el argumento es válido*/
                    fprintf(stderr, "bg: identificador no válido\n");
                    continue;
                }

                id = (int)valor;
            }

    ejecutar_bg(id);
    continue;
}


        if (strcmp(lineas->commands[aux_3].argv[0], "cd") == 0) { /* Comprueba si el mandato interno es cd */
            
            if (lineas->ncommands > 1) {                         /* cd no debe ejecutarse con pipes */
                
                fprintf(stderr, "cd: No se puede ejecutar con pipes\n"); 
                
                continue;                                        
            
            }

            if (lineas->commands[aux_3].argv[1] == NULL) {       /* Si no recibe argumentos, usa HOME */
                
                aux_dir = getenv("HOME");                       
               
                if (aux_dir == NULL) {                           /* Comprueba si HOME está definido */
                    
                    fprintf(stderr, "cd: HOME no definido\n");   
                    
                    continue;                                   
                
                }
            
            } else {                                             /* Si recibe argumento (ruta relativa o absoluta) */
                
                aux_dir = lineas->commands[aux_3].argv[1];       
            
            }

            if (chdir(aux_dir) < 0) {                            /* Cambia de directorio en el proceso padre */
                
                perror("cd");                                    
               
                continue;                                        
            
            }

            if (getcwd(aux_cwd, sizeof(aux_cwd)) != NULL) {      /* Obtiene la ruta absoluta del nuevo directorio */
                
                printf("%s\n", aux_cwd);                         
            
            } else {                                             /* Si getcwd falla */
                
                perror("getcwd");                                
            
            }

            continue;                                            
        
        }



        if (strcmp(lineas->commands[aux_3].argv[0], "umask") == 0) { /* Comprueba si el mandato interno es umask */
            
            if (lineas->ncommands > 1) {                         /* umask no debe ejecutarse con pipes */
                
                fprintf(stderr, "umask: No se puede ejecutar con pipes\n");
                
                continue;                                        
            
            }

            if (lineas->commands[aux_3].argv[1] == NULL) {       /* Sin argumentos muestra la máscara actual */
                
                aux_mask = umask(0);                             
                
                umask(aux_mask);                                 
                
                printf("%04o\n", (unsigned int)aux_mask);        
                
                continue;                                        
            
            }

            aux_end = NULL;                                      /* Inicializa el puntero de fin de conversión */
            
            aux_val = strtol(lineas->commands[aux_3].argv[1], &aux_end, 8); /* Cambiamos el argumento */

            if (*lineas->commands[aux_3].argv[1] == '\0' || *aux_end != '\0' || aux_val < 0 || aux_val > 0777) { /* Valida número octal */
                
                fprintf(stderr, "umask: mascara octal no valida\n"); 
                
                continue;                                        
            
            }

            aux_mask = (mode_t)aux_val;                          /* Convierte el valor validado a mode_t */
            
            umask(aux_mask);                                     /* Establece la nueva máscara en el proceso padre */
            
            printf("%04o\n", (unsigned int)(0777 & ~aux_mask));  /* Muestra los permisos */
            
            continue;                                            /* No hace fork para umask */
        
        }



        if (lineas->commands[aux_3].filename == NULL) {          /* Si no existe el ejecutable en el sistema */
            
            fprintf(stderr, "%s: No se encuentra el mandato\n", lineas->commands[aux_3].argv[0]); /* Avisamso por stderr */
            
            continue;                                            
        
        }



        aux_pid = fork();                                        /* Crea el hijo correspondiente al mandato aux_3 */
        
        if (aux_pid > 0) {

    pids[n_hijos] = aux_pid;
    
    n_hijos++;

    if (lineas->background == 1 && n_trabajos < Tam_Linea) {

        trabajos[n_trabajos].id = siguiente_id;             /*Guardo la información del mandato para mostrarla cuando se acabe*/
        trabajos[n_trabajos].pid = aux_pid;

        strcpy(trabajos[n_trabajos].nombre,lineas->commands[aux_3].argv[0]);                   /*Se guarda el nombre del mandato*/

        printf("%s\n", trabajos[n_trabajos].nombre);

        printf("[%d] %s parado\n",
            siguiente_id,
            trabajos[n_trabajos].nombre);

        printf("[%d] %d\n", siguiente_id, (int)aux_pid);

        siguiente_id++;
        n_trabajos++;
    }
}
        

        if (aux_pid < 0) {                                       /* Comprueba si fork() falló */
            
            perror("fork");                                      
            
            arreglar_tuberias(tubos, aux_tuberias);              
            
            return 0;                                            
        
        }



        if (aux_pid == 0) {      
               if (lineas->background == 1) {           /* Rama del proceso hijo */
            signal(SIGINT, SIG_IGN);
            signal(SIGTSTP, SIG_IGN);
            } else {
            signal(SIGINT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);
            }                            
            

            if (aux_3 > 0) {                                     /* Si no es el primer mandato, toma entrada de la tubería anterior */
                
                dup2(tubos[aux_3 - 1][0], STDIN_FILENO);        
            
            }
            


            if (aux_3 < aux_tuberias) {                          /* Si no es el último mandato, envía salida a la tubería actual */
                
                dup2(tubos[aux_3][1], STDOUT_FILENO);            
            
            }



            arreglar_tuberias(tubos, aux_tuberias);              /* Cierra todos los descriptores de tubería heredados */



            if (aux_3 == 0 && lineas->redirect_input != NULL) {   /* Redirección de entrada (<) en el primer mandato */
                
                
                aux_fd = open(lineas->redirect_input, O_RDONLY); /* Abre el fichero de entrada en solo lectura */
                
                
                if (aux_fd < 0) {                                /* Comprueba si falló la apertura */
                    
                    
                    perror(lineas->redirect_input);             
                   
                    _exit(1);                                    /* Sale del hijo sin ejecutar el mandato */
                
                
                }
            
                
                dup2(aux_fd, STDIN_FILENO);                      
                
                close(aux_fd);                                   
            
            
            }



            if (aux_3 == aux_tuberias && lineas->redirect_output != NULL) { /* Redireccionamos la salida (>) en el último mandato */
                
                
                aux_fd = open(lineas->redirect_output, O_WRONLY | O_CREAT | O_TRUNC, 0666); 
                
                
                if (aux_fd < 0) {                                /* Comprueba si falló la apertura */
                    
                    
                    perror(lineas->redirect_output);            
                   
                    _exit(1);                                    
                
                
                }
                
                
                dup2(aux_fd, STDOUT_FILENO);                     
                
                close(aux_fd);                                  
            
            
            }





            if (aux_3 == aux_tuberias && lineas->redirect_error != NULL) { /* Redirección de error (>&) en el último mandato */
                
                
                aux_fd = open(lineas->redirect_error, O_WRONLY | O_CREAT | O_TRUNC, 0666); /* Abre/crea y trunca error */
                
                
                if (aux_fd < 0) {                                /* Comprueba si falló la apertura */
                    
                    perror(lineas->redirect_error);              
                    
                    _exit(1);                                   
                
                }
                
                
                dup2(aux_fd, STDERR_FILENO);                     
                close(aux_fd);                                   
            
            
            }



            execv(lineas->commands[aux_3].filename, lineas->commands[aux_3].argv);  /* Ejecuta el mandato */
            


            _exit(1);                                            /* Termina el hijo sin vaciar búferes heredados */
        


        }
    
    }



    arreglar_tuberias(tubos, aux_tuberias);                      /* El padre cierra sus extremos para que los hijos */


    if (lineas->background == 1) {
            
    if (n_hijos > 0) {
      return 0;                                                 /* Si hay hijos en segundo plano, no esperamos a que terminen */
    }


    } else {

     for (aux_3 = 0; aux_3 < n_hijos; aux_3++) {

    pid_t resultado;

    resultado = waitpid(pids[aux_3], &aux_estado, WUNTRACED);

    if (resultado > 0) {

        if (WIFSTOPPED(aux_estado) && n_trabajos < Tam_Linea) {

                trabajos[n_trabajos].id = siguiente_id;        /*Guardamos los datos del mandato por si tenemos que voler a ejecutarlo*/
                trabajos[n_trabajos].pid = pids[aux_3];
                trabajos[n_trabajos].parado = 1;

                strcpy(trabajos[n_trabajos].nombre,       /* Se guarda el nombre del mandato */
                lineas->commands[aux_3].argv[0]);

                printf("%s\n", trabajos[n_trabajos].nombre);

                printf("[%d] %s parado\n",
                    siguiente_id,
                    trabajos[n_trabajos].nombre);

                siguiente_id++;
                n_trabajos++;
                    }

        else if (WIFSIGNALED(aux_estado)) {
            printf("%s acabado\n",
                   lineas->commands[aux_3].argv[0]);
        }

        else if (WIFEXITED(aux_estado)) {
            printf("%s acabado\n",
                   lineas->commands[aux_3].argv[0]);
        }
    }
}

    return 0;

    }


                                                      
    
}


int main(void) {                                                 /* Bucle principal de la minishell */
    signal(SIGINT, SIG_IGN);
    signal(SIGTSTP, SIG_IGN);
    tline *lineas;                                               
    int salir;                                                   

    while (1) {                                                  /* Repite hasta interrumpir o cerrar la entrada */

        
                
        while ((pid_terminado = waitpid(-1, &aux_estado, WNOHANG)) > 0) {

    for (i = 0; i < n_trabajos; i++) {

        if (trabajos[i].pid == pid_terminado) {

        printf("[%d] %s terminado\n",                                  /*Muestra los trabajos finalizados si los hay*/
        trabajos[i].id,                                                     
        trabajos[i].nombre);

            for (j = i; j < n_trabajos - 1; j++) {
                trabajos[j] = trabajos[j + 1];
            }

            n_trabajos--;

            break;
        }
    }
}

        lineas = testV();                                        /* Lee, limpia y comprueba la línea */
        
        if (lineas == NULL) {                                    /* Si no hay mandatos válidos */
            
            continue;                                            
        
        }
        
        salir = ejecutar(lineas);                                /* Ejecuta los mandatos y comprueba si se pidió exit */
        
        if (salir != 0) {                                        
            
            break;                                               /* Sale del bucle principal */
        
        }
    
    }

    return 0;                                                    /* Fin normal del programa */

}