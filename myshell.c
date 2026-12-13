// Vamos a hacer una minishell que reciba algunos comandos 
// y los ejecute a la vez separados por tuberias, redirecciones 
// y ejecucion background, asi como mandatos internos
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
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

// Ejecutamos el mandato externo (VERSIÓN NO DEFINITIVA)
void ejecutar_externo(tline *line){
    // Descriptor devuelto
    int descriptor;
    // Estado de finalización del proceso hijo
    int status;
    // Identificador del proceso hijo
    pid_t pid;    
    // Creamos proceso hijo 
    pid = fork();

    // Caso 1 -> fork no ha funcionado (error)
    if (pid == -1) {
        // Mostramos error personalizado
        perror("Error al crear el proceso hijo");
        // Finalizamos proceso indicando que se ha producido un error interno irrecuperable
        exit(EXIT_FAILURE);

    // Caso 2 -> fork ha funcionado (estamos en el hijo)
    } else if (pid == 0) {

        // Si el comando tiene redirección de entrada
        if (line->redirect_input != NULL) {
            // Configuramos la redirección de la entrada 
            descriptor = open(line->redirect_input, O_RDONLY);
            // Si open falla, mostramos error
            if (descriptor == -1) {
                fprintf(stderr, "Error al abrir el archivo de entrada '%s': %s\n", line->redirect_input, strerror(errno));
                _exit(EXIT_FAILURE);
            }
            // Redirigimos la entrada
            if (dup2(descriptor, STDIN_FILENO) == -1) {
                fprintf(stderr, "Error al redireccionar la entrada '%s': %s\n", line->redirect_input, strerror(errno));
                _exit(EXIT_FAILURE);
            }
            // Si el descriptor devuelto es diferente del predeterminado, cerramos el descriptor
            if (descriptor != STDIN_FILENO) {
                // Cerramos el descriptor original
                if (close(descriptor) == -1) {
                    fprintf(stderr, "Error al cerrar el descriptor del archivo '%s': %s\n", line->redirect_input, strerror(errno));
                    _exit(EXIT_FAILURE);
                }        
            }
        }

        // Si el comando tiene redirección de salida estándar (stdout)
        if (line->redirect_output != NULL) {
            // Abrimos o creamos el archivo donde se guardará la salida estándar
            descriptor = open(line->redirect_output, O_WRONLY | O_CREAT | O_TRUNC, 0666);
            // Si open falla, mostramos error
            if (descriptor == -1) {
                fprintf(stderr, "Error al abrir el archivo de salida '%s': %s\n", line->redirect_output, strerror(errno));
                _exit(EXIT_FAILURE);
            }
            // Redirigimos stdout (descriptor 1) al archivo
            if (dup2(descriptor, STDOUT_FILENO) == -1) {
                fprintf(stderr, "Error al redireccionar la salida '%s': %s\n", line->redirect_output, strerror(errno));
                _exit(EXIT_FAILURE);
            }
            // Si el descriptor devuelto es diferente de stdout, cerramos el descriptor adicional
            if (descriptor != STDOUT_FILENO) {
                // El archivo seguirá conectado a stdout
                if (close(descriptor) == -1) {
                    fprintf(stderr, "Error al cerrar el descriptor del archivo de salida '%s': %s\n", line->redirect_output, strerror(errno));
                    _exit(EXIT_FAILURE);
                }
            }
        }

        // Si el comando tiene redirección de salida de errores (stderr)
        if (line->redirect_error != NULL) {
            // Abrimos o creamos el archivo donde se guardarán los errores
            descriptor = open(line->redirect_error, O_WRONLY | O_CREAT | O_TRUNC, 0666);
            // Si open falla, mostramos error
            if (descriptor == -1) {
                fprintf(stderr, "Error al abrir el archivo de errores '%s': %s\n", line->redirect_error, strerror(errno));
                _exit(EXIT_FAILURE);
            }
            // Redirigimos stderr (descriptor 2) al archivo
            if (dup2(descriptor, STDERR_FILENO) == -1) {
                fprintf(stderr, "Error al redireccionar la salida de errores '%s': %s\n", line->redirect_error, strerror(errno));
                _exit(EXIT_FAILURE);
            }
            // Si el descriptor devuelto es diferente de stderr, cerramos el descriptor adicional
            if (descriptor != STDERR_FILENO) {
                // El archivo seguirá conectado a stderr
                if (close(descriptor) == -1) {
                    fprintf(stderr, "Error al cerrar el descriptor del archivo de errores '%s': %s\n", line->redirect_error, strerror(errno));
                    _exit(EXIT_FAILURE);
                }
            }
        }

        // Reemplazamos programa del proceso actual por el programa correspondiente
        execvp(line->commands[0].filename, line->commands[0].argv);
        // Si execvp falla, mostramos el comando y la causa del error
        fprintf(stderr, "Error al ejecutar el mandato '%s': %s\n", line->commands[0].argv[0], strerror(errno));
        // Finalizamos el proceso hijo indicando error
        _exit(EXIT_FAILURE);

    //Caso 3 -> fork ha funcionado (estamos en el padre)
    } else {
        // Proceso padre (NO DEFINITIVO HASTA QUE SE GESTIONEN SEÑALES USANDO VARIABLE status)
        // Esperamos a que termine el proceso hijo
        if (waitpid(pid, &status, 0) == -1) {
            // Mostramos el error de la espera
            perror("Error al esperar la finalización del proceso hijo");
            // Finalizamos el proceso por error interno irrecuperable
            exit(EXIT_FAILURE);
        }
    }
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