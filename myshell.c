// Vamos a hacer una minishell que reciba algunos comandos 
// y los ejecute a la vez separados por tuberias, redirecciones 
// y ejecucion background, asi como mandatos internos
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include "parser.h"
#define LINE_SIZE 1024

// Comandos internos disponibles 
const char *internos[] = {"cd", "exit", "umask", "jobs", "bg"};

// Comprueba si el comando que hemos pasado es interno
int es_interno(const char *nombre){
    int i;
    for (i = 0; i < (int) (sizeof(internos)/sizeof(internos[0])); i++){
        if (strcmp(internos[i], nombre) == 0){
            return 1;
        }
    }
    return 0;
}
// Ejecutamos el mandato cd
void mandato_cd(tline *line){
    // Variables de la ruta de destino y variable para comprobar en que dirección estamos actualmente
    char *ruta_destino;
    char ruta_actual[PATH_MAX];

    // Si se usa con tuberias
    if (line->ncommands > 1){
        fprintf(stderr,"cd: No se puede usar con tuberias\n");
        return;
    }
    // Solamente se pasa cd
    if (line->commands[0].argc == 1){
        ruta_destino = getenv("HOME");
        if (ruta_destino == NULL){
            fprintf(stderr,"cd: variable HOME no definida\n");
            return;
        }
    }
    // Se pasa cd con 1 ruta
    else if (line->commands[0].argc == 2){
        ruta_destino = line->commands[0].argv[1];
    }
    // Se pasa mas de una ruta
    else {
            fprintf(stderr,"cd: se debe de pasar solamente una ruta\n");
            return;
    }
    // Hacemos el cambio a la ruta destino
    if (chdir(ruta_destino) != 0){
        fprintf(stderr, "cd: %s: %s\n", ruta_destino, strerror(errno));
        return;
    }
    // Comprobamos que estamos en la dirección deseada
    if (getcwd(ruta_actual, PATH_MAX) == NULL){
        fprintf(stderr, "cd: no se pudo obtener el directorio actual %s, el error es %s\n", ruta_destino, strerror(errno));
        return;
    }
    printf("%s\n", ruta_actual);
}

// Liberamos los recursos tanto en el exit como con control D
void liberar_recursos(void){
    // Pendiente: liberar la lista de jobs cuando exista
}

// Gestionamos el mandato exit
void mandato_exit(tline *line){
    // Si se usa con tuberias
    if (line->ncommands > 1){
        fprintf(stderr,"exit: No se puede usar con tuberias\n");
        return;
    }
    // Se pasa con algun otro argumento aparte de exit
    else if (line->commands[0].argc > 1){
            fprintf(stderr,"exit: no se debe de pasar ningun argumento\n");
            return;
    }
    // Liberamos recursos
    liberar_recursos();
    // Salimos del proceso
    exit(EXIT_SUCCESS) ;
}
// Stub, aqui ejecutaremos el comando
void ejecutar_interno(tline *line){
    if (strcmp(line->commands[0].argv[0], "cd") == 0){
        mandato_cd(line);
    } 
    else if (strcmp(line->commands[0].argv[0], "exit") == 0){
        mandato_exit(line);
    } 
    else {
        printf("interno: %s\n", line->commands[0].argv[0]);
    }
}

// Comprobamos que el mandato existe
int comprobar_mandatos(tline *line){
    int i;
    int bandera = 1;
    for (i = 0; i < line->ncommands; i++){
        if (line->commands[i].filename == NULL){
            fprintf(stderr,"%s: No se encuentra el mandato\n",line->commands[i].argv[0]);
            bandera = 0;
        }
    }
    return bandera;
}

// Stub, aqui lo ejecutaremos el comando
void ejecutar_externo(tline *line){
    printf("externo: %d mandatos\n", line->ncommands);
}

int main(void){
    // Buffer de la linea con los comandos que vamos a recibir
    char buffer[LINE_SIZE];
    // Puntero a tline
    tline *line;
    // Bucle infinito que va a recibir los comandos
    while (1) {
        // Print con el inicio de la línea
        printf("msh> ");
        // Vaciamos el buffer
        fflush(stdout);
        // Leemos hacia el buffer desde la entrada
        if (fgets(buffer, LINE_SIZE, stdin) == NULL){
            break;
        } 
        line = tokenize(buffer);
        // En caso de que la linea no tenga nada o no tenga comandos volvemos al principio del bucle
        if(line == NULL || line->ncommands == 0){
            continue;
        }
        // Comando interno
        if (es_interno(line->commands[0].argv[0])){
            ejecutar_interno(line);
        } 
        // Comando externo
        else {
            if (comprobar_mandatos(line) == 1){
                ejecutar_externo(line);
            }
        }
    }
    printf("\n");
    liberar_recursos();
    return 0;
}