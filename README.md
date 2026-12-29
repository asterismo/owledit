<p align="center"><img src="data/icons/hicolor/128x128/apps/owledit-logo.png" alt="OwlEdit" width="128"></p>

# OwlEdit

*El búho no pierde ni una letra.* — *Simple GTK2 text editor in C,
Geany-style: tabs on top or in a sidebar, multi-column editing, search and
replace, syntax highlighting, crash recovery.*

Editor de texto simple, escrito en C con GTK+ 2, al estilo de Geany pero
sin las herramientas de programación: nada de compilar ni ejecutar, solo
escribir. Los documentos van en pestañas, arriba o en una lista al costado,
y se puede escribir en varias columnas a la vez.

<p align="center"><img src="data/screenshots/owledit.png" alt="OwlEdit con tres documentos en pestañas" width="640"></p>

## La familia

Ocho programas chicos y rápidos en C con GTK+ 2, con el mismo aspecto, el
mismo instalador y las mismas traducciones. Andan bien en máquinas viejas y
en Slackware 15.0 de 32 bits. Los logos son del mismo juego, en estilo
GNUstep / WindowMaker: cada animal, de perfil, con su objeto. En la barra
de tareas y en el dock, el ícono muestra lo que hace cada programa, con su
forma y su color para reconocerlo de un vistazo, y el animalito chico. La barra de herramientas
(RhinoChat no tiene, como Pidgin) se ve igual en todos: normal, con los íconos y el nombre abajo, o compacta,
solo con íconos chicos (*Ver → Barra de herramientas compacta*, *Ctrl+Alt+H*).

| Logo | Ícono | Programa | Para qué |
|---|---|---|---|
| <img src="https://raw.githubusercontent.com/asterismo/lynxview/main/data/icons/hicolor/48x48/apps/lynxview-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/lynxview/main/data/icons/hicolor/32x32/apps/lynxview.png" width="32" alt=""> | [**LynxView**](https://github.com/asterismo/lynxview) | visor de imágenes al estilo IrfanView |
| <img src="https://raw.githubusercontent.com/asterismo/rhinochat/main/data/icons/rhinochat-logo-48.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/rhinochat/main/data/icons/rhinochat-32.png" width="32" alt=""> | [**RhinoChat**](https://github.com/asterismo/rhinochat) | mensajería XMPP (Jabber) al estilo Pidgin |
| <img src="https://raw.githubusercontent.com/asterismo/pelicanmail/main/data/icons/hicolor/48x48/apps/pelicanmail-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/pelicanmail/main/data/icons/hicolor/32x32/apps/pelicanmail.png" width="32" alt=""> | [**PelicanMail**](https://github.com/asterismo/pelicanmail) | correo al estilo Sylpheed, con OpenPGP |
| <img src="https://raw.githubusercontent.com/asterismo/otternews/main/data/icons/hicolor/48x48/apps/otternews-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/otternews/main/data/icons/hicolor/32x32/apps/otternews.png" width="32" alt=""> | [**OtterNews**](https://github.com/asterismo/otternews) | grupos de noticias (Usenet/NNTP) leídos como un foro |
| <img src="https://raw.githubusercontent.com/asterismo/crowfiler/main/data/icons/hicolor/48x48/apps/crowfiler-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/crowfiler/main/data/icons/hicolor/32x32/apps/crowfiler.png" width="32" alt=""> | [**CrowFiler**](https://github.com/asterismo/crowfiler) | archivos, a medio camino entre ROX-Filer y PCManFM |
| <img src="https://raw.githubusercontent.com/asterismo/owledit/main/data/icons/hicolor/48x48/apps/owledit-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/owledit/main/data/icons/hicolor/32x32/apps/owledit.png" width="32" alt=""> | [**OwlEdit**](https://github.com/asterismo/owledit) | editor de texto al estilo Geany, con edición en varias columnas |
| <img src="https://raw.githubusercontent.com/asterismo/dogreader/main/data/icons/hicolor/48x48/apps/dogreader-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/dogreader/main/data/icons/hicolor/32x32/apps/dogreader.png" width="32" alt=""> | [**DogReader**](https://github.com/asterismo/dogreader) | lector de PDF liviano, para leer y corregir con comentarios |
| <img src="https://raw.githubusercontent.com/asterismo/batradio/main/data/icons/hicolor/48x48/apps/batradio-logo.png" width="32" alt=""> | <img src="https://raw.githubusercontent.com/asterismo/batradio/main/data/icons/hicolor/32x32/apps/batradio.png" width="32" alt=""> | [**BatRadio**](https://github.com/asterismo/batradio) | radio por internet, al estilo Goodvibes |

Todos se compilan con `make`, se instalan con `make install` y traen
SlackBuild; los que ya tienen `./install.sh` y `./uninstall.sh` los usan
igual.

## Estado

**Versión 0.5.1: etapa 5 de 6.** Ya sirve para editar texto y código: abrir,
guardar, pestañas, colores según el lenguaje, varias columnas, buscar y
reemplazar, marcadores, deshacer sin límite, copias de seguridad, terminal
abajo, preferencias y archivos recientes. Falta el pulido para la 1.0 (ver
*Plan*).

## Qué hace (versión 0.5.1)

- **Una sola ventana**: si OwlEdit ya está abierto, los archivos que se abren
  después (desde CrowFiler, el menú o la terminal) entran como pestañas en
  esa ventana, que se pone al frente. Hay una por pantalla; si OwlEdit se
  había colgado, el siguiente arranca normal. `owledit -n` (o
  `--new-window`) abre una ventana aparte.
- **Pestañas**, una por documento, **arriba o en el panel lateral**
  (*Ver → Pestañas en el panel lateral*, *F9*):
  - Arriba, como en Geany: se reordenan arrastrándolas y cada una tiene su
    botón para cerrar.
  - En el panel lateral, una lista vertical a la izquierda con el nombre y
    la carpeta de cada documento, cómoda cuando hay muchos abiertos.
    *Ctrl+F9* lleva el foco a la lista y lo devuelve al texto.
  - El **clic del medio** sobre una pestaña (o sobre la lista) cierra el
    documento.
  - *Ctrl+Tab* / *Ctrl+Mayús+Tab* y *Ctrl+AvPág* / *Ctrl+RePág* para
    cambiar de documento; *Alt+1…9* para ir directo a uno.
  - Los documentos con cambios sin guardar se ven en rojo, con un `*`.
- **Colores según el lenguaje** (al estilo de Geany: comentarios en rojo,
  palabras clave en azul y negrita, textos en naranja, números en verde):
  los 20 lenguajes más usados: C, C++, C#, Java, JavaScript (y TypeScript),
  JSON, Go, Python, PHP, HTML (con JavaScript y PHP adentro), CSS, XML, SQL,
  shell, Markdown, YAML, Rust, LaTeX, Makefile y Fortran (también 77). Los
  demás archivos se abren igual, como texto plano.
  - El tipo se reconoce por la extensión, por el nombre (`Makefile`,
    `.bashrc`, `*.SlackBuild`…) o por la primera línea
    (`#!/bin/sh`, `#!/usr/bin/env python3`, `<?xml`, `<!DOCTYPE html>`).
  - Se cambia en *Documentos → Tipo de archivo*, o con *Ctrl+Mayús+T*,
    que abre la lista al lado del cursor.
  - Un «sin título» que se guarda como `algo.py` pasa a Python solo.
  - El paréntesis, corchete o llave compañero del que está junto al
    cursor se resalta en azul; si no tiene compañero, en rojo.
- **Varias columnas a la vez**, como en Geany:
  - *Ctrl+arrastrar* con el mouse o *Alt+Mayús+flechas* eligen un
    rectángulo. (No es *Alt+arrastrar* porque en XFCE eso mueve la ventana.)
  - Lo que se escribe, se borra o se pega va a **todas las líneas del
    rectángulo**. La barra de estado dice cuántos cursores hay.
  - Si el rectángulo pasa el final de una línea corta, se completa con
    espacios.
  - **Agregar cursores** arriba o abajo, en la misma columna
    (*Ctrl+Mayús+↑* / *Ctrl+Mayús+↓*). *Esc* deja uno solo.
  - **Pegar una línea en todos los cursores**: copiás una línea (con o sin
    su salto de línea), elegís un rectángulo de varias líneas o ponés varios
    cursores, y *Ctrl+V* la pega en cada uno. Lo copiado de un rectángulo se
    pega línea por línea.
- **Buscar y reemplazar**, en una barra abajo (como en Firefox), sin
  ventanas que tapen el texto:
  - *Ctrl+F* abre la barra para buscar; si había algo elegido en el texto,
    eso es lo que busca. Busca mientras escribís; la caja se pone roja si
    no hay nada.
  - *Enter* / *F3* va a la siguiente; *Mayús+Enter* / *Mayús+F3*, a la
    anterior. Al llegar al final sigue desde el principio y lo avisa en la
    barra de estado.
  - **Todas las coincidencias quedan resaltadas** en amarillo, y la barra
    dice cuántas hay y en cuál estás («3 de 8»).
  - Opciones, con *Alt* y la letra subrayada: **mayúsculas y minúsculas**,
    **palabra entera**, **expresión regular** (PCRE, la de GLib) y **en
    todos los documentos** (sigue en la pestaña siguiente).
  - *Ctrl+H* agrega la fila de **reemplazo**: *Enter* reemplaza la
    coincidencia elegida y va a la siguiente; **Reemplazar todo**
    (*Ctrl+Mayús+H* o *Ctrl+Enter*) las cambia todas de una vez, y se
    deshace de una vez.
  - Con expresiones regulares, `\1`, `\2`… en el reemplazo son los grupos
    entre paréntesis (por ejemplo, `(\w+)@(\w+)` → `\2: \1`).
  - **En la selección**: si al apretar *Ctrl+H* hay varias líneas
    elegidas, se reemplaza solo ahí. El rango queda marcado en celeste y no
    se pierde mientras buscás.
  - *Ctrl+Mayús+F* busca (y reemplaza) en todos los documentos abiertos.
  - *Ctrl+F3* busca la palabra donde está el cursor.
  - **Resaltar todo** (*Ctrl+Mayús+A*): marca todas las apariciones de la
    palabra del cursor (o de lo elegido) sin moverse ni abrir la barra.
  - *Esc* cierra la barra o apaga el resaltado.
- **Marcas junto a la barra de desplazamiento**: una franja angosta, a la
  altura de la barra, muestra dónde están las coincidencias (naranja), los
  marcadores (azul) y la línea del cursor. Un clic en la franja lleva a ese
  lugar del archivo. Se apaga con *Ver → Marcas junto a la barra de
  desplazamiento* (*Ctrl+Mayús+O*).
- **Herramientas de edición** (*Editar*), todas con atajo:
  - **Comentar o descomentar** las líneas elegidas (*Ctrl+E*, como en
    Geany), con `//`, `#`, `--`, `%`… según el lenguaje; en HTML, XML,
    CSS y Markdown, con `<!-- -->` o `/* */`.
  - *Editar → Líneas*: **duplicar** (*Ctrl+D*), **borrar** (*Ctrl+K*),
    **subir** y **bajar** (*Alt+↑* / *Alt+↓*) y **unir** (*Ctrl+J*, deja un
    solo espacio entre las partes).
  - **Aumentar y reducir la sangría** (*Ctrl+I* / *Ctrl+Mayús+I*, o *Tab*
    / *Mayús+Tab* con varias líneas elegidas).
  - **MAYÚSCULAS** y **minúsculas** (*Ctrl+Mayús+U* / *Ctrl+U*), de la
    selección o, si no hay, de la palabra donde está el cursor.
- **Sangría**:
  - Al abrir, OwlEdit mira si el archivo usa tabulaciones o espacios, y de
    a cuántos; si no tiene sangrías, usa lo habitual del lenguaje (Python
    y Rust 4 espacios, YAML 2, Makefile tabulaciones).
  - Al apretar *Enter*, la línea nueva arranca con la sangría de la de
    arriba; después de `{` (o de `:` en Python), un nivel más.
  - Se cambia en *Documentos → Sangría* (tabulaciones o espacios, ancho
    2, 3, 4 u 8). La barra de estado la muestra.
- **Deshacer sin límite** (*Ctrl+Z*, *Ctrl+Y* o *Ctrl+Mayús+Z* para
  rehacer). **Guardar no borra el historial**: se puede seguir deshaciendo
  más atrás de lo guardado. *Recargar* (*Ctrl+R*) también se puede deshacer.
- **Marcadores**, como en Geany: *Ctrl+M* marca la línea (o un clic en el
  margen, a la derecha de los números) para volver después con *Ctrl+.*
  (siguiente) y *Ctrl+,* (anterior); al llegar al último vuelve a empezar.
  *Ctrl+Mayús+M* los borra todos.
- **Ir a la línea** (*Ctrl+L*): la línea queda en el medio de la pantalla.
- **Ver**, todo con atajo y recordado para la próxima vez:
  - **Números de línea** (*Ctrl+Mayús+N*); arrastrar sobre ellos elige
    líneas enteras.
  - **Ajustar las líneas largas** al ancho de la ventana (*Alt+Z*), con una
    flechita donde se partieron.
  - **Mostrar el fin de línea** (*Ctrl+Mayús+E*): `LF`, `CRLF` o `CR`.
  - **Mostrar espacios y tabulaciones** (*Ctrl+Mayús+B*).
  - **Guías de sangría** (*Ctrl+Mayús+G*): líneas verticales en cada nivel.
  - **Fuente** (*F8*): cualquier fuente instalada, con su tamaño y estilo,
    para todos los documentos.
  - Agrandar y achicar la letra (*Ctrl*+`+`, *Ctrl*+`-`, *Ctrl+0* o
    *Ctrl+rueda*) y pantalla completa (*F11*).
- **Codificación**: lee UTF-8 (con o sin BOM), UTF-16 con BOM y, si el
  archivo no es UTF-8, Windows-1252 / ISO-8859-1 (los archivos viejos de
  Windows). **Guarda en la misma codificación** y con el mismo **fin de
  línea** que tenía el archivo. Si escribís un carácter que la codificación
  vieja no tiene (por ejemplo `→` en un archivo Latin-1), pregunta si
  guardarlo en UTF-8.
  - *Documentos → Codificación* elige con qué codificación se guarda
    (UTF-8, UTF-8 con BOM, Windows-1252, ISO-8859-1, ISO-8859-15, UTF-16).
  - Si OwlEdit adivinó mal (por ejemplo, un archivo ISO-8859-15 leído como
    Windows-1252, donde el `€` sale distinto), se elige la codificación
    correcta y *Volver a leer con esta codificación* (*Ctrl+Mayús+R*) lo
    relee del disco así. Se puede deshacer.
  - *Documentos → Fin de línea* convierte todo el texto a LF (Linux), CRLF
    (Windows) o CR; también se puede deshacer.
  - *Recargar* (*Ctrl+R*) vuelve a leer con la misma codificación.
- **Guardado seguro**: se escribe a un archivo temporal en la misma carpeta,
  se fuerza al disco y recién ahí se renombra encima del original. Si se
  corta la luz mientras guarda, queda el archivo viejo entero o el nuevo
  entero, nunca uno a medias. Se conservan los permisos y, si se puede, el
  grupo. Los enlaces simbólicos se siguen; con enlaces duros o archivos de
  otro usuario se escribe encima, para no romperlos.
- **Se ve qué tiene cambios sin guardar**: el nombre en la pestaña (y en el
  panel lateral) pasa a **rojo y en negrita**, con un asterisco; la barra de
  estado dice **Modificado** en rojo, y el título de la ventana empieza con
  `*`.
- **Copias de seguridad**: si se corta la luz, se cuelga la PC o se cierra
  la sesión con documentos sin guardar, no se pierde lo escrito.
  - Unos segundos después de dejar de escribir (10 por defecto; como mucho
    30 aunque no pares), cada documento con cambios se copia en
    `~/.cache/owledit/`. Al guardarlo o cerrarlo, su copia se borra.
  - La copia se escribe igual que al guardar: a un temporal, forzado al
    disco, y renombrado. Nunca queda una copia a medias.
  - Los **archivos grandes** no se copian enteros cada vez: se anota la
    lista de cambios (qué se insertó o borró y dónde). Con un log de 200 MB
    y unas ediciones, la copia ocupa unos cientos de bytes, y recuperarla
    tarda un segundo.
  - Al cerrar la sesión de X o con `kill`, OwlEdit deja las copias al día
    antes de salir.
  - Al volver a abrir OwlEdit después de un cierre inesperado aparece
    **Recuperar documentos**, con la lista de lo que quedó: nombre, carpeta,
    hora de la copia y si el archivo cambió después. Se tilda lo que se
    quiere (*Espacio*) y *Recuperar* lo abre con los cambios, todavía sin
    guardar; con *Deshacer* se vuelve a cómo está en el disco. *Ver
    diferencias* compara la copia con el archivo. *Decidir más tarde* las
    deja para después: *Archivo → Recuperar documentos* (*Ctrl+Alt+R*).
  - Cada OwlEdit abierto tiene su propia carpeta de sesión, así que dos a la
    vez no se pisan las copias.
  - `backup_delay` en `owledit.conf` cambia los segundos de espera (0 las
    apaga).
- **Terminal abajo** (*F4*, o *Ver → Terminal*), como en CrowFiler.
  - Con **vte2** (VTE 0.28, la de GTK2) es una terminal de verdad dentro de
    la ventana. Arranca en la carpeta del documento y, al cambiar de
    pestaña, va a la carpeta del otro documento (escribe un `cd`), si no
    está corriendo un programa.
  - Sin vte2 se usa un **xterm** metido en la ventana. Arranca en la
    carpeta del documento.
  - Con el foco en la terminal, las teclas son de ella (*Ctrl+C*, *Ctrl+W*,
    *Ctrl+R*…). *Ctrl+Mayús+C* / *Ctrl+Mayús+V* copian y pegan. *F4* va del
    texto a la terminal y la esconde; `exit` la cierra.
  - Es solo una terminal: OwlEdit no tiene comandos para compilar ni
    ejecutar.
- **Preferencias** (*Editar → Preferencias*, *Ctrl+Alt+P*), al estilo de
  GNOME 2: cada cambio se ve en el momento.
  - *Editor*: fuente, espacio extra entre líneas, **colores claros u
    oscuros** (Tango), guía de línea larga (por ejemplo en la columna 80),
    plegado de código, sangría por defecto (tabulaciones o espacios, y
    cuántos) y ancho de la tabulación.
  - *Archivos*: abrir los documentos de la vez anterior; al guardar, sacar
    los espacios del final de las líneas y terminar con un salto de línea;
    los segundos de la copia de seguridad; borrar la lista de recientes.
  - *Terminal*: la fuente.
- **Los documentos de la vez anterior**: al arrancar se vuelven a abrir los
  que quedaron abiertos al salir, en el mismo orden, con el cursor, lo que
  se veía y los **marcadores** donde estaban. Los archivos que se pasan en la
  línea de comandos se agregan y queda a la vista el primero. Los archivos
  grandes no se abren solos (quedan en *Recientes*). Se puede apagar en
  *Preferencias*.
- **Archivos recientes** (*Archivo → Archivos recientes*, o *Ctrl+Alt+O*
  junto al cursor): los últimos diez, con su número para elegirlos con el
  teclado. Cualquier archivo que se vuelve a abrir queda como se lo dejó:
  cursor y marcadores.
- **Plegado de código** (*Ver → Plegado de código*, *Ctrl+Alt+F*): cajitas
  [-] y [+] en el margen para esconder funciones, bloques, comentarios
  largos o secciones; *Ctrl+Alt+-* pliega todo, *Ctrl+Alt++* despliega todo
  y *Ctrl+Alt+Espacio* pliega o despliega el bloque del cursor.
- **Aviso si el archivo cambia afuera**: si otro programa modifica o borra un
  archivo abierto, al volver a OwlEdit (o al cambiar de pestaña) aparece un
  aviso arriba del texto: *Recargar* (*Alt+R*) o *Ignorar* (*Alt+I*); si lo
  borraron, *Guardar de nuevo* (*Alt+G*). Si además había cambios sin
  guardar, lo dice, y recargar se puede deshacer.
- **Cerrar con cambios** pregunta: *Cerrar sin guardar*, *Cancelar* o
  *Guardar*. Lo mismo al salir, documento por documento.
- **Abrir**: *Ctrl+O* (varios a la vez), desde la línea de comandos, o
  **soltando archivos sobre el texto**. Si el archivo ya está abierto, va a
  su pestaña. El «sin título» vacío del arranque se reemplaza, como en
  Geany. Un archivo que no existe queda vacío y se crea al guardar.
- **Barra de estado**: línea, columna, caracteres elegidos o cantidad de
  cursores, *INS*/*SOB* (tecla *Insert*), codificación, fin de línea y si el
  archivo es de solo lectura.
- **Menú del clic derecho** (o tecla *Menú* / *Mayús+F10*), traducido y
  con los atajos.
- **Liviano**: unos 30 MB de memoria con un archivo de 1 MB y dos más
  abiertos; el programa instalado pesa 1,5 MB.
- **Archivos grandes** (logs de cientos de MB): desde 50 MB, OwlEdit los
  lee por partes directo al editor, sin una copia intermedia y sin colores,
  así ocupan en memoria apenas más que en el disco.
  - Un log de 700 MB (7,3 millones de líneas) abre en unos 2 segundos y
    usa unos 820 MB; antes usaba 1,5 GB, con picos de 2,2 GB.
  - Mientras abre aparece una barra de progreso con *Cancelar*.
  - Si el archivo no entra en la memoria libre, pregunta antes de abrirlo
    (para no mandar la PC a la swap). En sistemas de 32 bits abre hasta
    1,5 GB.
  - Se puede editar, buscar (al apretar *Enter*), reemplazar y guardar como
    siempre. El guardado escribe directo, sin copias, también si hay que
    convertir a otra codificación. El resaltado de coincidencias es solo de
    lo que está en pantalla, y no hay ajuste de línea.
- Recuerda el tamaño de la ventana, dónde van las pestañas, la fuente y las
  opciones de *Ver* en `~/.config/owledit/owledit.conf`.

| Colores oscuros, plegado y la terminal (F4) | Preferencias (Ctrl+Alt+P) |
|---|---|
| <img src="data/screenshots/oscuro.png" width="320" alt="Colores oscuros, bloques plegados, un marcador y la terminal abajo"> | <img src="data/screenshots/preferencias.png" width="320" alt="El diálogo de preferencias"> |

| Recuperar documentos | Archivo cambiado en el disco |
|---|---|
| <img src="data/screenshots/recuperar.png" width="320" alt="El diálogo para recuperar documentos después de un cierre inesperado"> | <img src="data/screenshots/disco.png" width="320" alt="El aviso arriba del texto: el archivo cambió en el disco"> |

<p align="center"><img src="data/screenshots/buscar.png" alt="Buscando: las coincidencias resaltadas y marcadas junto a la barra de desplazamiento" width="640"></p>

<p align="center"><img src="data/screenshots/reemplazar.png" alt="Reemplazar en la selección" width="640"></p>

<p align="center"><img src="data/screenshots/panel.png" alt="Las pestañas en el panel lateral" width="640"></p>

| Varias columnas | Marcadores y guías de sangría |
|---|---|
| <img src="data/screenshots/columnas.png" width="320" alt="Escribiendo en ocho líneas a la vez"> | <img src="data/screenshots/marcadores.png" width="320" alt="Dos marcadores, espacios visibles y guías de sangría"> |

| Tipo de archivo (Ctrl+Mayús+T) | Atajos (F1) |
|---|---|
| <img src="data/screenshots/tipos.png" width="320" alt="La lista de tipos de archivo junto al cursor"> | <img src="data/screenshots/atajos.png" width="320" alt="La lista de atajos"> |

## Dependencias

**Slackware 15.0** (32 o 64 bits)

| Paquete | Serie | Para qué |
|---|---|---|
| `gtk+2`, `glib2` | l | interfaz |
| `gcc`, `gcc-g++`, `make`, `pkg-config` | d | compilar (Scintilla está en C++) |
| `gettext-tools` | d | traducciones (opcional) |
| `vte2` | SlackBuilds.org | la terminal de abajo integrada (opcional; sin ella, `xterm`) |
| `xterm` | x | la terminal de abajo si no hay vte2 |

Todo viene en la instalación completa de Slackware 15.0 (GTK+ 2.24.33,
GLib 2.70, gcc 11). OwlEdit no usa nada de GLib más nuevo que la 2.70:
`make check-glib` lo comprueba, también en Scintilla.

**Debian / Ubuntu**

```sh
sudo apt install build-essential g++ pkg-config gettext libgtk2.0-dev
sudo apt install libvte-dev               # opcional: la terminal integrada (VTE 0.28)
```

`libvte-dev` es VTE 0.28, la versión para GTK2. `make` la usa si está
(`pkg-config vte`); `make VTE=no` usa xterm aunque esté.

**Scintilla y Lexilla vienen incluidas** (en `scintilla/` y `lexilla/`):
Scintilla 5.6.9 y Lexilla 5.5.5, las mismas que usa Geany, que todavía
compilan con GTK+ 2.24. No hay que instalar nada aparte. Se compilan junto
con el programa, así que **la primera vez `make` tarda unos minutos**;
después solo se recompila lo que cambia. De Lexilla vienen solo los
lexers de los lenguajes más comunes.

## Instalar

La forma fácil, desde la carpeta del código:

```sh
./install.sh                  # compila e instala en /usr/local
./install.sh --deps           # además instala lo que falte (Debian/Ubuntu)
./install.sh --prefix /usr    # en otro lugar
./install.sh --jobs 2         # compila de a dos archivos (por defecto, de a uno)
```

`install.sh` detecta el sistema y revisa las dependencias. Si falta algo,
dice qué instalar; con `--deps` lo instala solo con `apt` en
Debian/Ubuntu. En Slackware no hace falta, porque ya viene todo. Pide la
contraseña de root (con `sudo` o `su`) solo para el paso de instalar.

Queda en el menú, en *Accesorios*, con su ícono en todos los tamaños.

**A mano, con make**

```sh
make
sudo make install             # PREFIX=/usr/local por defecto
```

**Paquete de Slackware (SlackBuild)**

```sh
./install.sh --package
```

Eso usa `slackbuild/build-all.sh`, que arma el `.tgz` de OwlEdit con
`slackbuild/owledit.SlackBuild` y lo instala con `upgradepkg`. Los paquetes
quedan en `/tmp`. El SlackBuild detecta solo si la máquina es i586/i686
(32 bits) o x86_64, y también sirve suelto, al estilo SlackBuilds.org, con
`owledit-0.5.1.tar.gz` en `slackbuild/`.

Tanto `install.sh` como el SlackBuild compilan **de a un archivo**
(`make -j1`): Scintilla está en C++ y compilar varios archivos a la vez en
una máquina con poca RAM puede hacerla swapear o cortar el compilador. Con
más memoria, `./install.sh --jobs 2` o `MAKEJOBS=2 ./owledit.SlackBuild`.

## Desinstalar

```sh
./uninstall.sh                # quita lo que instaló install.sh o el paquete
./uninstall.sh --purge        # además borra tu configuración (pregunta antes)
```

Si se instaló como paquete de Slackware, `uninstall.sh` usa `removepkg`
(también se puede correr `removepkg owledit` directamente). Si se instaló a
mano: `sudo make uninstall`, con el mismo `PREFIX`.

`--purge` borra `~/.config/owledit` y `~/.cache/owledit`. Tus archivos no
se tocan.

## Idiomas

| Idioma | Código |
|---|---|
| Español (rioplatense) | `es` |
| English (idioma base del código) | `en` |

OwlEdit usa el idioma del sistema (`LANG`). Para probar otro sin cambiar
nada:

```sh
LANGUAGE=en owledit
```

Las traducciones están en `po/` y se compilan con `msgfmt` (paquete
`gettext-tools` en Slackware, `gettext` en Debian/Ubuntu). Sin él, el
programa se compila igual, pero solo en inglés. Para agregar un idioma:

```sh
msginit -i po/owledit.pot -o po/pt.po -l pt_BR.UTF-8   # crear y traducir
echo pt >> po/LINGUAS
make
```

Después de cambiar textos en el código, `make pot` actualiza la plantilla
y los `.po`.

## Atajos de teclado

*Ayuda → Atajos de teclado* (*F1*) los muestra todos dentro del programa.

| Tecla | Función | Tecla | Función |
|---|---|---|---|
| `Ctrl+N` | Nuevo | `Ctrl+O` | Abrir |
| `Ctrl+S` | Guardar | `Ctrl+Mayús+S` | Guardar como |
| `Ctrl+Alt+S` | Guardar todo | `Ctrl+R` | Recargar |
| `Ctrl+Alt+O` | Abrir un archivo reciente | `Ctrl+Alt+P` | Preferencias |
| `F4` | Terminal (ir a ella o esconderla) | `Ctrl+Mayús+C` / `Ctrl+Mayús+V` (en la terminal) | Copiar / pegar |
| `Ctrl+Alt+F` | Plegado de código | `Ctrl+Alt+Espacio` | Plegar o desplegar el bloque |
| `Ctrl+Alt+-` / `Ctrl+Alt++` | Plegar todo / desplegar todo | | |
| `Ctrl+Alt+R` | Recuperar documentos | `Alt+R` / `Alt+I` / `Alt+G` (en el aviso) | Recargar / ignorar / guardar de nuevo |
| `Ctrl+W` | Cerrar | `Ctrl+Mayús+W` | Cerrar todos |
| `Ctrl+Z` | Deshacer | `Ctrl+Y`, `Ctrl+Mayús+Z` | Rehacer |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Cortar / copiar / pegar | `Ctrl+A` | Seleccionar todo |
| `Ctrl+arrastrar`, `Alt+Mayús+flechas` | Elegir varias columnas | `Insert` | Sobrescribir |
| `Ctrl+Mayús+↑` / `Ctrl+Mayús+↓` | Agregar un cursor arriba / abajo | `Esc` | Volver a un solo cursor |
| `Ctrl+F` | Buscar | `F3` / `Mayús+F3` | Siguiente / anterior |
| `Ctrl+H` | Reemplazar | `Ctrl+Mayús+H` | Reemplazar todo |
| `Ctrl+F3` | Buscar la palabra del cursor | `Ctrl+Mayús+A` | Resaltar todo |
| `Ctrl+Mayús+F` | Buscar en todos los documentos | `Esc` | Cerrar la barra o apagar el resaltado |
| `Enter` / `Mayús+Enter` (en la barra) | Siguiente / anterior | `Ctrl+Enter` (en «Reemplazar con») | Reemplazar todo |
| `Alt+M`, `Alt+P`, `Alt+X`, `Alt+T`, `Alt+L` | Opciones de la barra | `Ctrl+Mayús+O` | Marcas junto a la barra de desplazamiento |
| `Ctrl+L` | Ir a la línea | `Ctrl+M` | Poner o sacar un marcador |
| `Ctrl+.` / `Ctrl+,` | Marcador siguiente / anterior | `Ctrl+Mayús+M` | Borrar los marcadores |
| `Ctrl+E` | Comentar o descomentar | `Ctrl+D` | Duplicar la línea o la selección |
| `Ctrl+K` | Borrar la línea | `Alt+↑` / `Alt+↓` | Subir / bajar las líneas |
| `Ctrl+J` | Unir líneas | `Ctrl+T` | Cambiar la línea con la de arriba |
| `Ctrl+I` / `Ctrl+Mayús+I` | Aumentar / reducir la sangría | `Tab` / `Mayús+Tab` | Sangrar las líneas elegidas |
| `Ctrl+Mayús+U` / `Ctrl+U` | MAYÚSCULAS / minúsculas | `Ctrl+Retroceso` / `Ctrl+Supr` | Borrar la palabra anterior / siguiente |
| `Ctrl+Mayús+T` | Elegir el tipo de archivo | `Ctrl+Mayús+R` | Volver a leer con la codificación elegida |
| `F9` | Pestañas en el panel lateral | `Ctrl+F9` | Ir a la lista de documentos |
| `Ctrl+Alt+H` | Barra de herramientas compacta | | |
| `Ctrl+Mayús+N` | Números de línea | `Alt+Z` | Ajustar las líneas largas |
| `Ctrl+Mayús+E` | Mostrar fin de línea | `Ctrl+Mayús+B` | Mostrar espacios y tabulaciones |
| `Ctrl+Mayús+G` | Guías de sangría | `F8` | Fuente |
| `Ctrl++` / `Ctrl+-` / `Ctrl+0` | Agrandar / achicar / normal | `F11` | Pantalla completa |
| `Ctrl+Tab`, `Ctrl+AvPág` | Documento siguiente | `Ctrl+Mayús+Tab`, `Ctrl+RePág` | Documento anterior |
| `Alt+1…9` | Ir al documento | `Supr` (en la lista) | Cerrar el documento |
| `Menú`, `Mayús+F10` | Menú del clic derecho | `F1` / `Mayús+F1` | Atajos / Acerca de |
| `Ctrl+Q` | Salir | | |

## Uso

```
owledit                       # un documento vacío
owledit notas.txt main.c      # una pestaña por archivo
owledit nuevo.txt             # si no existe, se crea al guardar
```

## Plan

1. ~~Esqueleto: Scintilla y Lexilla incluidas, pestañas arriba o en el
   panel lateral, abrir y guardar (codificación y fin de línea del archivo,
   guardado seguro), varias columnas, deshacer sin límite, marcadores, ir a
   la línea, opciones de *Ver*, atajos (*F1*)~~ ✔
2. ~~Colores según el lenguaje, comentar, mover, unir y duplicar líneas,
   sangría (detectada y automática), mayúsculas, agregar cursores, pegar una
   línea en varios cursores, codificación y fin de línea desde el menú,
   fuente~~ ✔
3. ~~Buscar y reemplazar en una barra: mayúsculas, palabra entera,
   expresiones regulares, en la selección o en todos los documentos;
   resaltar todo; marcas junto a la barra de desplazamiento~~ ✔
4. ~~Copias de seguridad cada pocos segundos en `~/.cache/owledit/` (con una
   lista de cambios para los archivos grandes) y recuperación después de un
   cierre inesperado o un corte de luz; aviso si el archivo cambió en el
   disco; marca roja de modificado~~ ✔
5. ~~Terminal abajo con *F4* (como en CrowFiler), preferencias (interlineado,
   colores claros u oscuros, sangría por defecto, guía de línea larga, al
   guardar), los documentos de la vez anterior con sus marcadores, archivos
   recientes y plegado de código~~ ✔
6. Pulido y versión 1.0

## Estructura

```
data/           logo (SVG y PNG de 16 a 256 px), lanzador .desktop y capturas
data/icons/make_icons.py  dibuja el logo, igual en toda la familia (make icons)
po/             traducciones (plantilla .pot y un .po por idioma)
slackbuild/     SlackBuild y build-all.sh para el paquete .tgz
install.sh      instalador; uninstall.sh lo deshace
scintilla/      Scintilla 5.6.9 (C++), el componente de edición, tal cual
lexilla/        Lexilla 5.5.5 (C++), solo los lexers comunes; la lista está
                en lexilla/src/Lexilla.cxx
src/main.c      arranque, argumentos
src/window.c    ventana: menús y atajos, pestañas y panel lateral, barra de
                estado, marcadores, abrir, guardar y cerrar
src/document.c  un documento: Scintilla, codificación y fin de línea, leer y
                guardar
src/filetypes.c tipos de archivo: lexer, palabras clave, comentarios, colores
                y cómo se reconocen
src/edit.c      comentar, mover y unir líneas, cursores, sangría, paréntesis,
                mayúsculas, pegar en varias líneas
src/search.c    buscar y reemplazar: la barra, GRegex, resaltar todo
src/overview.c  la franja con marcas junto a la barra de desplazamiento
src/dialogs.c   acerca de, atajos (F1), abrir, guardar como, ir a la línea,
                fuente, preguntas
src/backup.c    copias de seguridad en ~/.cache/owledit y el diálogo para
                recuperarlas
src/term.c      la terminal de abajo (vte2 o xterm)
src/session.c   los documentos de la vez anterior y los recientes
src/prefsdlg.c  el diálogo de preferencias
src/single.c    una sola ventana: los archivos nuevos van como pestañas
src/util.c      guardado seguro (temporal + fsync + rename), nombres
src/prefs.c     preferencias (~/.config/owledit/owledit.conf)
```

## Ícono

Hay dos dibujos, los dos en `data/icons/make_icons.py`, el mismo archivo en
los ocho programas de la familia, así todos siguen siendo del mismo juego
(estilo GNUstep / WindowMaker: luz arriba a la izquierda, sombra suave y
contorno fino):

- **El ícono** (`owledit.svg` y PNG de 16 a 256 px): la hoja con los renglones
  de código de colores y el lápiz, en grande y llenando el cuadrado, con el
  búho chico abajo a la izquierda. De 16 a 24 px va sin el animalito y con el
  contorno más grueso. Es el de la ventana, la barra de tareas, el menú y el
  dock de WindowMaker: cada programa de la familia tiene su forma y su color,
  para reconocerlo de un vistazo.
- **El logo** (`owledit-logo.svg` y PNG de 48 a 256 px): el animal grande, de
  perfil, con su objeto. Va en *Ayuda → Acerca de* y en este README.

<p align="center"><img src="data/icons/hicolor/48x48/apps/owledit.png" alt="ícono a 48 px" width="48" height="48"> &nbsp; <img src="data/icons/hicolor/24x24/apps/owledit.png" alt="ícono a 24 px" width="24" height="24"> &nbsp; <img src="data/icons/hicolor/16x16/apps/owledit.png" alt="ícono a 16 px" width="16" height="16"> &nbsp; &nbsp; &nbsp; <img src="data/icons/hicolor/64x64/apps/owledit-logo.png" alt="logo" width="64" height="64"></p>
<p align="center"><sub>El ícono a 48, 24 y 16 px (como en la barra de tareas) y el logo.</sub></p>

Para retocarlos se edita ese archivo y se corre `make icons`.
Necesita `rsvg-convert` (librsvg, serie l de Slackware; `librsvg2-bin` en
Debian/Ubuntu). `python3 data/icons/make_icons.py --hoja logos.png` dibuja
los ocho juntos, íconos y logos.

## Apoyá el proyecto

Este programa y los demás de la familia son software libre, hechos en
Uruguay en mis ratos libres. Si te sirven y querés ayudar a que la manada
siga creciendo, podés hacer una donación por PayPal:

<p align="center"><a href="https://www.paypal.com/donate/?hosted_button_id=79X56QG5C8SQ6"><img src="https://img.shields.io/badge/Donar_con-PayPal-00457C?style=for-the-badge" alt="Donar con PayPal"></a></p>

También ayuda mucho avisar de errores, proponer mejoras o sumar una
traducción. ¡Gracias!

## Licencia

Código: GNU GPL v3 o posterior (ver `COPYING`). Copyright © 2026 Santiago Roland Alvarez (@asterismo).
Ícono: CC BY-SA 4.0.
Scintilla y Lexilla: © Neil Hodgson, con su licencia (tipo HPND, compatible
con la GPL), en `scintilla/License.txt` y `lexilla/License.txt`.
