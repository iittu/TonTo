# PICKRAY-F4HWN-APP
Un juego para la version V7.0.0 del filmware F4HWN de Armel

## Requisitos

Pickray se ejecuta como una aplicación externa (Overlay App) y utiliza la pantalla y el teclado de la radio para jugar.

**La app fue creada y testeada para la radio quansheng UV K5 (8) con el filmware F4HWN V7.0.0, no garantizo que funcione en otros modelos de quansheng**

## Como instalar?
Hay dos maneras:
1) Archivo precompilado:

1. Descarga el archivo "PICKRAY.zip" que contiene "PICKRAY.app" y extráelo.
2. Ingresa a la herramienta web de instalación: [UVStudio Apps](https://armel.github.io/uvstudio/#apps).
3. Conecta tu radio al PC con el cable de programación. **La radio debe estar encendida en su modo normal.**
4. En la página, ve a **"App file (.app) / Choose file"** y busca y selecciona tu archivo "PICKRAY.app".
5. Elige el *slot* de memoria donde deseas instalar la app.
6. Presiona el botón **Install**.

2) Compilación desde el código fuente:

Si deseas modificar el código o compilar la aplicación por tu cuenta, necesitarás instalar las herramientas de compilación para ARM (`arm-none-eabi-gcc`). 

1. Preparar el entorno según tu Sistema Operativo:

**Linux (Debian / Ubuntu / Zorin OS / Mint):**
```Bash
sudo apt update
sudo apt install gcc-arm-none-eabi binutils-arm-none-eabi
```
**Linux (Arch / Manjaro):**

```Bash
sudo pacman -S arm-none-eabi-gcc arm-none-eabi-binutils
```

**Linux (Fedora):**

```Bash
sudo dnf install arm-none-eabi-gcc-cs arm-none-eabi-binutils
```
**macOS:**
Requiere Homebrew.

```Bash
brew install arm-none-eabi-gcc
```
**Windows:**

Dado que la compilación utiliza un script de bash (build.sh), la forma más sencilla en Windows es usar WSL (Windows Subsystem for Linux) instalando Ubuntu y luego ejecutando los comandos de Debian/Ubuntu mencionados arriba.

2. Compilar la aplicación
Una vez instaladas las dependencias [https://github.com/armel/uv-k1-k5v3-firmware-custom/archive/refs/tags/v6.0.0.zip](https://github.com/armel/uv-k1-k5v3-firmware-custom/archive/refs/tags/v6.0.0.zip), sigue estos pasos en tu terminal:

Descarga el código fuente desde releases y renombra la carpeta a "pickray".

Mueve la carpeta a la ruta de las apps del firmware base:
.../uv-k1-k5v3-firmware-custom-6.0.0/App/apps/pickray

Abre una terminal en esa carpeta y dale permisos de ejecución al script:

```Bash
chmod +x build.sh
```
Ejecuta el script de compilación:

```Bash
./build.sh
```
Si todo sale bien, se generará el archivo PICKRAY.app. Ahora puedes instalarlo siguiendo los pasos del Método 1.

## Manual y características de PICKRAY

Pickray es un juego de estrategia en el que debes reorganizar números entre columnas y utilizar un rayo para eliminar grupos de números iguales. 

El objetivo es conseguir la mayor puntuación posible antes de quedarte sin movimientos.

### Características principales

- **Mapas aleatorios:** cada partida genera un tablero nuevo (hecho con una funcion tipo rand() que genera numeros pseudoaleatorios usando datos de la radio).
- **Tamaños seleccionables:** puedes elegir mapas de 3x3, 4x4, 5x5 o 6x6.
- **Números del 1 al 3:** las columnas contienen números y espacios vacíos.
- **Caja:** permite extraer un número de una columna y colocarlo en otra.
- **Rayo:** elimina la secuencia inferior de números iguales de la columna seleccionada.
- **Puntuación:** aumenta al desplazarte y se multiplica según los números eliminados por el rayo.
- **Bonificación:** eliminar más de tres cuartos de una columna activa una bonificación de puntuación.
- **Récords persistentes:** guarda las cuatro mejores puntuaciones en la configuración de la aplicación.
- **Tutorial automático:** incluye 32 pantallas que muestran las mecánicas del juego.

### Menús

En el menú principal utiliza **UP/DOWN** para moverte entre las opciones y **MENU** para confirmar.

- **INICIAR:** comienza una partida y permite seleccionar el tamaño del mapa (3 a 6).
- **TUTORIAL:** abre el apartado con los controles, las instrucciones de juego y las puntuaciones. La opción de puntuaciones aparece cuando ya existe una puntuación registrada.

La primera vez que inicies una partida, la aplicación puede preguntarte si deseas ver el tutorial. 

Antes de comenzar también muestra una pantalla con los controles.

### Controles durante la partida

| Tecla | Función |
|---|---|
| `4` | Mover el indicador una columna a la izquierda. |
| `6` | Mover el indicador una columna a la derecha. |
| `5` | Extraer el número inferior de la columna seleccionada y guardarlo en la caja. |
| `2` | Insertar en la columna seleccionada el número que está en la caja. |
| `*` | Disparar el rayo sobre la secuencia inferior de números iguales de la columna seleccionada. |
| `EXIT` | Salir de la aplicación. |

### Reglas del juego

1. Al comenzar una partida, selecciona un tamaño de mapa entre 3 y 6.
2. El tablero contiene números del 1 al 3. Los espacios vacíos se representan como `0` internamente.
3. Cada columna se llena desde arriba hacia abajo.
4. Usa `4` y `6` para mover el indicador entre las columnas. Cada desplazamiento consume un movimiento.
5. Usa `5` para extraer el número inferior de la columna seleccionada. La caja debe estar vacía.
6. Usa `2` para colocar el número de la caja encima de los números que ya contiene la columna seleccionada. La caja debe tener un número y la columna debe tener espacio.
7. Usa `*` para disparar el rayo. El rayo elimina, desde la parte inferior de la columna, los números consecutivos que tengan el mismo valor. Debes tener al menos 5 movimientos disponibles y la caja debe estar vacía.
8. El rayo tarda un pequeño intervalo en eliminar cada número. Su coste neto es de 10 movimientos menos uno por cada número eliminado.
9. Si el rayo elimina más de tres cuartos de la altura de la columna, recibes una bonificación que duplica la puntuación obtenida en esa operación.
10. La partida termina cuando se agotan los movimientos. La puntuación final se compara con los cuatro mejores récords guardados.

### Tutorial y puntuaciones

Desde **TUTORIAL** puedes acceder a:

- **CONTROLES:** muestra un resumen de las teclas utilizadas.
- **COMO JUGAR:** reproduce el tutorial automático de 32 pantallas. Puedes salir con `1`.
- **PUNTUACIONES:** muestra los cuatro mejores resultados registrados. Esta opción aparece cuando existe al menos un récord.

En los menús y pantallas de ayuda, utiliza `1` para regresar cuando esté indicado, **UP/DOWN** para moverte por las opciones, **MENU** para confirmar y **EXIT** para salir de la aplicación.

## Licencia

Este proyecto se distribuye bajo la licencia **BSD 2-Clause**. Consulta el archivo [LICENSE](LICENSE) para ver sus términos completos.

## About

Pickray es una adaptación de un juego de consola a una aplicación externa para el firmware F4HWN de Armel.

### Topics

`f4hwn` `quansheng-uv-k5` `overlay-app`
