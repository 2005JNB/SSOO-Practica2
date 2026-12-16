/* Interprete de mandatos que lee de la entrada estándar con tuberias, redirecciones, background y mandatos internos*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <signal.h>
#include <errno.h>
#include <limits.h>
#include "parser.h"
#define LINE_SIZE 1024
// Los dos estados en los que puede estar un job
#define EN_EJECUCION 0
#define PARADO 1

// Estructura de un job
typedef struct {
    int id_job; // Id del job
    pid_t *pid_procesos; // puntero de pids de los procesos
    int num_pids; // numero de pids totales
    int pids_vivos; // pids vivos ahora mismo
    int estado; // estado de el job
    char *texto_linea; // texto que va a tener
} tjob;

tjob *jobs = NULL; // puntero a jobs
int num_jobs = 0; // numero de jobs

// Comandos internos disponibles
const char *internos[] = {"cd", "exit", "umask", "jobs", "bg"};
// Indica si hay algun mandato en primer plano
volatile sig_atomic_t mandato_foreground = 0;

// Añadimos un job, devuelve el numero de job o -1 si hay error
int anadir_job(pid_t *pids, int num_pids, int estado, const char *texto_linea){
    // Numero de job nuevo
    int numero_nuevo = 1;
    // Para for
    int i;
    // tjob temporal
    tjob *temporal;
    // Asignamos el nuevo id al nuevo job
    for (i = 0; i < num_jobs; i++){
        if (jobs[i].id_job >= numero_nuevo){
            numero_nuevo = jobs[i].id_job + 1;
        }
    }
    // Reservamos un array temporal para el nuevo job
    temporal = realloc(jobs, (num_jobs + 1) * sizeof(tjob));
    if (temporal == NULL){
        fprintf(stderr, "Error a la hora de asignar los jobs\n");
        return -1;
    }
    else {
        jobs = temporal;
    }
    // Reservamos espacio para los pids
    jobs[num_jobs].pid_procesos = malloc(num_pids * sizeof(pid_t));
    if (jobs[num_jobs].pid_procesos == NULL){
        fprintf(stderr, "Error a la hora de asignar los pids a los procesos del job\n");
        return -1;
    }
    // Asignamos los pids
    for (i = 0; i < num_pids; i++){
         jobs[num_jobs].pid_procesos[i] = pids[i];
    }
    // Asignamos el texto de la linea
    jobs[num_jobs].texto_linea = strdup(texto_linea);
    if (jobs[num_jobs].texto_linea == NULL){
        free(jobs[num_jobs].pid_procesos);
        fprintf(stderr, "Error a la hora de asignar el texto de la linea\n");
        return -1;
    }
    // Asignamos el id del job
    jobs[num_jobs].id_job = numero_nuevo;

    // Asignamos el numero de pids
    jobs[num_jobs].num_pids = num_pids;

    // Contamos únicamente los procesos que todavia no han finalizado
    // Los PID con valor 0 corresponden a procesos ya recogidos por waitpid()
    jobs[num_jobs].pids_vivos = 0;
    for (i = 0; i < num_pids; i++) {
        if (pids[i] != 0) {
            jobs[num_jobs].pids_vivos++;
        }
    }

    // Asignamos el estado
    jobs[num_jobs].estado = estado;

    // Pasamos al siguiente job
    num_jobs = num_jobs + 1;
    return numero_nuevo;
}

// Eliminar un job
void eliminar_job(int posicion){
    int i;
    // Liberamos el espacio de los pids
    free(jobs[posicion].pid_procesos);
    // Liberamos el espacio del texto de linea
    free(jobs[posicion].texto_linea);
    for (i = posicion; i < num_jobs - 1; i++){
        jobs[i] = jobs[i + 1];
    }
    num_jobs = num_jobs - 1;
}


// Comprobamos el estado de los jobs para recoger los que estan en segundo plano
void comprobar_jobs(void){
    int i;
    int k;
    // Estatus del job
    int status;
    // resultado del pid
    pid_t resultado;
    for (i = num_jobs - 1; i >= 0; i--){
        for (k = 0; k < jobs[i].num_pids; k++){
            // Caso de que no se ha recogido todavia
            if (jobs[i].pid_procesos[k] != 0){
                // Comprobamos si el proceso ha terminado sin bloquear la MiniShell
                // Si la llamada ha sido interrumpida, volvemos a intentarlo
                do {
                    resultado = waitpid(jobs[i].pid_procesos[k], &status, WNOHANG | WUNTRACED);
                } while (resultado == -1 && errno == EINTR);
                // Comprobamos si el proceso ha cambiado de estado
                if (resultado == jobs[i].pid_procesos[k]) {
                    // Si ha finalizado, eliminamos su PID
                    if (WIFEXITED(status) || WIFSIGNALED(status)) {
                        jobs[i].pid_procesos[k] = 0;
                        jobs[i].pids_vivos--;
                    // Si se ha detenido conservamos su PID
                    } else if (WIFSTOPPED(status)) {
                        jobs[i].estado = PARADO;
                    }
                // Si el proceso ya no esta pendiente de recoger
                } else if (resultado == -1 && errno == ECHILD) {
                    jobs[i].pid_procesos[k] = 0;
                    jobs[i].pids_vivos--;
                } else if (resultado == -1) {
                    perror("Error al comprobar el estado del proceso hijo");
                }
            }
        }
        if (jobs[i].pids_vivos == 0){
            printf("[%d]+ Done\t%s\n", jobs[i].id_job, jobs[i].texto_linea);
            eliminar_job(i);
        }
    }
}


// Manejamos las señaes que nos llegan
void manejador_senales(int senal){
    (void) senal;
    // Si hay algun mandato en foreground muere, y el propio bucle main va a imprimir el msh
    if (mandato_foreground == 1){
        write(STDOUT_FILENO, "\n", sizeof("\n") - 1);
    }
    // La shell esta esperando un prompt
    else {
        write(STDOUT_FILENO, "\nmsh> ", sizeof("\nmsh> ") - 1);
    }
}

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
    int i;
    for (i = 0; i < num_jobs; i++){
        free(jobs[i].pid_procesos);
        free(jobs[i].texto_linea);
    }
    free(jobs);
    jobs = NULL;
    num_jobs = 0;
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

// Mandato sobre umask
void mandato_umask(tline *line){
    // Mascara que vamos a tener
    mode_t mascara;
    // valor que vamos a usar en la mascara
    long valor;
    // Valor de fin del puntero para saber donde acaba la mascara
    char *fin_puntero;

    // Si se usa con tuberias
    if (line->ncommands > 1){
        fprintf(stderr, "umask: No se puede usar con tuberias\n");
        return;
    }
    // Si tiene no tiene argumentos
    else if (line->commands[0].argc == 1){
        mascara = umask(0);
        umask(mascara);
        printf("%04o\n", mascara);
    }
    // Si tiene un argumento
    else if (line->commands[0].argc == 2){
        valor = strtol(line->commands[0].argv[1], &fin_puntero, 8);
        // Comprobamos si la mascara es valida
        if (fin_puntero == line->commands[0].argv[1] || *fin_puntero != '\0' || valor < 0 || valor > 0777){
            fprintf(stderr, "umask: máscara no válida\n");
            return;
        }
        // En caso de que sea valida ejecutamos el umask
        else {
            umask((mode_t) valor);
        }
    }
    // Mas de un argumento
    else {
        fprintf(stderr, "umask: demasiados argumentos\n");
        return;
    }
}
// Mandato de jobs
void mandato_jobs(tline *line){
    int i;
    // Simbolo que va a tener cada job
    char simbolo;
    // Comprobamos que no se usa con tuberias ni argumentos
    if(line->commands[0].argc > 1 || line->ncommands > 1){
        fprintf(stderr, "jobs: no admite argumentos ni tuberías\n");
        return;
    }
    // Comprobamos que jobs tenemos
    comprobar_jobs();

    for (i = 0; i < num_jobs; i++){
        simbolo = ' ';
        if(i == num_jobs - 1){
            simbolo = '+';
        }
        else if(i == num_jobs - 2){
            simbolo = '-';
        }
        if(jobs[i].estado == PARADO){
             printf("[%d]%c Stopped\t%s\n", jobs[i].id_job, simbolo, jobs[i].texto_linea);
        }
        else{
             printf("[%d]%c Running\t%s\n", jobs[i].id_job, simbolo, jobs[i].texto_linea);
        }
    }
}

// Mandato de bg, reanuda un trabajo que estaba parado
void mandato_bg(tline *line){
    // Posición del array de jobs del trabajo a reanudar
    int posicion = -1;
    int i;
    int k;
    // Numero de trabajo que escribe el usuario
    long numero;
    // Donde dejo de leer strtol
    char *fin;
    // Como bandera, se pone a 1 si hay algun error
    int error = 0;

    // Actualizamos los trabajos antes de buscar el que queremos reanudar
    comprobar_jobs();
    // Si se pasa mas de un parametro o se usan tuberías
    if (line->ncommands > 1 || line->commands[0].argc > 2){
        fprintf(stderr, "bg: solo se puede pasar un parametro\n");
        return;
    }
    // Si se ha pasado sin ningun numero, reanudamos el ultimo parado
    if (line->commands[0].argc == 1){
        // Recorremos del final al principio, y el primero que encontremos parado lo asignamos a posición
        for (i = num_jobs - 1; i >= 0; i--){
            if (jobs[i].estado == PARADO){
                posicion = i;
                break;
            }
        }
        // Si no se ha encontrado ninguno parado hacemos return sin hacer nada
        if (posicion == -1){
            return;
        }
    }
    // Si si que se ha pasado algun número
    else if (line->commands[0].argc == 2){
        // Asignamos a numero el numero que ha introducido el usuario
        numero = strtol(line->commands[0].argv[1], &fin, 10);
        // Si el número no es valido por que no se ha leido ninguna cifra o sobran caracteres
        if (fin == line->commands[0].argv[1] || *fin != '\0'){
            fprintf(stderr, "bg: número de trabajo no válido\n");
            return;
        }
        // Buscamos la posición del numero, si la encontramos salimos del bucle
        for (i = 0; i < num_jobs; i++){
            if (jobs[i].id_job == numero){
                posicion = i;
                break;
            }
        }
        // Si no se ha encontrado la posición lanzamos un error
        if (posicion == -1){
            fprintf(stderr, "bg: no existe el trabajo %ld\n", numero);
            return;
        }
        // Si el trabajo ya estaba en ejecución también lanzamos un error
        if (jobs[posicion].estado != PARADO){
            fprintf(stderr, "bg: el trabajo %ld ya está en ejecución\n", numero);
            return;
        }
    }
    // Recorremos el array de pids para encontrar alguno que se adistinto de 0
    for (k = 0; k < jobs[posicion].num_pids; k++){
        if (jobs[posicion].pid_procesos[k] != 0){
            // Enviamos una señal para que se reanude
            if (kill(jobs[posicion].pid_procesos[k], SIGCONT) == -1){
                perror("bg: error al reanudar el proceso");
                error = 1;
            }
        }
    }
    // Actualizamos el estado si todos los procesos se han podido reanudar
    if (error == 0) {
        // job en ejecución
        jobs[posicion].estado = EN_EJECUCION;
        printf("[%d]+ %s\n", jobs[posicion].id_job, jobs[posicion].texto_linea);
    }
}

void ejecutar_interno(tline *line){
    // Caso de que es cd
    if (strcmp(line->commands[0].argv[0], "cd") == 0){
        mandato_cd(line);
    }
    // Caso de que es exit
    else if (strcmp(line->commands[0].argv[0], "exit") == 0){
        mandato_exit(line);
    }
    // Caso de que es umask
    else if (strcmp(line->commands[0].argv[0], "umask") == 0){
        mandato_umask(line);
    }
    // Caso de que es jobs
    else if (strcmp(line->commands[0].argv[0], "jobs") == 0){
        mandato_jobs(line);
    }
    // Caso de que es bg
    else if (strcmp(line->commands[0].argv[0], "bg") == 0){
        mandato_bg(line);
    }
}

// Comprobamos que el mandato existe
int comprobar_mandatos(tline *line){
    int i;
    int bandera = 1;
    // Bucle que recorre todos los mandatos de una linea
    for (i = 0; i < line->ncommands; i++){
        // Si un mandato no se pone un filename se lanza un error
        if (line->commands[i].filename == NULL){
            fprintf(stderr,"%s: No se encuentra el mandato\n",line->commands[i].argv[0]);
            bandera = 0;
        }
    }
    return bandera;
}

// Función común configuración de redirecciones
void configurar_redirecciones(tline *line, int indice) {
    // Descriptor devuelto
    int descriptor;

    // La entrada se redirige unicamente en el primer comando
    if (indice == 0 && line->redirect_input != NULL) {
        // Configuramos la redirección de la entrada
        descriptor = open(line->redirect_input, O_RDONLY);
        // Si open falla, mostramos error
        if (descriptor == -1) {
            fprintf(stderr, "%s: Error. %s\n", line->redirect_input, strerror(errno));
            _exit(EXIT_FAILURE);
        }
        // Redirigimos la entrada
        if (dup2(descriptor, STDIN_FILENO) == -1) {
            fprintf(stderr, "%s: Error. %s\n", line->redirect_input, strerror(errno));
            _exit(EXIT_FAILURE);
        }
        // Si el descriptor devuelto es diferente del predeterminado, cerramos el descriptor
        if (descriptor != STDIN_FILENO) {
            // Cerramos el descriptor original
            if (close(descriptor) == -1) {
                fprintf(stderr, "%s: Error. %s\n", line->redirect_input, strerror(errno));
                _exit(EXIT_FAILURE);
            }
        }
    }

    // La salida se redirige unicamente en el último comando
    if (indice == line->ncommands - 1 && line->redirect_output != NULL) {
        // Abrimos o creamos el archivo donde se guardará la salida estándar
        descriptor = open(line->redirect_output, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        // Si open falla, mostramos error
        if (descriptor == -1) {
            fprintf(stderr, "%s: Error. %s\n", line->redirect_output, strerror(errno));
            _exit(EXIT_FAILURE);
        }
        // Redirigimos stdout (descriptor 1) al archivo
        if (dup2(descriptor, STDOUT_FILENO) == -1) {
            fprintf(stderr, "%s: Error. %s\n", line->redirect_output, strerror(errno));
            _exit(EXIT_FAILURE);
        }
        // Si el descriptor devuelto es diferente de stdout, cerramos el descriptor adicional
        if (descriptor != STDOUT_FILENO) {
            // El archivo seguirá conectado a stdout
            if (close(descriptor) == -1) {
                fprintf(stderr, "%s: Error. %s\n", line->redirect_output, strerror(errno));
                _exit(EXIT_FAILURE);
            }
        }
    }

    // Los errores se redirigen unicamente en el último comando
    if (indice == line->ncommands - 1 && line->redirect_error != NULL) {
        // Abrimos o creamos el archivo donde se guardarán los errores
        descriptor = open(line->redirect_error, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        // Si open falla, mostramos error
        if (descriptor == -1) {
            fprintf(stderr, "%s: Error. %s\n", line->redirect_error, strerror(errno));
            _exit(EXIT_FAILURE);
        }
        // Redirigimos stderr (descriptor 2) al archivo
        if (dup2(descriptor, STDERR_FILENO) == -1) {
            fprintf(stderr, "%s: Error. %s\n", line->redirect_error, strerror(errno));
            _exit(EXIT_FAILURE);
        }
        // Si el descriptor devuelto es diferente de stderr, cerramos el descriptor adicional
        if (descriptor != STDERR_FILENO) {
            // El archivo seguirá conectado a stderr
            if (close(descriptor) == -1) {
                fprintf(stderr, "%s: Error. %s\n", line->redirect_error, strerror(errno));
                _exit(EXIT_FAILURE);
            }
        }
    }
}

// Configurar señales
void configurar_senales_hijo(int background){
    // Si estan en background
    if (background == 1){
        if ((signal(SIGINT, SIG_IGN) == SIG_ERR) || (signal(SIGTSTP, SIG_IGN) == SIG_ERR)){
            perror("Error al configurar las señales del hijo");
            _exit(EXIT_FAILURE);
        }
    }
    // Si estan en primer plano
    else {
        if ((signal(SIGINT, SIG_DFL) == SIG_ERR) || (signal(SIGTSTP, SIG_DFL) == SIG_ERR)){
            perror("Error al configurar las señales del hijo");
            _exit(EXIT_FAILURE);
        }
    }
}

void ejecutar_externo(tline *line, const char *linea) {
    // Número de comandos
    int n = line->ncommands;
    // Identificadores de los procesos hijo
    pid_t *pids;
    // Puntero a un array de dos enteros por cada tubería (lectura y escritura)
    int (*fd)[2];
    // Estado de finalización de los procesos hijo
    int status;
    // Resultado de la llamada a waitpid()
    pid_t resultado;
    //Varibles para bucles
    int i;
    int j;
    // Bandera para saber si un mandato es parado
    int parado = 0;
    // Bandera para saber si algún proceso ha termiando mediante SIGINT
    int interrumpido = 0;
    // Numero del job
    int num_job;
    // Identificador del grupo de procesos
    pid_t pgid = 0;
    // Identificador del grupo de procesos de la MIniShell
    pid_t pgid_shell = getpgrp();
    // Tubería utilizada para sincronizar el padre con los hijos
    int sincronizacion[2];
    // Variable utilizada durante la espera de los hijos
    char permiso;
    // Resultado de la lectura de la tubería de sincronización
    ssize_t lectura;

    // Reservamos memoria para los identificadores de los procesos hijo
    pids = malloc(n * sizeof(pid_t));
    // Comprobamos que se ha reservado correctamente la memoria
    if (pids == NULL) {
        perror("Error al reservar memoria para los pids");
        // Volvemos al bucle principal de la MiniShell
        return;
    }

    // Reservamos memoria para los descriptores de las tuberías (1 espacio si solo 1 mandato o n-1 si hay más de 1 mandato)
    fd = malloc((n > 1 ? n-1 : 1) * sizeof(*fd));
    // Comprobamos que se ha reservado correctamente la memoria
    if (fd == NULL) {
        perror("Error al reservar memoria para las tuberías");
        free(pids);
        // Volvemos al bucle principal de la MiniShell
        return;
    }

    // Creamos las n-1 tuberias
    for (i = 0; i < n-1; i++) {
        // Pipe() crea directamente las 2, no hace falta indicarlas por separado
        if (pipe(fd[i]) == -1) {
            perror("Error al crear una tubería");
            // Si se ha producido un error, cerramos ambos descriptores de todas las tuberías creadas hasta el momento
            for (j = 0; j < i; j++) {
                if (close(fd[j][0]) == -1) {
                    perror("Error al cerrar el descriptor del extremo de lectura de la tubería");
                }
                if (close(fd[j][1]) == -1) {
                    perror("Error al cerrar el descriptor del extremo de escritura de la tubería");
                }
            }
            free(pids);
            free(fd);
            return;
        }
    }

    // Creamos una tuberia para evitar que los hijos comiencen antes de que el padre termine de configurar el grupo
    if (pipe(sincronizacion) == -1) {
        perror("Error al crear la tubería de sincronización");
        for (j = 0; j < n-1; j++) {
            close(fd[j][0]);
            close(fd[j][1]);
        }
        free(pids);
        free(fd);
        return;
    }


    // Creamos los n procesos hijos
    for (i = 0; i < n; i++) {
        pids[i] = fork();

        // Caso 1 -> Error al crear los forks
        if (pids[i] == -1) {
            perror("Error al crear el proceso hijo");
            // Cerramos ambos descriptores de todas las tuberías creadas
            for (j = 0; j < n-1; j++) {
                if (close(fd[j][0]) == -1) {
                    perror("Error al cerrar el descriptor del extremo de lectura de la tubería");
                }
                if (close(fd[j][1]) == -1) {
                    perror("Error al cerrar el descriptor del extremo de escritura de la tubería");
                }
            }
            // Matamos todos los procesos creados hasta el momento
            for (j = 0; j < i; j++) {
                // Matamos cada proceso hijo creado (no nos salimos sin recorrerlos todos)
                if (kill(pids[j], SIGKILL) == -1) {
                    perror("Error al matar el proceso hijo");
                }
            }
            // Cerramos los descriptores de la tubería de sincronización
            // Una vez enviada la señal SIGKILL a todos los procesos creados
            close(sincronizacion[0]);
            close(sincronizacion[1]);
            // Esperamos a que todos los procesos hijo terminen y recogemos sus estados
            for (j = 0; j < i; j++) {
                // Mientras que el motivo sea una llamada al sistema interrumpida volver a intentarlo
                do {
                    resultado = waitpid(pids[j], &status, 0);
                } while (resultado == -1 && errno == EINTR);
                // Mostramos el error y nos salimos del proceso
                if (resultado == -1) {
                    perror("Error al esperar la finalización del proceso hijo");
                }
            }
            free(pids);
            free(fd);
            return;

        // Caso 2 -> Proceso hijo
        } else if (pids[i] == 0) {
            // Agrupamos los procesos hijo de un mismo trabajo para poder gestionar las señales de forma independiente para
            // cada trabajo. El primer hijo crea el grupo y los siguientes se incluyen en él.
            if (i == 0) {
                if (setpgid(0,0) == -1) {
                    perror("Error al crear el grupo de procesos");
                    _exit(EXIT_FAILURE);
                }
            } else {
                if (setpgid(0,pgid) == -1) {
                    perror("Error al añadir al grupo de procesos");
                    _exit(EXIT_FAILURE);
                }
            }

            configurar_senales_hijo(line->background);

            // Restablecemos el comportamiento de las señales relacionadas con el acceso a la terminal en los procesos hijos
            if (signal(SIGTTOU, SIG_DFL) == SIG_ERR) {
                perror("Error al configurar SIGTTOU en el hijo");
                _exit(EXIT_FAILURE);
            }
            if (signal(SIGTTIN, SIG_DFL) == SIG_ERR) {
                perror("Error al configurar SIGTTIN en el hijo");
                _exit(EXIT_FAILURE);
            }

            // Cerramos el extremo de escritura de la tubería de sincronización
            close(sincronizacion[1]);
            // Esperamos hasta que el padre cierre su extremo de escritura
            do {
                lectura = read(sincronizacion[0], &permiso, 1);
            } while (lectura == -1 && errno == EINTR);
            if (lectura == -1) {
                perror("Error durante la sincronización del proceso hijo");
                _exit(EXIT_FAILURE);
            }
            // Cerramos el extremo de lectura una vez finalizada la espera
            close(sincronizacion[0]);

            // Si no es el último hijo
            if (i != n-1) {
                // Redirigimos la escritura estandar al extremo de escritura de la tubería actual
                if (dup2(fd[i][1], STDOUT_FILENO) == -1) {
                    perror("Error al redirigir la escritura estandar a la tubería");
                    _exit(EXIT_FAILURE);
                }
            }
            // Si no es el primer hijo
            if (i != 0) {
                // Redirigimos la lectura estandar al extremo de lectura de la tubería anterior
                if (dup2(fd[i-1][0], STDIN_FILENO) == -1) {
                    perror("Error al redirigir la lectura estandar a la tubería");
                    _exit(EXIT_FAILURE);
                }
            }

            // Cerramos todos los descriptores
            for (j = 0; j < n-1; j++) {
                if (close(fd[j][0]) == -1) {
                    perror("Error al cerrar el descriptor del extremo de lectura de la tubería");
                    _exit(EXIT_FAILURE);
                }
                if (close(fd[j][1]) == -1) {
                    perror("Error al cerrar el descriptor del extremo de escritura de la tubería");
                    _exit(EXIT_FAILURE);
                }
            }

            // Liberamos la memoria reservada que ya no necesita el proceso hijo
            free(pids);
            free(fd);

            //Configuramos las redirecciones necesarias (primer y último hijo)
            configurar_redirecciones(line, i);

            // Ejecutamos el comando correspondiente al hijo
            execvp(line->commands[i].filename, line->commands[i].argv);
            // Si execvp falla, mostramos el comando y la causa del error
            fprintf(stderr, "Error al ejecutar el mandato '%s': %s\n", line->commands[i].argv[0], strerror(errno));
            _exit(EXIT_FAILURE);
        }

        // Utilizamos el PID del primer hijo como identificador del grupo
        if (i == 0) {
            pgid = pids[i];
        }
        // Asignamos también el grupo desde el padre para evitar problemas dependiendo del orden de ejecución del padre y del hijo
        if (setpgid(pids[i], pgid) == -1 && errno != EACCES){
            perror("Error al asignar el grupo de procesos desde el padre");
        }
    }

    // Cerramos todos los descriptores del proceso padre
    for (i = 0; i < n-1; i++) {
        if (close(fd[i][0]) == -1) {
            perror("Error al cerrar el descriptor del extremo de lectura de la tubería");
        }
        if (close(fd[i][1]) == -1) {
            perror("Error al cerrar el descriptor del extremo de escritura de la tubería");
        }
    }

    // Liberamos el espacio reservado para las tuberías porque no lo necesitamos de nuevo
    free(fd);
    // Cerramos el extremo de lectura de la tuberia de sincronizacion ya que el padre no necesita leer de esta
    close(sincronizacion[0]);

    // Si es background guardamos el job y no esperamos
    if(line->background == 1){
        num_job = anadir_job(pids, n, EN_EJECUCION, linea);
        if (num_job == -1) {
            fprintf(stderr, "Error al añadir el trabajo en background\n");
            // Terminamos los procesos hijo antes de cerrar la tubería de sincronización
            for (j = 0; j < n; j++) {
                if (kill(pids[j], SIGKILL) == -1) {
                    perror("Error al matar el proceso hijo");
                }
            }
            if (close(sincronizacion[1]) == -1) {
                perror("Error al cerrar la tubería de sincronización");
            }
            // Recogemos todos los procesos hijo
            for (j = 0; j < n; j++) {
                do {
                    resultado = waitpid(pids[j], &status, 0);
                } while (resultado == -1 && errno == EINTR);
                if (resultado == -1 && errno != ECHILD) {
                    perror("Error al recoger el proceso hijo");
                }
            }
            free(pids);
            return;
        }
        printf("[%d]\n", (int) pids[n - 1]);
        // Permitimos que los procesos en backgrpund comiencen a ejecutarse
        close(sincronizacion[1]);
        // Añadir job ya hace una copia de los pids
        free(pids);
        return;
    }

    // Cedemos el control de la terminal al grupo de procesos en foreground comprobanod que la entrada estandar corresponde a una termianl con isatty
    if (isatty(STDIN_FILENO)) {
        if (tcsetpgrp(STDIN_FILENO, pgid) == -1) {
            perror("Error al ceder el control de la terminal");
        }
    }

    // Permitimos que los procesos en foreground comiencen a ejecutarse cuando ya hemos cedido el control de la terminal
    close(sincronizacion[1]);

    // Esperamos a todos los procesos hijo
    for (i = 0; i < n; i++) {
        // Mientras que el motivo sea una llamada al sistema interrumpida volver a intentarlo
        do {
            resultado = waitpid(pids[i], &status, WUNTRACED);
        } while (resultado == -1 && errno == EINTR);
        if (resultado == -1) {
            // Si el proceso ya no es hijo de la MiniShell
            if (errno == ECHILD) {
                pids[i] = 0;
                continue;
            }

            perror("Error al esperar al proceso hijo");

            // Terminamos los procesos hijo pendientes
            for (j = 0; j < n; j++) {
                if (pids[j] != 0) {
                    if (kill(pids[j], SIGKILL) == -1) {
                        perror("Error al matar el proceso hijo");
                    }
                }
            }

            // Recogemos los procesos hijo pendientes
            for (j = 0; j < n; j++) {
                if (pids[j] != 0) {
                    do {
                        resultado = waitpid(pids[j], &status, 0);
                    } while (resultado == -1 && errno == EINTR);

                    if (resultado == -1 && errno != ECHILD) {
                        perror("Error al recoger el proceso hijo");
                    }
                }
            }

            // Recuperamos el control de la terminal
            if (isatty(STDIN_FILENO)) {
                if (tcsetpgrp(STDIN_FILENO, pgid_shell) == -1) {
                    perror("Error al recuperar el control de la terminal");
                }
            }

            free(pids);
            return;
        }
        // Si el proceso se ha detenido conservamos su PID
        if (WIFSTOPPED(status)) {
            parado = 1;
        }
        // Si el proceso ha terminado, dejamos de guardar su PID
        else if (WIFEXITED(status) || WIFSIGNALED(status)) {
            pids[i] = 0;
            // indicamos si el proceso ha sido interrumpido mediante Ctrl+C
            if (WIFSIGNALED(status) && WTERMSIG(status) == SIGINT) {
                interrumpido = 1;
            }
        }

    }

    // Devolvemos el control de la terminal a la MiniShell cuando el trabajo ha finalizado o se ha detenido
    if (isatty(STDIN_FILENO)) {
        if (tcsetpgrp(STDIN_FILENO, pgid_shell) == -1) {
            perror("Error al recuperar el control de la termianl");
        }
    }

    // Mostramos un único salto de linea por trabjo interrumpido o detenido
    if (interrumpido == 1 || parado == 1) {
        printf("\n");
    }

    if (parado == 1){
        num_job = anadir_job(pids, n, PARADO, linea);
        if (num_job == -1) {
            fprintf(stderr, "Error al añadir el trabajo detenido\n");
            // Terminamos los procesos hijo pendientes
            for (j = 0; j < n; j++) {
                if (pids[j] != 0) {
                    if (kill(pids[j], SIGKILL) == -1) {
                        perror("Error al matar el proceso hijo");
                    }
                }
            }
            // Recogemos los procesos hijo pendientes
            for (j = 0; j < n; j++) {
                if (pids[j] != 0) {
                    do {
                        resultado = waitpid(pids[j], &status, 0);
                    } while (resultado == -1 && errno == EINTR);
                    if (resultado == -1 && errno != ECHILD) {
                        perror("Error al recoger el proceso hijo");
                    }
                }
            }
        } else {
            printf("[%d]+ Stopped\t%s\n", num_job, linea);
        }
    }

    free(pids);
}


// Bucle principal del programa que va a controlar las señales que llegar y va a tener el bucle infinito de la terminal
int main(void) {
    // Buffer de la linea con los comandos que vamos a recibir
    char buffer[LINE_SIZE];
    // Puntero a tline
    tline *line;
    // Copia de la línea para la lista de jobs
    char linea[LINE_SIZE];

    // Instalamos el manejador de SIGINT
    if(signal(SIGINT, manejador_senales) == SIG_ERR){
        perror("Error al instalar el manejador de SIGINT");
        return 1;
    }
    // Instalamos el manejador de SIGTSTP
    if(signal(SIGTSTP, manejador_senales) == SIG_ERR){
        perror("Error al instalar el manejador de SIGTSTP");
        return 1;
    }
    // Evitamos que la MiniShell se detenga al recuperar el control de la terminal después de ejecutar un mandato
    if (signal(SIGTTOU, SIG_IGN) == SIG_ERR) {
        perror("Error al configurar SIGTTOU");
        return EXIT_FAILURE;
    }

    // Bucle infinito que va a recibir los comandos
    while (1) {
        // Comprobamos los jobs
        comprobar_jobs();
        // Print con el inicio de la línea
        printf("msh> ");
        // Vaciamos el buffer
        fflush(stdout);
        // Leemos hacia el buffer desde la entrada
        if (fgets(buffer, LINE_SIZE, stdin) == NULL){
            break;
        }
        // Copia de lo que tenemos en el buffer al array linea
        strcpy(linea, buffer);
        // Quitamos el salto de linea
        linea[strcspn(linea, "\n")] = '\0';
        // Tokenizamos lo que tiene el buffer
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
                // Si el mandato esta en foreground(primer plano)
                if (line->background != 1){
                    mandato_foreground = 1;
                }
                // Ejecutamos el comando
                ejecutar_externo(line, linea);
                // Volvemos a poner el comando en el segundo plano
                mandato_foreground = 0;
            }
        }
    }
    printf("\n");
    liberar_recursos();
    return 0;
}