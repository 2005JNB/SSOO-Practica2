
# SSOO - Práctica 2: MiniShell

**Asignatura:** Sistemas Operativos  
**Universidad:** Universidad Rey Juan Carlos  
**Curso académico:** 2026-2027

## 1. Descripción

Implementación de una MiniShell en lenguaje C, capaz de interpretar y ejecutar comandos mediante la creación y gestión de procesos en sistemas UNIX/Linux.

La práctica aborda:
- Ejecución de comandos con argumentos.
- Redirecciones de entrada, salida y error.
- Tuberías entre múltiples comandos.
- Ejecución en foreground y background.
- Gestión de trabajos y señales.
- Comandos internos de la MiniShell.

## 2. Integrantes y reparto de tareas

El trabajo se distribuye entre dos integrantes, con una responsabilidad equivalente a 5 puntos de la práctica para cada uno.

### Jorge - Ejecución de comandos (5 puntos)

- [x] Ejecución de comandos con argumentos (0,5 puntos).
- [x] Redirecciones de entrada y salida (1 punto).
  - [x] Redirección de salida `>`: creación y sobrescritura verificadas.
  - [x] Redirección de entrada `<`: lectura, combinación con `>` y error de archivo inexistente verificadas.
- [x] Tuberías entre dos comandos (1 punto).
- [x] Tuberías entre múltiples comandos (2,5 puntos).
- [x] Gestión de la redirección de errores (`>&`), comprobada también en el último mandato de una tubería.
- [x] Creación de procesos con `fork()` y ejecución con la familia `exec()`.
- [x] Gestión de descriptores de archivo en ejecución normal (sin bloqueos en las pruebas).
- [x] Espera de todos los procesos en foreground (incluido el último hijo; pendiente de integrar señales).

### Alonso - Gestión de trabajos y comandos internos (5 puntos)

- [ ] Comando interno `cd` (0,5 puntos).
- [ ] Ejecución en background y comandos `jobs` y `bg` (2,5 puntos).
- [ ] Gestión de señales SIGINT y SIGTSTP (1 punto).
- [ ] Comando interno `exit` (0,5 puntos).
- [ ] Comando interno `umask` (0,5 puntos).
- [ ] Seguimiento de trabajos activos y detenidos.
- [ ] Reanudación y actualización del estado de los trabajos.

## 3. Organización de myshell.c

Toda la implementación se realizará en un único archivo `myshell.c`, conforme al enunciado.

Se organizará mediante funciones independientes, agrupadas por responsabilidad:

### Bloque de ejecución - Jorge

- [x] Ejecución de comandos mediante `ejecutar_externo()` (función unificada).
- [x] Gestión de redirecciones mediante `configurar_redirecciones()`.
- [x] Creación y conexión de tuberías.
- [x] Creación y espera de procesos.

### Bloque de gestión - Alonso

- [ ] Comandos internos.
- [ ] Gestión de trabajos.
- [ ] Background.
- [ ] Tratamiento de señales.

### Bloque compartido

- [x] Función `main()` (estructura básica y ejecución externa; pendiente de integración completa).
- [x] Lectura y análisis de líneas mediante `fgets()` y `tokenize()`.
- [ ] Coordinación entre ejecución y gestión de trabajos.
- [ ] Tratamiento general de errores.

Los nombres, parámetros y estructuras definitivos de las funciones se acordarán antes de implementarlas.

## 4. Estrategia de desarrollo

### Fase 1 - Preparación y diseño

**Responsabilidad compartida**

- [x] Preparar el repositorio.
- [x] Comprobar la compatibilidad del parser (validado en Docker Ubuntu x86-64 con `gcc -no-pie`).
- [x] Estudiar `parser.h` y `test.c`.
- [x] Definir las funciones principales del bloque de ejecución; pendiente de cerrar las del bloque de gestión.
- [ ] Acordar las interfaces entre los bloques.
- [x] Establecer los criterios básicos de pruebas (ejecución, redirecciones, tuberías y errores).

### Fase 2 - Desarrollo inicial

**Jorge**
- [x] Ejecución de un comando.
- [x] Ejecución con argumentos.
- [x] Redirecciones de entrada, salida y error (pruebas individuales y combinadas superadas).
- [x] Tuberías entre dos comandos.
- [x] Tuberías entre múltiples comandos.
- [x] Refactorización y eliminación de funciones duplicadas.
- [x] Limpieza ante fallos parciales de `pipe()` y `fork()` implementada y revisada.
- [x] Reintento de `waitpid()` ante `EINTR` implementado y revisado.
- [x] Pruebas de regresión en Docker Ubuntu x86-64, compilación con `-Wall -Wextra -no-pie` sin advertencias observadas.
- [x] Prueba de fallo de `pipe()` con `ulimit -n 8`: mensaje de error y finalización de la minishell.
- [ ] Validación experimental de fallos de `fork()` e interrupciones `EINTR`.
- [x] Subir la versión local de `myshell.c` (commit `9703356`) y abrir el [PR #2](https://github.com/2005JNB/SSOO-Practica2/pull/2).
- [x] Solicitar revisión del PR a Alonso (`alonsoo-cmd`).
- [ ] Obtener la aprobación de Alonso e integrar el PR en `main`.

Pruebas superadas el 14/12/2026: ejecución individual y con argumentos, tuberías de dos a cuatro comandos, transmisión de un millón de líneas, `yes | head -n 5 | wc -l` sin bloqueo, espera del último hijo durante tres segundos, redirecciones combinadas, mandato inexistente y errores de apertura de archivos. Pendiente de integración con el bloque de Alonso.

**Alonso**
- [ ] Implementación de `cd`.
- [ ] Implementación de `exit`.
- [ ] Implementación de `umask`.
- [ ] Diseño de las estructuras para almacenar trabajos.
- [ ] Preparación de la gestión de señales.

### Fase 3 - Integración progresiva

**Responsabilidad compartida**

No se desarrollarán todas las funcionalidades de forma aislada para juntarlas únicamente al final.

Se realizarán integraciones pequeñas, frecuentes y verificables:

- [ ] Integrar la ejecución básica de comandos.
- [ ] Integrar los comandos internos.
- [ ] Integrar redirecciones y tuberías.
- [ ] Incorporar la ejecución en background.
- [ ] Integrar `jobs` y `bg`.
- [ ] Integrar completamente las señales.
- [ ] Realizar pruebas de todas las funcionalidades combinadas.

Cada integración deberá compilar y superar las pruebas disponibles antes de continuar.
