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
int es_interno(char *nombre){
    int i;
    for (i = 0; i < (int) (sizeof(internos)/sizeof(internos[0])); i++){
        if (strcmp(internos[i], nombre) == 0){
            return 1;
        }
    }
    return 0;
}

void ejecutar_interno(tline *line){
    printf("interno: %s\n", line->commands[0].argv[0]);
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
            printf("Externo\n");
        }
    }
    printf("\n");
    return 0;
}