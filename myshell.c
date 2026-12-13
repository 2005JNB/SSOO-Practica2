// Vamos a hacer una minishell que reciba algunos comandos 
// y los ejecute a la vez separados por tuberias, redirecciones 
// y ejecucion background, asi como mandatos internos
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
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
// Stub, aqui ejecutaremos el comando
void ejecutar_interno(tline *line){
    printf("interno: %s\n", line->commands[0].argv[0]);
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
    return 0;
}