<!-- entry-sha256: a6e9e399a04ab55c -->
# Registro de cambios

Todos los cambios relevantes de BooleOS se documentan en este archivo,
agrupados por la versión/fase en la que salieron. El formato sigue más o menos
[Keep a Changelog](https://keepachangelog.com/en/1.0.0/).

Este archivo se reconstruyó de forma retroactiva a partir de `git log`
(mensajes de commit y diffs), cruzado con lo que `README.md` documentaba en
cada momento de la historia del proyecto. Donde el historial de commits no
tiene suficiente detalle para decir exactamente qué cambió, se dice
explícitamente en lugar de adivinar. Consulta `PROGRESS.md` para la memoria de
decisiones de arquitectura y deuda técnica, que este registro no repite.

**Una nota sobre los números de versión:** el banner de versión del propio
README del proyecto se actualizó de forma inconsistente en algunos sitios, y no
se volvió a subir nunca más allá de `v0.10.1` aunque las Fases 11–13 se
completaron después, hasta la Fase 14 (más abajo), que es la primera fase
desde la Fase 10 que de verdad actualiza el banner (ahora `v0.14.0`). Esas
inconsistencias antiguas se señalan en el texto en lugar de "corregirse" en
silencio, y `[0.11.0]`–`[0.13.0]` para las Fases 11–13 son numeración propia
de este registro (siguiendo el patrón `Phase N → v0.N.0` que el proyecto usó
hasta la Fase 10), no una cadena de versión que haya aparecido nunca en el
repositorio en aquel momento.

<!-- entry-sha256: fd08bd75ca758e5e -->
## [1.0.0-rc.8] - 2026-12-29 - Fase 35: revisión de la séptima versión candidata

La octava versión candidata de la 1.0, a partir de una revisión de la rc.7. Ninguna de sus correcciones es de seguridad, así que no hay una nueva release 0.34. Las llamadas al sistema, las estructuras y los códigos de error de la rc.7 no cambian.

### Añadido
- `CHANGELOG.md` en portugués, español, chino simplificado, hindi y francés, en `translations/`. Cada entrada se traduce por separado y lleva el hash de su texto en inglés, así que una release nueva solo necesita traducir su entrada nueva. `release_checklist` falla cuando una entrada no tiene una traducción al día.
- Pruebas: `uefi_boot` abre el shell restringido de Safe Mode; `dir_loop` también comprueba un archivo en bucle, una cadena cortada y un directorio en un clúster no válido; `shell_files` comprueba `edit` con un archivo grande; el selftest comprueba dos streams sobre un archivo y una escritura cortada por un disco lleno.

### Cambiado
- `kernel/version.h` es `1.0.0-rc.8`.
- `tools/prev/` contiene la instantánea de la v1.0.0-rc.7.

### Corregido
- El shell restringido de Safe Mode (opción 5) reiniciaba una máquina con consola gráfica, lo que incluye todo arranque UEFI: la paginación se activaba mientras la pantalla seguía escribiéndose en su dirección física. Con un framebuffer por encima de 4 GB, Safe Mode no mostraba nada; ahora activa la paginación antes de su menú.
- Con un archivo abierto dos veces, una escritura que quedaba dentro de su último clúster no cambiaba el tamaño en el otro descriptor, y un append desde él escribía sobre los datos nuevos.
- Un error de lectura del disco, o una cadena FAT más corta que el archivo, se leía como fin de archivo. Ahora `read` devuelve `EIO`, así que `cp` ya no da por hecha una copia cortada.
- Una escritura en un archivo cuya cadena FAT forma un bucle escribía sobre el propio archivo. Ahora devuelve `EIO` y no cambia nada.
- Crear un archivo en un directorio con el primer clúster no válido escribía en la FAT y perdía clústeres.
- `edit` guardaba los primeros 4095 bytes de un archivo mayor, o lo que había leído antes de un error, sobre el archivo entero. Ahora lo avisa y no guarda.
- `fwrite`, `fflush` y `fclose` informaban éxito cuando el disco se llenaba a mitad de una escritura.
- Un teclado PS/2 quedaba mudo cuando el firmware dejaba desactivada su interrupción, la traducción al set 1 o el escaneo.
- Un puerto serie que nunca quedaba listo colgaba el arranque en la primera línea.
- Una tecla USB pulsada cuando su dispositivo fallaba o se desconectaba seguía repitiéndose.

<!-- entry-sha256: bd8d0dc9a8c0175a -->
## [1.0.0-rc.7] - 2026-12-26 - Fase 35: revisión de la sexta versión candidata

La séptima versión candidata de la 1.0, a partir de una revisión de la rc.6. Incluye la corrección de la 0.34.7, una corrección de seguridad en el kernel: todo el que tenga una candidata anterior debería actualizar; los detalles se publicarán más adelante en un aviso de seguridad. Las llamadas al sistema, las estructuras y los códigos de error de la rc.6 no cambian.

### Añadido
- `README.md` y `ROADMAP.md` en portugués, español, chino simplificado, hindi y francés, en `translations/`, con enlaces de idioma en el README. `CLAUDE.md` pide las traducciones antes de cualquier push fuera de `nightly`, y `release_checklist` falla cuando alguna está desactualizada.
- Caso de prueba `dir_loop`: una carpeta cuya cadena FAT forma un bucle.

### Cambiado
- `kernel/version.h` es `1.0.0-rc.7`.
- `tools/prev/` contiene la instantánea de v1.0.0-rc.6.
- Una carpeta se lee hasta 65536 entradas, el límite que tiene la propia FAT. Un listado pedido una entrada tras otra continúa desde la última en lugar de volver a recorrer la carpeta cada vez.
- Una máquina cuyo PIT no genera ninguna interrupción se detiene al arrancar con un mensaje que lo dice, en lugar de quedarse parada en silencio en la primera espera.
- USB: 50 ms de recuperación tras el reinicio de un puerto y 10 ms después de que un dispositivo recibe su dirección, y hasta tres intentos para direccionar un dispositivo.

### Corregido
- Seguridad: una corrección en el kernel, en cómo se crea un proceso (detalles en un aviso posterior).
- Una carpeta cuya cadena de clústeres forma un bucle (un disco dañado) ya no deja colgado `ls`; un nombre que no se encuentra en ella es un error de E/S, y no se escribe nada dentro.
- Un proceso cuyo matador termina antes de que la eliminación se complete ya no se queda sin poder usar el disco.
- Un archivo abierto registra el estado del disco de antes de buscarlo, así que un cambio hecho durante la búsqueda se ve en la siguiente lectura.

<!-- entry-sha256: f0d59369703d2569 -->
## [1.0.0-rc.6] - 2026-12-26 - Fase 35: revisión de la quinta versión candidata

La sexta versión candidata de la 1.0, a partir de una revisión de la rc.5 y de más revisiones de la candidata antes de su publicación. Tiene correcciones de seguridad en el kernel: todo el que tenga una candidata anterior debería actualizar; los detalles se publicarán más adelante en un aviso de seguridad. Las llamadas al sistema, las estructuras y los códigos de error de la rc.5 no cambian.

### Cambiado
- `kernel/version.h` es `1.0.0-rc.6`.
- `tools/prev/` contiene la instantánea de v1.0.0-rc.5.
- Un `kill` espera mientras su objetivo está en `fork`, `exec`, `spawn`, una escritura de archivo completo, un renombrado, un listado de carpeta, `pipe` o una reserva de memoria, y lo termina en cuanto acaba la llamada.
- Se conservan hasta 16 dispositivos USB (antes 4), así que un dispositivo sin controlador ya no deja fuera un teclado o un mouse.
- El selftest tiene 56 pruebas.

### Corregido
- Seguridad: correcciones en el kernel, en cómo se crea y se termina un proceso y en cómo se nombra un archivo abierto del disco (detalles en un aviso posterior).
- SATA (AHCI): un disco que deja de responder se reinicia (COMRESET), el puerto se inicia en el orden que pide la especificación y las esperas se cronometran en lugar de contar lecturas de registros, así que un comando lento ya no pierde el disco. Si el firmware todavía retiene una controladora, se le pide (handoff BIOS/SO).
- USB: se usa una controladora xHCI con sus registros por encima de 4 GB.
- Una lectura de un archivo abierto que otro programa está reescribiendo en ese momento ya no puede devolver datos de un archivo distinto.
- Mouse PS/2: su configuración ya no lee una tecla pulsada como si fuera la configuración de la controladora, y un mouse que no arranca se desactiva; cualquiera de las dos cosas podía dejar el teclado muerto.

<!-- entry-sha256: 48b3f6675c0bdbc9 -->
## [1.0.0-rc.5] - 2026-12-23 - Fase 35: revisión de la cuarta versión candidata

La quinta versión candidata de la 1.0, a partir de dos revisiones de la rc.4 (una de ChatGPT, otra de Claude). Tiene correcciones de seguridad en el kernel: todo el que tenga una candidata anterior debería actualizar; los detalles se publicarán más adelante en un aviso de seguridad. Los números de las llamadas al sistema, las estructuras y los códigos de error de la rc.4 no cambian salvo en lo que se indica abajo.

### Cambiado
- `kernel/version.h` es `1.0.0-rc.5`.
- `tools/prev/` contiene la instantánea de v1.0.0-rc.4.
- **Una estructura que el kernel solo rellena** (`stat`, `dir_read`, `sysinfo`, `wait_status`) admite cualquier tamaño desde el conocido hasta 4096 bytes y ya no exige bytes a cero más allá del final: un programa compilado para una 1.x posterior que pasaba su estructura más grande fallaba al azar en la 1.0 cuando su pila tenía basura ahí. El kernel escribe la parte conocida y `size` vuelve como el número de bytes escritos (`wait_status` antes devolvía el tamaño del que llamaba). Las estructuras que rellena el programa mantienen la regla antigua (docs/compatibility.md, R5).
- El `kill` del shell del sistema por cualquier otro proceso da `-EPERM` (antes se permitía). El `kill` de un proceso que todavía se está creando da `-ESRCH` para todos salvo su creador.
- El resultado de una llamada al sistema viaja como un `uintptr_t` del ancho de un registro en libnos (`nos_arch_syscall()`), así que `nos_mem_reserve()` conserva una dirección entera en un port de 64 bits.
- docs/abi-review-1.0.md tiene la revisión de la rc.4 y lo que se decidió en cada cuestión: qué cambió, y qué se queda como está y por qué; docs/compatibility.md R11 enumera las reglas puestas por escrito (FS y GS, descriptores 0 a 2, transferencias parciales, las listas de errores, las llamadas fuera de la promesa).

### Corregido
- Seguridad: correcciones en el kernel, en cómo se crea y se termina un proceso, en el bloqueo del disco y en el arranque de un programa nuevo (detalles en un aviso posterior).

<!-- entry-sha256: a64190933422b042 -->
## [1.0.0-rc.4] - 2026-12-23 - Fase 35: una corrección a la tercera versión candidata

La cuarta versión candidata de la 1.0: una corrección más en el código de entrada del kernel, que la rc.3 había cambiado. Los números de las llamadas al sistema, las estructuras y los códigos de error de la rc.3 no cambian. Tiene una corrección de seguridad: todo el que esté en la rc.3 debería actualizar; los detalles se publicarán más adelante en un aviso de seguridad.

Incluye las correcciones de la 0.34.5 (rama de mantenimiento `release-0.34`, entrada más abajo).

### Cambiado
- `kernel/version.h` es `1.0.0-rc.4`.
- `tools/prev/` contiene la instantánea de v1.0.0-rc.3.
- El registro de cambios incluye las releases de la rama de mantenimiento `release-0.34` (0.34.2 a 0.34.5) debajo de las versiones candidatas, ordenadas por versión, y cada candidata dice cuáles de ellas incluye. CLAUDE.md tiene la regla para las siguientes.

### Corregido
- Seguridad: una corrección en el código de entrada del kernel, en la parte añadida en la rc.3 (detalles en un aviso posterior).

<!-- entry-sha256: 6b5dbf8704d5972c -->
## [1.0.0-rc.3] - 2026-12-22 - Fase 35: revisión de la segunda versión candidata

La tercera versión candidata de la 1.0, a partir de dos revisiones de la rc.2. Tiene correcciones de seguridad: todo el que tenga una candidata anterior debería actualizar; los detalles se publicarán más adelante en un aviso de seguridad. Los números de las llamadas al sistema y las estructuras de la rc.2 no cambian; cambiaron tres códigos de error (abajo).

Incluye las correcciones de la 0.34.4 (rama de mantenimiento `release-0.34`, entrada más abajo).

### Cambiado
- `kernel/version.h` es `1.0.0-rc.3`; el selftest tiene 55 pruebas.
- `tools/prev/` contiene la instantánea de v1.0.0-rc.2.
- Una llamada de tubería con todas las tuberías en uso da `-EAGAIN` (antes `-ENOMEM`), `open` de una carpeta da `-EISDIR` (antes `-ENOENT`), `write_file` sobre un archivo del ramfs da `-EROFS` (antes `-EBADF`).
- El tamaño 1.0 de una estructura se sigue aceptando cuando una 1.x posterior le añade campos (docs/compatibility.md, R5).
- El `errno.h` de la biblioteca de C define todos los `NOS_E*`.
- La biblioteca de C tiene `nos_debug_syscall_dirty()` para pruebas: una llamada en bruto hecha con DS/ES nulos y el indicador de dirección activado.
- `fb_info_t` se queda en 16 bytes sin campo de tamaño: más información sobre la pantalla vendría de una llamada nueva.

### Corregido
- Seguridad: correcciones en el código de entrada del kernel y en condiciones de carrera entre procesos (detalles en un aviso posterior).
- `read` de una tubería devuelve lo que tiene; esperaba más cuando se había escrito exactamente un bloque interno.
- `kill` espera a que el objetivo salga de una operación del sistema de archivos, así que un renombrado o una escritura nunca se quedan a medias.
- Una escritura de archivo completo pone la nueva cadena de clústeres en el disco antes de que la entrada de la carpeta apunte a ella; en un disco lleno primero se vacía el archivo.
- La caché de escritura de la unidad se vacía después de escrituras en bruto en el disco y de un formateo, y antes de reiniciar y apagar.
- Una partición que pasa del final del disco se ignora.
- `disk_io` y `disk_format` vuelven a comprobar si hay un volumen montado una vez que tienen el disco.
- El sector de configuración de arranque de un volumen FAT16 solo se usa cuando está vacío o es del propio BooleOS.
- Las teclas multimedia y otras sin asignar, y la tecla Pause, no escriben nada; una cola llena nunca pierde la liberación de una tecla o un botón; un paquete de mouse PS/2 recibido a medias se descarta.
- Un hueco reservado para un proceso nuevo queda ligado a su creador desde el momento en que se toma.
- Una ampliación del heap que falla devuelve sus páginas.
- Los casos de prueba `fat32` e `installer` esperan 600 s al selftest en Bochs (la ejecución de `fat32` tardaba 300 s y se quedaba sin tiempo en el CI).

<!-- entry-sha256: 2576828235ebc18d -->
## [1.0.0-rc.2] - 2026-12-21 - Fase 35: revisión de la versión candidata

Una segunda versión candidata: la revisión de `rc.1` encontró problemas de seguridad de memoria y condiciones de carrera en el kernel y algunas asperezas en la interfaz. Aquí se corrigen. La ABI sigue siendo la candidata 1.0 y se congela en `v1.0.0`.

Incluye las correcciones de la 0.34.2 y la 0.34.3 (rama de mantenimiento `release-0.34`, entradas más abajo).

### Seguridad
- Correcciones de seguridad de memoria y de orden en el kernel: la pantalla, el heap, el sistema de archivos FAT, el inicio y la salida de procesos, `kill`, las tuberías, el instalador y las pilas. Como pide `SECURITY.md` para una corrección crítica, el código, el tag y la imagen salen juntos, y la explicación llega unos días después de la release.

### Cambiado
- **`SYS_MEMINFO` (7) y `nos_meminfo` ya no existen.** Ya estaban obsoletos: usa `sysinfo`. El número no se vuelve a usar. `SYS_PAGEREF` se queda como llamada de prueba fuera de la promesa.
- **Una sola regla para el tamaño de una estructura** en todas las llamadas que tienen uno: menor que el del kernel es `EINVAL`, mayor solo se acepta si los bytes extra son cero (docs/compatibility.md, R5). `disk_info`, `disk_io`, `disk_format` e `icmp_echo` antes exigían el tamaño exacto.
- **Un error nuevo, `EROFS` (30)**, para los archivos de la imagen de arranque: una escritura, `unlink` o `rename` que antes decía `EBADF` o `ENOENT`.
- La pila de kernel de un proceso es de 8 KB, y la pila de usuario tiene una página de guarda por debajo.
- `kernel/version.h` es `1.0.0-rc.2`; `tools/prev/` contiene la instantánea de v1.0.0-rc.1.

### Corregido
- `boot_image` con longitud 0 devuelve 0. `wait` sobre el propio pid del que llama devuelve `EINVAL` en lugar de no volver nunca. `stat("/")` funciona sin disco. Un programa sin el foco del teclado ya no vacía la cola de entrada del programa con foco con el bit de vaciado. `chdir` y `rmdir` de la misma carpeta no pueden cruzarse. El registro de llamadas desconocidas en el puerto serie se detiene tras 32 líneas. Una unidad ATA muerta se abandona tras unos 16 segundos, no tras minutos.
- La nota del programa: una clave de 32 o más repetida se rechaza, la comprobación de la nota rechaza un archivo que no es un ejecutable i386, y el punto de entrada tiene que estar dentro de un segmento cargado. `NOS_APP_INFO` es global, así que un segundo es un error de enlazado, y un nombre o una versión demasiado largos detienen la compilación.
- `release_checklist` ordena las versiones candidatas, así que `rc.1` cuenta como más antigua que `rc.2` cuando comprueba la instantánea de la release anterior.
- Comentarios y documentación erróneos: el límite de argumentos de `spawn`, los tamaños de la nota, el tamaño de la pila, los nombres de `getcwd`, un mensaje de puerta de IRQ, el archivo del manejador de fallos de página y dónde se ejecuta `make test`.

### Añadido
- Un caso de selftest para el blit fuera de pantalla, la regla de tamaños, `EROFS`, `wait` del propio llamador y `boot_image` de longitud 0, y tres casos en la prueba en el anfitrión del cargador ELF.

<!-- entry-sha256: 9dbe83b630376633 -->
## [1.0.0-rc.1] - 2026-12-14 - Fase 35: versión candidata de la ABI 1.0

Esta es una versión candidata, no la 1.0. La interfaz entre los programas y el kernel queda fijada en la ABI 1.0, pero todavía puede cambiar mientras se prueban las candidatas; se congela en `v1.0.0`.

Incluye las correcciones de la 0.34.1 (arranque UEFI, entrada más abajo).

### Añadido
- **DOOM listo para jugar.** La imagen de arranque trae `freedoom1.wad`, el primer nivel de Freedoom 0.13.0, censurado (sin sangre, restos, cadáveres ni decoraciones gore) y recortado a 5.7 MB, con su licencia. `run doom` y el nuevo mosaico de DOOM en Raster lo arrancan, y un WAD que esté en el disco tiene prioridad. El mosaico pregunta qué WAD jugar cuando hay varios. Una pantalla de carga muestra las teclas mientras se lee el archivo del juego.
- **Una demo para el sitio** (`tools/make_demo.sh`): BooleOS sin el WAD pequeño, y un disco con todo el Freedoom censurado, Phase 1 y Phase 2, cortado en partes zstd que v86 descarga a medida que se leen (docs/demo.md).
- **Llamadas al sistema nuevas:** `wait_status` (cómo terminó un proceso), `stat` y `dir_read` (tipo y tamaño de archivo, listado de carpeta como datos), `spawn` (un programa con su argumento, entrada y salida en una sola llamada), `sysinfo` (memoria en 64 bits) y `rename`, así que `mv` mueve archivos y carpetas sin copiarlos (docs/syscalls.md).
- **Nombres de archivo largos** en FAT16 y FAT32, de hasta 255 caracteres. Las rutas y los nombres de programa llegan a 255 bytes.
- **Una guía para escribir una app de BooleOS** (docs/app-guide.md).
- Se prueban todas las controladoras USB (xHCI), así que se encuentra el teclado de un portátil con Thunderbolt.
- El selftest en una máquina sin ningún disco utilizable omite las pruebas de archivos y termina con una lista de lo que falló.

### Cambiado
- **La ABI es la candidata 1.0** (docs/abi-review-1.0.md): la nota del programa es obligatoria, y un programa compilado antes de la 1.0 se rechaza con "recompile it". `uptime` (6) y `ping` (37) se eliminan y sus números quedan sin usar; `meminfo` está obsoleto.
- **Los programas son `.bapp`** en lugar de `.elf` (siguen siendo ELF por dentro). Una carpeta de app contiene `I686.BAPP`.
- **La nota del programa está hecha de entradas clave/valor**, con una versión de ABI propia y nombre, versión y requisitos opcionales; un programa que necesita una pantalla gráfica o SSE2 que la máquina no tiene lo dice en lugar de fallar.
- **`run` espera al programa** y Ctrl+C lo termina; `run <program> &` lo deja en segundo plano.
- **Los archivos grandes se abren mucho más rápido:** una lectura ya no recorre la cadena FAT desde el principio del archivo.
- `README.md` está reescrito para quien llega nuevo al proyecto; el índice técnico es `docs/README.md`.
- Las vulnerabilidades se informan mediante el reporte privado de vulnerabilidades de GitHub, y una corrección crítica se publica con código, tag e ISO juntos.

### Corregido
- Las llamadas al sistema devuelven códigos de error específicos donde devolvían -1 o `EIO` (disco lleno, archivo borrado o cerrado, tubería rota, nombre demasiado largo, argumento demasiado largo, valores erróneos de `gotoxy` o `pci_find`). Una ruta más larga que el límite se rechaza en lugar de recortarse, lo que podía actuar sobre otro archivo.
- Las llamadas de libnos que descartaban el resultado del kernel ahora lo devuelven.
- `exec_pipe` ya no deja abierta una copia de su entrada cuando falla a mitad de camino.
- El kernel copia el bloque de información del cargador de arranque antes de que empiece la paginación. GRUB puede dejarlo por encima de 8 MB, donde leer más tarde la línea de comandos terminaba en un fallo de página al arrancar.
- La prueba `uefi_boot` lee el menú de GRUB de un firmware con consola ancha (el OVMF de Fedora).

<!-- entry-sha256: 83d609bc4f96d763 -->
## [0.34.7] - 2026-12-26 - Corrección de seguridad [release-0.34]

Una sexta release de mantenimiento en la línea 0.34: una corrección de seguridad en el kernel, la misma que en 1.0.0-rc.7, sin cambios en la ABI de llamadas al sistema y sin funciones nuevas. Los programas compilados para 0.34 funcionan sin cambios. Todo el que esté en la 0.34.6 debería actualizar; los detalles de la corrección se publicarán más adelante en un aviso de seguridad.

### Cambiado
- `kernel/version.h` es `0.34.7`.

### Corregido
- Seguridad: una corrección en el kernel, en cómo se crea un proceso (detalles en un aviso posterior).

<!-- entry-sha256: ed4055695f835279 -->
## [0.34.6] - 2026-12-26 - Correcciones de seguridad [release-0.34]

Una quinta release de mantenimiento en la línea 0.34: correcciones de seguridad en el kernel traídas de 1.0.0-rc.5 y 1.0.0-rc.6, sin cambios en la ABI de llamadas al sistema y sin funciones nuevas. Los programas compilados para 0.34 funcionan sin cambios. Todo el que esté en la 0.34.5 debería actualizar; los detalles de las correcciones se publicarán más adelante en un aviso de seguridad.

### Cambiado
- `kernel/version.h` es `0.34.6`.
- Un `kill` espera mientras su objetivo está en `fork`, `exec`, una escritura de archivo completo, un listado de carpeta, `pipe`, una reserva de memoria o una operación del sistema de archivos, y lo termina en cuanto acaba la llamada. El `kill` de un proceso que todavía se está creando devuelve "no such process".
- El selftest tiene 53 pruebas.

### Corregido
- Seguridad: correcciones en el kernel, en cómo se crea y se termina un proceso, en sus archivos abiertos, en el bloqueo del disco, en el arranque de un programa nuevo y en la lectura de un archivo que se está reescribiendo (detalles en un aviso posterior).

<!-- entry-sha256: 1e605d66356a7b00 -->
## [0.34.5] - 2026-12-23 - Correcciones de seguridad [release-0.34]

Una cuarta release de mantenimiento en la línea 0.34: una corrección más en el código de entrada del kernel, sin cambios en la ABI de llamadas al sistema y sin funciones nuevas. Los programas compilados para 0.34 funcionan sin cambios. Todo el que esté en la 0.34.4 debería actualizar; los detalles de la corrección se publicarán más adelante en un aviso de seguridad.

### Cambiado
- `kernel/version.h` es `0.34.5`.

### Corregido
- Seguridad: una corrección en el código de entrada del kernel, en la parte añadida en la 0.34.4 (detalles en un aviso posterior).

<!-- entry-sha256: 0e526c22368cbc91 -->
## [0.34.4] - 2026-12-22 - Correcciones de seguridad [release-0.34]

Una tercera release de mantenimiento en la línea 0.34: correcciones de seguridad en el código de entrada del kernel y en condiciones de carrera entre procesos, traídas de la línea 1.0, sin cambios en la ABI de llamadas al sistema y sin funciones nuevas. Los programas compilados para 0.34 funcionan sin cambios. Todo el que esté en una release 0.34 anterior debería actualizar; los detalles de las correcciones se publicarán más adelante en un aviso de seguridad.

### Cambiado
- `kernel/version.h` es `0.34.4`; el selftest tiene 52 pruebas.
- La biblioteca de C tiene `nos_debug_syscall_dirty()` para pruebas: una llamada en bruto hecha con DS/ES nulos y el indicador de dirección activado.
- Banco de pruebas: el caso `fat32` espera hasta 600 s (antes 300 s) al selftest en el disco FAT32, que tarda unos 5 minutos en Bochs en un runner de CI.

### Corregido
- Seguridad: correcciones en el código de entrada del kernel y en condiciones de carrera entre procesos (detalles en un aviso posterior).
- Un hueco reservado para un proceso nuevo queda ligado a su creador desde el momento en que se toma.
- `disk_io` y `disk_format` vuelven a comprobar si hay un volumen montado una vez que tienen el disco.
- `fork()` copia la tabla de archivos y cuenta los extremos de las tuberías con las interrupciones desactivadas hasta que el hijo está listo.

<!-- entry-sha256: c741d6521b4acb10 -->
## [0.34.3] - 2026-12-22 - Correcciones de seguridad [release-0.34]

Una segunda release de mantenimiento en la línea 0.34: más correcciones de condiciones de carrera y de seguridad de memoria en el kernel traídas de la línea 1.0, sin cambios en la ABI de llamadas al sistema y sin funciones nuevas. Los programas compilados para 0.34 funcionan sin cambios. Los detalles de las correcciones se publicarán más adelante en un aviso de seguridad.

### Corregido
- `fork()` hace que el hijo pueda ejecutarse solo después de copiar sus archivos, así que el temporizador ya no puede ejecutar un hijo con la tabla de archivos del dueño anterior del hueco.
- Un programa matado dentro de una llamada de disco ya no deja el disco marcado como ocupado, y `kill` termina un proceso solo si su hueco todavía tiene el pid que buscó (cerrar los archivos de la víctima puede dormir, y mientras tanto el hueco puede reutilizarse).
- El hueco de un proceso se libera solo después de que los controladores de disco, sistema de archivos y tuberías hayan soltado sus punteros a él, así que un proceso nuevo no puede heredar el bloqueo o la entrada de espera de uno muerto.
- Una tubería con varios lectores o escritores los despierta a todos; un proceso que murió esperando una tubería ya no queda nombrado en ella.
- Desmapear una página de usuario borra su entrada en la tabla de páginas antes de que el marco vuelva a la reserva, con las interrupciones desactivadas; un descriptor de archivo vuelve a leer el primer clúster y el tamaño del archivo cuando otro descriptor lo reescribió o truncó, en lugar de seguir una cadena de clústeres liberada.
- La entrada de llamadas al sistema se ejecuta con las interrupciones desactivadas hasta que la llamada ha leído sus registros guardados, así que la llamada de otro proceso no puede sustituirlos entre medias.

### Cambiado
- `kernel/version.h` es `0.34.3`.
- Banco de pruebas: el caso `installer` espera hasta 600 s (antes 300 s) a la instalación y al selftest del sistema instalado, que tardan unos 5 minutos en Bochs en un runner de CI.

<!-- entry-sha256: ce64a84cdb13e3af -->
## [0.34.2] - 2026-12-21 - Correcciones de seguridad [release-0.34]

Una release de mantenimiento en la línea 0.34: correcciones de seguridad de memoria y de condiciones de carrera en el kernel traídas de la línea 1.0, sin cambios en la ABI de llamadas al sistema y sin funciones nuevas. Los programas compilados para 0.34 funcionan sin cambios. Todo el que esté en la 0.34.1 debería actualizar; los detalles de las correcciones se publicarán más adelante en un aviso de seguridad.

### Corregido
- Las llamadas de dibujo en el framebuffer recortan cada rectángulo y fila de píxeles con aritmética de 64 bits, así que una fila o un rectángulo que termina a la izquierda o por encima de la pantalla no dibuja nada, y un modo de framebuffer en el que el controlador no puede dibujar conserva la consola de texto.
- El asignador del heap del kernel mantiene coherente su lista de bloques cuando el temporizador cambia de proceso dentro de una llamada al sistema.
- Un volumen FAT con un sector de arranque dañado o malicioso (tamaños que desbordan 32 bits, un tamaño de clúster que no es potencia de dos) o una cadena FAT dañada (un enlace fuera del volumen, una cadena en bucle) se rechaza o termina la cadena, en lugar de leer o escribir fuera del volumen o de la FAT en caché; un tamaño de archivo cercano a 4 GB ya no hace que la longitud de lectura dé la vuelta. Una entrada del ramfs cuyo desplazamiento más tamaño dan la vuelta se trata como corrupta.
- El argumento de `exec()` se pasa al proceso nuevo en lugar de a través de una global del kernel, así que dos programas arrancados más o menos a la vez ya no pueden recibir el argumento del otro.
- Una pila de kernel es de 8 KB en lugar de 4 KB, que una cadena de llamadas profunda del sistema de archivos podía agotar.

### Cambiado
- `kernel/version.h` es `0.34.2`.
- El CI también se ejecuta en la rama de mantenimiento `release-0.34`, con el control de release.
- Banco de pruebas: el lector del menú UEFI acepta las posiciones de cursor de tres dígitos del OVMF de Fedora (el caso `uefi_boot` fallaba en un anfitrión que lo tuviera).

<!-- entry-sha256: ac404c4ff238c704 -->
## [0.34.1] - 2026-12-14 - Arranque UEFI

### Añadido
- Caso de prueba `uefi_boot`: cada entrada de GRUB arranca bajo firmware UEFI (OVMF) hasta una pantalla con texto. El banco de pruebas puede arrancar cualquier caso bajo UEFI (`Vm(uefi=True)`) y leer el menú UEFI de GRUB desde el puerto serie.

### Cambiado
- `tools/prev/` contiene la instantánea de v0.34.0, así que la entrada "previous release" de GRUB es v0.34.0.

### Corregido
- Pantalla negra después de GRUB en máquinas UEFI (visto con la 0.34.0 en un portátil real): las entradas de modo texto, Safe Mode y previous release pedían a GRUB el modo de texto VGA, que UEFI no tiene, así que el kernel escribía en una pantalla en la que no se veía nada. Bajo UEFI ahora conservan el framebuffer de GRUB y el kernel dibuja su consola de texto en él.
- Un framebuffer por encima de 4 GB, que el firmware UEFI de máquinas más nuevas puede entregar, se rechazaba y el kernel caía al modo de texto VGA (negro bajo UEFI). Ahora se mapea con páginas PSE-36 de 4 MB (`vmm_map_mmio64()`) cuando la CPU tiene PSE-36.
- Un ramfs grande que GRUB cargaba por encima de los primeros 8 MB (pasa bajo UEFI) hacía fallar el arranque con un fallo de página al montarlo. El kernel ahora lee el módulo a través del mapa directo de la RAM, o de la ventana de dispositivos más allá de él.

<!-- entry-sha256: f7e0f26b0271ce44 -->
## [0.34.0] - 2026-12-13 - Fase 34: El port de DOOM

### Añadido
- DOOM (docs/doom.md): `run doom`, el motor doomgeneric (GPL-2.0-or-later) con una capa de máquina de BooleOS escrita sobre libnos. No se incluyen datos del juego: pones tú `doom1.wad` o Freedoom. Nuevo caso `doom`; `portable_build` también compila el port para x86-64.
- Una biblioteca de C para programas (MIT): `<stdio.h>` con `FILE`, `<stdlib.h>` con `malloc`, `<string.h>`, `<ctype.h>`, `<errno.h>` y algunas más, en `libnosc.a`; `printf` admite `%f` (docs/sdk.md "The C library").
- Llamadas al sistema `SYS_MEM_RESERVE` (50): un bloque de memoria a ceros por programa, de hasta 64 MB, y `SYS_SLEEP` (51): detiene al que llama durante al menos N milisegundos. `nos_mem_reserve()` y `nos_sleep()` en libnos; ABI de llamadas al sistema 0.34.
- El selftest tiene 51 pruebas; `abicheck` ejercita las llamadas nuevas y la biblioteca de C, y su compilación 0.34 se guarda en `tools/compat/0.34/`.

### Cambiado
- Mientras un programa tiene la pantalla, solo ese programa lee el teclado; antes, el shell que había arrancado un programa gráfico con `run` también leía sus teclas.
- `tools/prev/` contiene la instantánea de v0.33.0, así que la entrada "previous release" de GRUB es v0.33.0.

### Corregido
- Un ramfs de más de unos 650 KB se corrompía al arrancar: GRUB lo cargaba justo después del kernel, bajo la IDT y el mapa de bits del asignador de páginas, que luego sobrescribía su final. La imagen del kernel ahora reclama la memoria hasta 4 MB, así que los módulos se cargan por encima.
- Banco de pruebas: Bochs podía abortar al arrancar ("buffer overflow detected" en su hilo mezclador de sonido, en anfitriones sin tarjeta de sonido), así que ahora recibe controladores de sonido ficticios; una pantalla que no cambia ya no hace que el driver se quede sin tiempo; las pruebas `safemode` y `prev_release` en Bochs ya no se pierden el menú de GRUB (Bochs puede agotar su cuenta atrás de 3 s entre dos lecturas de pantalla, así que estas dos arrancan una copia de la ISO cuyo menú espera una tecla, y dan 90 s para que aparezca); Bochs tiene 90 s para abrir su pantalla; la prueba `framebuffer` espera a que se dibuje el banner del fallo antes de comparar píxeles; la prueba `raster` pulsa Esc otra vez si `inputmon` descartó la primera mientras arrancaba; la prueba `installer` ya no escribe su siguiente comando mientras la instalación sigue imprimiendo; las VM de Bochs ahora arrancan de una en una hasta que cada pantalla está escuchando, porque dos que arrancaban a la vez podían tomar el mismo puerto RFB y una moría al arrancar (4 de los 100 arranques de `stability` en CI).

<!-- entry-sha256: 0e0add35b56357df -->
## [0.33.0] - 2026-12-13 - Fase 33: La suite de pruebas fuera de QEMU

La suite de pruebas automática también se ejecuta en Bochs, sin pantalla, además de en QEMU, y las primeras ejecuciones encontraron dos errores reales: una interrupción espuria que hacía caer el kernel y una pantalla negra en una tarjeta gráfica sin VBE. VirtualBox queda para más adelante: necesita virtualización por hardware que los anfitriones de prueba no tienen.

### Corregido
- **Una IRQ 7 o 15 espuria hacía caer el kernel.** El PIC 8259 levanta su línea de menor prioridad cuando una petición desaparece antes de que la CPU la reconozca; la IDT solo tenía puertas para las cinco líneas con controlador, así que una IRQ 7 espuria caía en una entrada vacía (#GP, código de error 0x13B). Ahora cada línea del PIC tiene un stub de entrada y una puerta (`arch/x86/isr.asm`, `arch/x86/idt.c`), y `irq_handler()` lee el registro en servicio del PIC: una 7 o 15 espuria se cuenta en `g_spurious_irqs` y no recibe EOI (una 15 espuria recibe solo el del maestro). Lo encontró el driver de Bochs, donde pasaba justo después de que se activara el mouse PS/2; un PC real puede hacer lo mismo. Nuevo caso `spurious_irq` (docs/arch.md "Spurious interrupts").
- **Pantalla negra en una VGA sin VBE.** El módulo de video `vga` de GRUB respondía a la petición de framebuffer 1024x768x32 del kernel con 640x480 en 16 colores; el kernel solo dibuja en un framebuffer de 24 o 32 bpp, así que caía al texto VGA en una tarjeta que estaba en modo gráfico, y solo el puerto serie mostraba algo. El menú de GRUB (`tools/grub.cfg.in`) y el `core.img` del sistema instalado ahora cargan los controladores de video de GRUB sin `vga`, así que un PC así se queda en modo texto y se ve la consola de texto. Lo encontró el driver de Bochs; `boot_ok` ahora exige el banner del shell en la pantalla.

### Añadido
- **La suite de pruebas en Bochs (Fase 33, docs/testing.md "Test drivers").** `tools/test/bochs_driver.py`: Bochs 2.7 con SeaBIOS y su VGA PCI sin VBE, COM1 a un archivo, las teclas como KeyEvents de RFB, la pantalla leída desde los píxeles RFB contra la fuente de la BIOS VGA y la memoria del invitado a través del depurador de Bochs. `run.py --driver bochs`, `make test DRIVER=bochs`, `make test-bochs`, `make test-stable DRIVER=bochs`. Lo que a Bochs le falta (AHCI, USB, QMP, el stub de gdb, captura de fotogramas) se reporta como SKIP con un motivo, nunca como PASS; un caso puede indicar en qué drivers se ejecuta (`DRIVERS`). `--driver virtualbox` se reporta como SKIP: VirtualBox necesita VT-x o AMD-V, que los anfitriones de prueba no tienen.
- Job de CI `bochs`: `make test` en Bochs en todas las ramas, `make test-stable DRIVER=bochs` en `stable`.
- Caso `driver_check`: un kernel Multiboot2 diminuto (`tools/test/drivercheck/`) demuestra en cada driver que el puerto serie, la pantalla y las teclas funcionan, que un triple fallo se reporta como fallo y que un kernel mudo hace que una espera se quede sin tiempo.
- `tools/compat/0.33/`: el `abicheck` de esta release, que el caso `compat` ejecuta en todos los kernels posteriores.

### Cambiado
- `kernel/version.h` es `0.33.0`, fase 33. La ABI de programas se queda en 0.32: no cambió ninguna llamada al sistema.
- El banco de pruebas: una VM cuyo proceso ha desaparecido o cuyo QEMU reporta un estado muerto (`query-status`) hace fallar la espera al momento en lugar de agotar el tiempo; `fat32` e `installer` ponen su disco en AHCI donde el driver lo tiene y en IDE si no; `stability` hace 100 arranques sin USB en Bochs; `prev_release` es un SKIP en Bochs mientras `tools/prev/` contenga una release anterior a la 0.33.0, ya que esos kernels tienen la caída por la IRQ 7 espuria. Bochs se ejecuta con `clock: sync=slowdown`, así que un runner de CI lento ya no deja que la cuenta atrás de GRUB termine antes de que se lea el menú, y un Bochs que muere al arrancar muestra el final de su registro en el fallo.
- El mensaje de arranque de la IDT ahora dice `[3] IRQ gates (32-47)`.
- `tools/prev/` contiene la instantánea de v0.32.0 (kernel y ramfs compilados desde el árbol `v0.32.0` en un worktree limpio), así que la entrada "previous release" de GRUB de la siguiente versión es v0.32.0.

<!-- entry-sha256: 5e22976e565662a6 -->
## [0.32.0] - 2026-12-12 - Fase 32: FAT32 y un instalador

El controlador FAT lee y escribe FAT32 además de FAT16, encuentra su volumen dentro de una partición MBR, y un instalador pone BooleOS en un disco vacío que después arranca solo, con GRUB y sin ISO.

### Añadido
- **FAT32 (Fase 32-A, `docs/filesystem.md`).** El controlador FAT (`kernel/fs/fat16.c`, se mantiene el nombre) monta FAT16 y FAT32, elegidos por el número de clústeres como dice la especificación FAT: entradas FAT de 28 bits, la carpeta raíz como una cadena de clústeres que crece cuando se llena, la mitad alta del primer clúster en las entradas de carpeta, el recuento de libres y la pista del siguiente libre de FSInfo mantenidos al día, y solo se escriben de vuelta los sectores de la FAT que cambiaron (antes, cada vaciado escribía la FAT entera en todas las copias). En FAT32 el sector de configuración de arranque se mueve al sector 2, porque el sector 1 es FSInfo. `tools/make_disk.sh` crea un disco FAT32 de 64 MB y uno disperso de 3 GB; el nuevo caso `fat32` ejecuta el selftest en FAT32, hace crecer la raíz, revisa la imagen con `fsck.vfat` y monta el volumen de 3 GB. Los discos FAT16 funcionan como antes.
- **Discos particionados (Fase 32-B, primer paso).** `kernel/fs/volume.c` encuentra el volumen FAT: en el sector 0 como antes (un "superfloppy"), o, cuando el sector 0 es un MBR, en la primera partición FAT de su tabla (tipos 0x04, 0x06, 0x0E, 0x0B, 0x0C) cuyo primer sector sea un sector de arranque FAT. El controlador FAT, el sector de configuración de arranque y la pantalla de disco de Safe Mode cuentan desde ese inicio. `tools/make_disk.sh` crea un disco `fat32-mbr` (una partición FAT32 en el sector 2048, como la que hará el instalador), y el caso `fat32` lo arranca en AHCI, revisa el archivo que escribe con mtools y `fsck.vfat`, y comprueba que el MBR y el hueco antes de la partición no se tocan.
- **El instalador (Fase 32-B, `docs/install.md`).** `run install` en la ISO pone BooleOS en un disco vacío: el `boot.img` de GRUB en el MBR con una partición FAT32 activa desde el sector 2048, el `core.img` de GRUB (generado al compilar con `grub-mkimage`) en el hueco anterior, y luego el kernel, la imagen ramfs y el menú de GRUB en el volumen nuevo; después el disco arranca solo, sin ISO. Rechaza un disco con un volumen montado o con datos en el sector 0 (`--force` borra el segundo caso). Llamadas al sistema nuevas de la 46 a la 49 (`SYS_DISK_INFO`, `SYS_DISK_IO`, `SYS_DISK_FORMAT`, `SYS_BOOT_IMAGE`) con envoltorios en libnos y estructuras de 64 bits en `kernel/disk_api.h`; el propio kernel formatea FAT32 (`kernel/fs/fat_format.c`). Nuevo caso `installer`: instala en un disco AHCI vacío, lo revisa con `fsck.vfat` y mtools, lo arranca sin CD y ejecuta el selftest allí. El selftest tiene 49 pruebas: la nueva comprueba `disk_info` y que la E/S en bruto y el formateo se rechazan mientras el volumen está montado.
- `tools/compat/0.32/`: el `abicheck` de esta release, que el caso `compat` ejecuta en todos los kernels posteriores.

### Cambiado
- `kernel/version.h` es `0.32.0`, fase 32. La ABI de programas en `kernel/abi_note.h` es 0.32, por las llamadas al sistema 46 a 49.
- `tools/prev/` contiene la instantánea de v0.31.0 (kernel y ramfs compilados desde el árbol `v0.31.0` en un worktree limpio), así que la entrada "previous release" de GRUB de la 0.32.0 es v0.31.0.
- Los Makefiles del kernel y de `user/` rastrean las dependencias de cabeceras (`-MMD -MP`): cambiar una cabecera como `kernel/abi_note.h` ahora recompila todos los objetos que la incluyen. Antes, una compilación incremental conservaba objetos viejos (un kernel todavía en la ABI antigua con programas en la nueva se negaba a arrancar el shell); `make test` y `make test-stable` no se veían afectados, ya que compilan desde cero.
- El SDK se llama Anode (`docs/sdk.md`, `README.md`); `ROADMAP.md` planea moverlo a un repositorio propio después de la 1.0, como un paquete con el compilador cruzado, libnos y Balun.
- `ROADMAP.md`: nueva Fase 35 entre el port de DOOM y la 1.0: una revisión completa de cada llamada al sistema y estructura antes de congelar la ABI (reglas R1 a R13, errores, indicadores, tamaños, preparación para 64 bits, nombres, documentación), corregir lo que mostró DOOM, la congelación con los programas `compat` de la 1.0 como la suite que todas las 1.x pasan, una guía para escribir apps y una versión candidata (`v1.0.0-rc.N`) que el dueño prueba con DOOM antes de etiquetar `v1.0.0`. `docs/compatibility.md` sigue lo mismo.
- `ROADMAP.md`: nueva subfase 34-A0, la biblioteca de C que necesita el motor de DOOM (stdio sobre archivos, string, ctype, stdlib, `malloc` sobre la reserva de 34-B, un sleep), con la lista tomada del código del motor; la base del motor es doomgeneric; la línea que decía que el motor no necesita `malloc` se corrige.

### Corregido
- La prueba 47 del selftest (estado inicial) leía EFLAGS con `__builtin_ia32_readeflags_u32()`, que algunas compilaciones de GCC 13 (GCC 13.3 de Ubuntu 24.04 con `-O2`, encontrado por el hilo de Balun) convierten en un `pop` a una posición relativa a `esp` a 4 bytes de donde la prueba lo lee después, así que la prueba fallaba con un kernel correcto. Ahora llama a la nueva función auxiliar de libnos `nos_debug_flags()`, cuyo código máquina está en `user/lib/arch/<arch>/nos_arch.h` y devuelve el valor en un registro. El i686-elf GCC 13.2 que compila las releases no estaba afectado.

<!-- entry-sha256: e2996da84bd16f52 -->
## [0.31.0] - 2026-12-12 - Fase 31: Pulido general

Los programas pueden usar coma flotante, arrancan en un estado conocido con sus argumentos y pueden hacer seek en un archivo, algo que necesita el port de DOOM. El shell gana los comandos de archivos que le faltaban y errores más claros, un mouse PS/2 funciona junto al USB, y `exec()` ya no le pierde la pista a un programa que termina enseguida.

### Añadido

- Coma flotante para programas (Fase 31, docs/scheduler.md "Floating point"): el kernel activa la unidad x87 (y SSE donde la CPU la tiene) al arrancar y guarda los registros de cada proceso en cada cambio. Los programas y el SDK ya no se compilan con `-mno-sse -mno-mmx -mno-80387`; `float` y `double` usan x87 por defecto, `-msse2 -mfpmath=sse` para SSE.
- `argc`, `argv` y un `envp` vacío en la pila de un programa nuevo, como si se hubiera llamado a `_start(int argc, char **argv, char **envp)` (docs/sdk.md "Starting a program"). `void _start(void)` sigue funcionando. `run prog a b` pasa las palabras que siguen al nombre del programa.
- `SYS_SEEK` (45), `nos_seek()` en libnos: mueve la posición de un archivo abierto, con el desplazamiento como un `int64_t` en memoria de usuario; `NOS_ESPIPE` (29) para una tubería o la pantalla. `kernel/file_seek.h` tiene `NOS_SEEK_SET`, `NOS_SEEK_CUR`, `NOS_SEEK_END`.
- Comandos de shell `rm`, `rmdir`, `cp` y `mv` (docs/shell.md "File commands and error messages"). `cp` se niega a copiar un archivo sobre sí mismo o sobre un archivo en uso; `mv` copia y luego borra el origen, y conserva el origen si ese borrado falla.
- `[BOOT] Kernel ready in N ms` antes de que arranque el shell, contado desde que arranca el temporizador; `boot_ok` lo anota junto al tiempo real del anfitrión (solo información, sin umbral).
- Caso del banco de pruebas `shell_files`: los nuevos comandos de archivos, un `echo` largo y una línea de 300 caracteres.
- Mouse PS/2 (`kernel/drivers/ps2_mouse.c`, docs/input.md): el segundo puerto del i8042 en la IRQ 12, paquetes estándar de 3 bytes, que alimentan a Deflection con el id de dispositivo 2 (`INPUT_DEV_PS2_MOUSE`), así que Raster y `SYS_INPUT_EVENT` lo leen como al mouse USB. El registro de arranque dice `[MOUSE] PS/2 mouse... OK` o `none`. v86, que ejecuta el Try It del sitio, solo tiene mouse PS/2.
- Varios comandos de shell en una línea con `;` (docs/shell.md).
- Caso del banco de pruebas `ps2_mouse`: un arranque sin USB, movimientos de mouse, un clic izquierdo y uno derecho y una tecla pulsada entre medias, leídos a través de `inputmon`.
- `tools/compat/0.31/`: el `abicheck` de esta release, que el caso `compat` ejecuta en todos los kernels posteriores.
- Pruebas 46 (la coma flotante sobrevive a un cambio de proceso), 47 (estado inicial y argc/argv) y 48 (seek) del selftest; 48 pruebas en total.

### Cambiado

- `kernel/version.h` es `0.31.0`, fase 31. La ABI de programas en `kernel/abi_note.h` es 0.31, por `SYS_SEEK`.
- `tools/prev/` contiene la instantánea de v0.30.0 (kernel y ramfs compilados desde el árbol `v0.30.0` en un worktree limpio), así que la entrada "previous release" de GRUB de la 0.31.0 es v0.30.0.
- Un programa arranca con EFLAGS 0x202 y `eax`, `ebx`, `ecx`, `edx`, `esi`, `edi`, `ebp` a cero, en lugar de los indicadores del kernel y los registros sobrantes (docs/compatibility.md R11).
- Los mensajes de error del shell dicen qué salió mal en una sola frase sencilla, cada uno empezando por el nombre del comando (`kill: no such process`, `shell: command not found: x`).

### Corregido

- Reescribir un archivo abierto dejaba su descriptor apuntando a los clústeres antiguos y liberados del archivo: `vfs_write_all` ahora actualiza el primer clúster y el tamaño del descriptor.
- El argumento de `SYS_GETARG` era una sola global que el siguiente `exec()` sobrescribía, así que un programa que preguntaba tarde podía recibir el argumento de otro programa. Ahora cada proceso guarda su propia copia.
- `exec()` podía devolver 0 para un programa que sí arrancó: un programa corto podía ejecutarse, salir y liberar su hueco antes de que el kernel leyera su pid, y la escritura del grupo de foco caía entonces sobre el siguiente usuario del hueco. El programa ahora se crea bloqueado y solo pasa a listo después de leer su pid; `exec_pipe()` y el lanzador de la tecla Super hacen lo mismo.

<!-- entry-sha256: 73079f4311ae451b -->
## [0.30.0] - 2026-12-12 - Fase 30: Segunda pasada de correcciones de auditoría

Un fallo en un programa ahora termina solo ese programa, dos programas que escriben archivos a la vez ya no pueden corromper el disco, y el kernel declara sus suposiciones sobre la máquina para que se pueda portar. Una tecla pulsada mientras la máquina arranca ya no deja el teclado muerto.

### Añadido
- Prueba 44 del selftest, "un fallo en un programa termina solo ese programa", y 45, "dos procesos escribiendo archivos a la vez no los mezclan" (45 pruebas).
- `portable_build` también revisa cada archivo C del kernel para x86-64 con las advertencias de R8 como errores (`-fsyntax-only`, cabeceras de arch x86; todavía no hay `arch/x86_64`).
- Caso de prueba `kbd_early`: detiene la CPU antes del reinicio del PIC con el stub de gdb de QEMU (un cliente pequeño en `tools/test/qemu_driver.py`, sin necesitar gdb), pone el byte de una tecla en la controladora PS/2 y comprueba que el teclado sigue funcionando (docs/testing.md).
- `tools/compat/0.30/`: el `abicheck` de esta release, que el caso `compat` ejecuta en todos los kernels posteriores.
- `include/arch/page.h` (`ARCH_PAGE_SIZE`, 4096 en x86) y las funciones de barrera `cpu_wmb()`, `cpu_rmb()` y `cpu_mb()` en `include/arch/cpu.h`.

### Cambiado
- `kernel/version.h` es `0.30.0`, fase 30.
- `tools/prev/` contiene la instantánea de v0.29.0 (kernel y ramfs compilados desde el árbol `v0.29.0` en un worktree limpio), así que la entrada "previous release" de GRUB de la 0.30.0 es v0.29.0.
- **Un fallo en un programa ya no detiene la máquina** (Fase 30): un error de división, una dirección errónea, un fallo de protección o cualquier otra excepción lanzada en ring 3 termina solo ese programa. Sus archivos se cierran, sus hijos se recogen, quien lo esperaba se despierta, y el registro serie y la pantalla reciben `[FAULT] stopped NAME (pid N): <exception> at 0x..., address 0x...`. El shell de arranque es la excepción: nada lo reiniciaría, así que un fallo ahí sigue llevando el proceso de caída a Safe Mode, que es lo que prueba el comando `crash` del shell. Un NMI, un doble fallo o una comprobación de máquina siguen deteniendo la máquina ocurran donde ocurran.
- **FAT16 hace una operación a la vez** (Fase 30): cada llamada FAT16 pública toma un bloqueo para toda la operación, no solo por sector, así que dos programas que escriben archivos a la vez ya no pueden elegir el mismo clúster libre o la misma entrada de carpeta. El bloqueo duerme en lugar de girar, es recursivo y se libera si su dueño muere teniéndolo; antes de que corra el planificador (arranque, Safe Mode) no se toma.
- **Suposiciones de máquina en el kernel** (docs/compatibility.md R8): el tamaño de página sale de `PAGE_SIZE` en todas partes en lugar de `0x1000`/`0xFFF`; los controladores AHCI, xHCI y e1000 ponen una barrera de escritura antes de avisar al dispositivo y una barrera de lectura después de leer lo que escribió; los manejadores de llamadas al sistema guardan las direcciones de usuario como `uaddr_t` (del tamaño de un puntero) y las direcciones MMIO como `uintptr_t`; `arch_enter_user()` recibe `uintptr_t`. Los sitios donde un controlador depende del mapa 1:1 de la memoria baja del i686 lo dicen en un comentario.
- El ramfs lee su número de entradas byte a byte, y no conserva ningún ramfs si la imagen no está alineada a 4 bytes o su tabla pasa del final. `ramfs_count()` y `ramfs_entry()` sustituyen a la lectura de la tabla a través de `ramfs_base` desde fuera de `ramfs.c`.

### Corregido
- **Una tecla pulsada mientras el kernel arranca ya no mata el teclado** (encontrado en la página "Try BooleOS" del sitio): Enter para salir del menú de GRUB, soltado mientras el kernel configuraba sus interrupciones, dejaba su byte en la controladora PS/2 y el reinicio del PIC perdía su IRQ1, así que el teclado se quedaba mudo hasta reiniciar en v86 y en PCs reales. `keyboard_init()` ahora descarta esos bytes (la pantalla de arranque dice cuántos, en una línea `[KB]`) y el manejador de IRQ1 ignora una interrupción sin nada que leer.
- `kmalloc()` redondeaba los tamaños con `& ~3U`, que solo tiene 32 bits de ancho: en una compilación de 64 bits habría recortado todos los tamaños. Ahora los tamaños se redondean al tamaño de un puntero (4 bytes en i686, así que aquí no cambia nada).
- `release_checklist` comparaba la primera línea de un `ABICHECK.out` guardado con el número de release; ahora la compara con la ABI de programas de `kernel/abi_note.h`, que la 0.30 deja en 0.29 (no cambió ninguna llamada al sistema).
- La condición de carrera de FAT16 documentada desde la 0.22 (dos procesos escribiendo el mismo sector de carpeta) se cierra con el bloqueo de arriba.

<!-- entry-sha256: 2c787f3f8c77b35f -->
## [0.29.0] - 2026-12-12 - Fase 29: Compatibilidad de llamadas al sistema

Los programas tienen códigos de error con nombre, un reloj que no da la vuelta y llamadas que rechazan lo que no conocen. A partir de ahora cada release guarda un programa de prueba que los kernels posteriores deben seguir ejecutando sin cambios, y una app puede distribuir una compilación por arquitectura en una sola carpeta.

### Añadido
- Códigos de error (Fase 29, docs/compatibility.md R6): `kernel/nos_errno.h` los nombra con los números de Linux (`NOS_ENOENT` 2, `NOS_EBADF` 9, `NOS_EINVAL` 22, ...), y una llamada al sistema que falla ahora devuelve el código negativo que dice por qué, en lugar de un -1 sin más. `docs/syscalls.md` tiene una sección "Errors" con lo que significa aquí cada código. Un programa que comprueba `< 0` sigue funcionando; uno que comprueba `== -1` ya no ve la mayoría de los fallos.
- `SYS_CLOCK` (43): el tiempo desde el arranque en nanosegundos, como un `uint64_t` que pasa el programa (R4). El id del reloj de tiempo real está reservado y devuelve `-ENODEV` hasta que haya un controlador de RTC. El kernel lleva un contador de ticks de 64 bits, así que el reloj no da la vuelta a los 497 días como `SYS_UPTIME`.
- `SYS_ICMP_ECHO` (44): `SYS_PING` con el tiempo límite en milisegundos, el viaje de ida y vuelta en nanosegundos, un campo de tamaño en `nos_echo_t` (R5) y códigos de error. El `ping` del shell lo usa; su salida es la misma.
- libnos: `nos_clock()` y `nos_icmp_echo()`. `nos_setcolor()` y `nos_set_raw_mode()` ahora devuelven el resultado del kernel.
- Prueba 43 del selftest, "códigos de error y el reloj en nanosegundos" (43 pruebas). El caso `ahci_disk` lee el total esperado del caso `selftest` en lugar de un número fijo.
- `docs/syscalls.md` tiene columnas *since* y *status* (R12), y `release_checklist` las comprueba: cada llamada tiene ambas, *since* no es posterior a la release y nada es `stable` antes de la 1.0.
- **Prueba de compatibilidad binaria** (caso `compat` de `make test`, la comprobación detrás de la promesa de la 1.0): `tools/compat/X.Y/` guarda programas compilados de releases anteriores con las líneas que cada uno debe imprimir (`*.out`, una expresión regular por línea), y el caso ejecuta todos en el kernel actual. Empieza con el `hello` del SDK de la 0.27 (compilado antes de que los programas llevaran la nota de ABI) y de la 0.28. Cada release desde la 0.29 añade `ABICHECK.ELF`, compilado por el nuevo `user/abicheck.c`: llama a las llamadas de procesos, archivos, tuberías y reloj e imprime los códigos de error que recibe, así que un cambio en cualquiera de ellos en un kernel posterior hace fallar la compilación. `release_checklist` comprueba que los archivos `ABICHECK` de la propia release estén. El formato está en `tools/compat/README.md`.
- `docs/syscalls.md` se divide: la lista de llamadas, sus argumentos y resultados es la misma en todas las arquitecturas, y la sección "x86 32-bit binding" dice cómo entra un programa en el kernel ahí (`int 0x80`, registros). También dice qué llamadas imprimen texto pensado para personas (`SYS_PS`, `SYS_READDIR`, `SYS_PCI_LIST`, `SYS_USB_LIST`) y no son un formato para analizar (R11).

### Cambiado
- `kernel/version.h` es `0.29.0`, fase 29.
- La ABI de programas es 0.29 (`kernel/abi_note.h`), ya que la cambiaron los valores de error y dos llamadas nuevas. Un programa 0.28 todavía carga (política previa a la 1.0, R10).
- `SYS_UPTIME` y `SYS_PING` están obsoletas: siguen funcionando sin cambios hasta que la 1.0 las elimine. `fetch` y `sdk/hello.c` leen la hora con `nos_clock()`.
- `SYS_SET_RAW_MODE` solo admite 0 y 1, y `SYS_SETCOLOR` solo colores de 0 a 15; cualquier otra cosa da `-EINVAL` (R5).
- **Apps con más de una arquitectura** (`docs/compatibility.md`): una app puede ser una carpeta `NAME.APP` con un ELF por arquitectura (hoy `I686.ELF`) y un `MANIFEST` `key=value` (nombre, versión, arquitecturas, abi). `run name.app` carga el archivo para esta máquina; una app sin compilación para ella falla con `-ENOEXEC` y lo dice. El kernel no lee nada del manifiesto: decide la nota de ABI del ELF, como en cualquier programa. `tools/mkapp.py` crea la carpeta; caso `app_dir` de `make test`. El banco de pruebas ahora puede poner archivos en carpetas del disco de prueba.
- `CLAUDE.md`: dos elementos de la Definition of Done: una release desde la 0.29 guarda sus archivos `ABICHECK`, y una llamada al sistema nueva recibe *since*/*status* en `docs/syscalls.md` y códigos de error con nombre.
- Los programas de usuario y los ejemplos del SDK enlazan libgcc (`-lgcc`), las funciones auxiliares de enteros del compilador para la división de 64 bits en una CPU de 32 bits. Antes, un programa que dividía un `uint64_t` no enlazaba.
- `tools/prev/` contiene la instantánea de v0.28.0 (kernel y ramfs compilados desde el tag `v0.28.0` en un worktree limpio), así que la entrada "previous release" de GRUB de la siguiente versión es v0.28.0.
- El CI tiene un segundo job, `newest-gcc`: `source_rules` y `portable_build` con la versión más nueva de GCC (`gcc:latest`), así que una advertencia que solo da un compilador más nuevo también falla en CI (docs/testing.md, "CI").

### Corregido
- `edit` construía una línea de 32 espacios en un `char[32]` sin sitio para el 0 de la cadena. GCC 15 y posteriores avisan de ello (`-Wunterminated-string-initialization`), así que `portable_build` fallaba en una máquina con GCC 16 mientras el compilador más antiguo del CI pasaba. El array ahora tiene sitio para el 0, y `source_rules` falla en cualquier array de `char` que una cadena llene exactamente.

<!-- entry-sha256: b93c6851ffe7fe13 -->
## [0.28.0] - 2026-12-12 - Fase 28: Framebuffer y la interfaz gráfica Raster

BooleOS arranca por defecto en un lanzador gráfico. La consola dibuja en el framebuffer con la fuente propia de BooleOS, Raster muestra los programas como mosaicos que abres con el teclado o el mouse, y la tecla Windows abre Raster desde cualquier sitio. Los programas ahora llevan la versión de ABI para la que se compilaron, y el código sigue reglas que lo mantienen portable a las arquitecturas previstas después de la 1.0.

### Cambiado
- `kernel/version.h` es `0.28.0`, fase 28.
- `tools/prev/` contiene la instantánea de v0.27.0 (kernel y ramfs compilados desde el tag `v0.27.0` en un worktree limpio), así que la entrada "previous release" de GRUB de la siguiente versión es v0.27.0.
- **Las llamadas al sistema rechazan lo que no conocen** (`docs/compatibility.md` R5): `SYS_INPUT_EVENT` devuelve -1 ante un bit de indicador desconocido, `SYS_FB_TAKE` solo admite 0 o 1, y `SYS_FB_BLIT` comprueba el nuevo campo `reserved` de `fb_rect_t` (ahora 24 bytes). Un número de llamada desconocido se registra solo en el puerto serie; antes también imprimía una línea en la pantalla, así que cualquier programa podía escribir ahí a través de él.
- El kernel, los programas y el SDK se compilan con `-mno-sse -mno-mmx -mno-80387`: el kernel todavía no guarda los registros de la FPU entre procesos (Fase 31), así que la coma flotante es un error de compilación en lugar de corrupción silenciosa.
- `portable_build` también compila con `-funsigned-char`, `-Wcast-align=strict` y las advertencias de casts de tamaño de puntero como errores.
- Los casos de prueba eligen las entradas de GRUB por título (`grub_boot()` en `tools/test/qemu_driver.py`), nunca por posición, ya que el menú difiere entre las compilaciones nightly, stable y snapshot.
- `sdk/Makefile` y `user/Makefile` admiten `ARCH` (`x86`) y añaden `user/lib/arch/$(ARCH)` a la ruta de inclusión.
- El CI en `nightly` y `current` ejecuta los casos de prueba como tres jobs en paralelo (`make test SHARD=k/3`, grupos equilibrados por el `COST` de cada caso), unos 3.5 minutos en lugar de 7; cada caso sigue ejecutándose una vez. El control de release en `stable` no cambia.
- `run` dice "could not start the program (reason above)" en lugar de "program not found" cuando falla `exec()`, ya que la línea del kernel de encima ya nombra el motivo.
- Las líneas de arranque y de `exec` imprimían direcciones como `0x0x...` (el mensaje y `console_put_hex()` añadían `0x` los dos); ahora `0x...` una sola vez.

### Añadido
- `docs/compatibility.md`: el plan de compatibilidad a largo plazo. Lo que la ABI promete desde la 1.0 (la interfaz de llamadas al sistema del kernel, ya que libnos se enlaza estáticamente), trece reglas que se aplican desde ahora con la comprobación que hace cumplir cada una (estructuras de disposición fija, tiempo y desplazamientos de 64 bits, rechazo de indicadores desconocidos, llamadas solo a través de libnos, una compilación de CI para una segunda arquitectura), el trabajo que hace cada fase hasta la 1.0, el plan de ports posterior a la 1.0, con qué tropezaron otros sistemas y lo que no se va a soportar. Enlazado desde `README.md` y la Fase 29 en `ROADMAP.md`.
- **Cathode, una consola de framebuffer (Fase 28-A).** GRUB ahora configura un framebuffer lineal de 1024x768x32 (una etiqueta Multiboot2 opcional, así que una máquina sin él arranca en modo texto como antes) y `kernel/drivers/cathode.c` dibuja en él: píxeles, rectángulos y glifos de la fuente 5x8 propia de BooleOS (`tools/font/booleos-5x8.txt`, convertida en `kernel/drivers/font_data.c` por `tools/gen_font.py`). La consola de 80x25 se dibuja en él a escala 2 con la paleta VGA, centrada, así que todo lo que se imprimía antes se ve igual. El framebuffer se mapea en la ventana MMIO del kernel después de la paginación. Nueva entrada de GRUB `BooleOS (text mode)`; Safe Mode y la entrada de la release anterior se quedan en modo texto. Detalles en `docs/graphics.md`.
- **Raster, el lanzador gráfico (Fase 28-B).** `raster` en el shell: una cuadrícula de mosaicos que se eligen con las flechas y Enter o con el mouse USB. Un mosaico ejecuta su programa en la consola y vuelve tras una tecla. Los mosaicos salen de `raster.apps` en el ramfs y de `/apps.txt` en el disco (`program|label|description`, hasta 64), así que un programa nuevo aparece añadiendo una línea; la cuadrícula se ajusta a la pantalla y se reparte en páginas con PgUp/PgDn, Home/End y los botones `<` `>` cuando hay más mosaicos de los que caben.
- `SYS_FB_INFO` (40), `SYS_FB_TAKE` (41) y `SYS_FB_BLIT` (42): un programa lee el tamaño de la pantalla, le quita la pantalla a la consola y copia píxeles en ella. Un proceso que sale devuelve la pantalla. Envoltorios de libnos `nos_fb_info()`, `nos_fb_take()`, `nos_fb_blit()`.
- El manejador de fallos recupera la pantalla antes de imprimir, así que el texto del fallo se ve encima de la imagen de un programa. `crash fb` en el shell lo prueba.
- **Reglas de portabilidad para programas (Fase 28-C, `docs/compatibility.md`).** Los programas llegan al kernel solo a través de libnos; la instrucción que entra en el kernel y el resto del código máquina que necesita libnos viven en `user/lib/arch/x86/nos_arch.h`. `nos_syscall()` y `nos_debug_fault()` sustituyen al ensamblador en línea que tenían `selftest` y el comando `crash` del shell. Las estructuras de la ABI (`input_event_t`, `fb_info_t`, `fb_rect_t`) tienen sus tamaños y desplazamientos comprobados al compilar (`kernel/abi.h`). `CLAUDE.md` tiene las reglas.
- Casos de prueba `framebuffer` (cada celda de la consola comparada con los píxeles de la pantalla, `crash fb`, la entrada de modo texto), `raster` (teclas y el mouse USB en Raster, comprobados en los píxeles, más 27 mosaicos en tres páginas desde un `/apps.txt`) y `portable_build` (libnos, todos los programas y los ejemplos del SDK compilados para x86-64 con `-Werror`, sin QEMU). `source_rules` también falla ante ensamblador en `user/` o `sdk/` fuera de `user/lib/arch/`, y ante un `font_data.c` que no coincida con el archivo de la fuente.
- El driver de pruebas lee la pantalla del framebuffer además de en modo texto.
- Prueba 42 del selftest: se rechazan los bits de indicador desconocidos y un campo reservado distinto de cero (42 pruebas en total).
- **Nota de ABI de BooleOS en cada programa** (docs/compatibility.md R10): libnos añade una nota ELF de 28 bytes (`PT_NOTE`, propietario `BooleOS`) con la versión de ABI para la que se compiló el programa (`kernel/abi_note.h`, 0.28). `exec()` la lee antes de cargar: un programa compilado para una ABI más nueva se rechaza con "this program needs BooleOS X.Y or later"; uno sin nota o con una nota más antigua todavía se ejecuta, con una advertencia solo en el registro serie. Desde la 1.0 la nota es obligatoria y los programas compilados antes de la 1.0 se rechazan con "recompile it".
- Caso de prueba `abi_note` (una copia marcada 255.0 se rechaza, una copia sin nota se ejecuta); `elf_load` comprueba que cada programa compilado lleve la nota actual y ejecuta la política sobre notas hechas a mano.
- **La tecla Super (Windows)** abre Raster desde cualquier sitio: en el prompt del shell, sobre un programa arrancado desde el shell o sobre un programa arrancado desde Raster. El programa de debajo espera y conserva su sitio (el shell mantiene una línea a medio escribir), y no recibe ninguna de las teclas escritas en Raster. Super dentro de Raster lo cierra. Nuevo `kernel/launcher.c`, docs/input.md "Super key", caso de prueba `super_key`.
- El texto que un programa escribe en la consola mientras es dueño del framebuffer va solo al registro serie, así que ya no aparece en la consola cuando la consola vuelve.
- ROADMAP: las ventanas y Alt+Tab pasan a "After 1.0: windows".
- **Menú de arranque:** la entrada por defecto arranca con `gui` y el shell abre Raster antes de su primer prompt (Esc, Super o el mosaico de salida dan el prompt). "BooleOS (GUI debug)" (solo compilaciones nightly) sustituye a "serial debug mode": detalle serie `debug`, el shell, sin Raster. "BooleOS (text mode)" es el shell de texto VGA.
- El submenú Reboot de Safe Mode: "3. GUI debug (reset boot failure counter)" escribe una clave de un solo uso `next_boot=guidebug`; el siguiente arranque es un arranque GUI debug (`[BOOT] GUI debug (asked for in Safe Mode)`), y el de después es normal. docs/safemode.md "Boot menu", caso de prueba `boot_menu`.

### Corregido
- El contador de fallos de arranque solo volvía a 0 con la primera lectura de teclado en el fd 0. Con la entrada por defecto abriendo Raster, que lee eventos de entrada, un arranque que se quedaba en Raster contaba como arranque fallido, y tres de ellos habrían mandado el siguiente arranque a Safe Mode. Ahora la primera lectura de evento de entrada también cuenta (`boot_menu` comprueba el contador con Raster abierto).
- El driver de pruebas podía leer el menú de GRUB mientras GRUB todavía lo estaba dibujando (una entrada cortada en "(previous rel"); ahora espera a la línea de la cuenta atrás, que se dibuja al final.
- Las entradas de arranque `BooleOS (text mode)` y Safe Mode salían en el framebuffer: el cargador multiboot2 de GRUB fijaba el modo gráfico a partir de la petición de framebuffer del kernel después de `gfxpayload=text`. `gfxpayload=text` ahora va después de las líneas `multiboot2` y `module2`.

<!-- entry-sha256: 0ed9500109020fb2 -->
## [0.27.0] - 2026-12-12 - Fase 27: Memoria del kernel y arch/x86

El kernel ahora puede usar memoria por encima de 8 MB y ejecutar programas de hasta 16 MB, y el código específico de x86 vive en su propia carpeta, listo para otras arquitecturas después de la 1.0.

### Añadido
- **Memoria del kernel por encima de 8 MB (Fase 27-A).** El kernel ahora tiene un mapa directo de la RAM física en `0xC0000000` (páginas de 4 MB, hasta 512 MB), un heap de 64 MB en `0xE0000000` y una ventana MMIO en `0xE4000000` (`vmm_map_mmio()`). El PMM gestiona hasta 512 MB y reparte primero los marcos altos; `pmm_alloc_page_low()` da marcos por debajo de 16 MB para los controladores que los necesitan (los anillos de e1000). La tabla del espacio de direcciones está en `docs/memory.md`.
- `exec()` admite programas de hasta 16 MB (se detenía en 192 KB). Caso de prueba `bigprog`: un programa con 1 MB de datos inicializados y 4 MB de `.bss` se copia al disco y se ejecuta cuatro veces; se comprueba cada byte y `Heap`/`PMM` no deben moverse después de la primera ejecución. Caso de prueba `heap`: después de una de esas ejecuciones el `Heap` libre está por encima de 1 MB, y varias rondas de programas cortos más otro grande dejan `Heap` y `PMM` sin cambios.
- `LICENSES/GPL-3.0-or-later.txt`, una copia de `COPYING` con su nombre SPDX, para que el árbol siga el esquema REUSE (`reuse lint`). El caso `release_checklist` comprueba que cada licencia tenga su archivo en `LICENSES/` y que la copia coincida.
- `docs/arch.md`: qué es específico de x86 y las interfaces que implementa un port.
- Pruebas 35-41 del selftest (Fase 27), 41 en total: un programa de 12 MB (`bigmem`, nuevo en el ramfs) se ejecuta por encima de la marca de 8 MB y devuelve sus páginas; 200 rondas de `fork()`+`exec()`+salida no pierden ninguna página, byte de heap ni hueco de proceso; los números de llamada inválidos devuelven -1; las llamadas rechazan direcciones del kernel y búferes que cruzan al espacio del kernel; el `exec()` de un programa inexistente falla limpiamente; una espera de temporizador de 50 ticks, medida también con el reloj del anfitrión en el banco de pruebas; y una prueba de disco lleno que llena el disco dos veces y comprueba que las escrituras fallan limpiamente, los archivos quedan intactos y el espacio se recupera. La prueba de disco lleno solo se ejecuta en un disco con el archivo marcador `FULLTEST.OK`, que el banco de pruebas pone en su disco de prueba.
- Caso de prueba `input_queue`: `make test-input` compila el `kernel/input.c` real en el anfitrión con `tools/test_input_queue.c` (orden de eventos, ids de dispositivo, modificadores, el texto que da una tecla, una cola llena, vuelta al principio). No hay forma de inyectar un evento de entrada desde el espacio de usuario, y esto evita una llamada al sistema solo para pruebas.
- Caso de prueba `mem_sizes`: arranca con 32 MB y con 1 GB de RAM; el PMM gestiona lo que hay hasta su límite de 512 MB y `bigprog` funciona en ambos.
- `Vm(disk_files=...)` en el driver de pruebas copia archivos del anfitrión al disco FAT16 de la VM antes de arrancar, y `Vm(mem=...)` fija el tamaño de la RAM.

### Cambiado
- **`user/lib/` (libnos: los envoltorios de llamadas al sistema, la familia printf, la tabla de mensajes) es MIT desde esta versión**, como `sdk/`; era LGPL-3.0-or-later en la 0.25.0 y la 0.26.0, y esas releases conservan esa licencia. Los programas enlazan estas bibliotecas estáticamente, y bajo la LGPL un programa cerrado habría tenido que distribuir sus archivos objeto para que se pudiera volver a enlazar la biblioteca; bajo MIT solo distribuye el aviso. El kernel, las herramientas y los programas de usuario siguen siendo GPL-3.0-or-later con la excepción de llamadas al sistema. `COPYING.LESSER` desaparece, ya que ningún archivo es LGPL; `LICENSE`, el texto de la excepción de llamadas al sistema, `README.md`, `CONTRIBUTING.md`, `CLAUDE.md`, `PROGRESS.md`, `docs/quickstart.md`, la plantilla `README.txt` de la release y `release_checklist` se ajustan.
- `kernel/version.h` es `0.27.0`, fase 27.
- `tools/prev/` contiene la instantánea de v0.26.0 (kernel y ramfs compilados desde el tag `v0.26.0` en un worktree limpio), así que la entrada "previous release" de GRUB de la siguiente versión es v0.26.0.
- `tools/verify_release.sh` lee la Release y descarga su zip a través de la API REST de GitHub (`gh api`) en lugar de `gh release view`/`gh release download`, así que también funciona donde la API GraphQL no está disponible.
- `CLAUDE.md`: después de publicar la Release, la lista de control de release ejecuta el workflow `update.yml` del sitio web para que el sitio muestre la versión nueva.
- Las tablas de páginas, los marcos de usuario, los anillos AHCI y xHCI y el cargador ELF llegan a la memoria física a través de `phys_to_virt()` en lugar de depender de marcos con mapeo de identidad. El mapa de identidad ahora cubre solo los primeros 8 MB, que usan el código de arranque y los controladores heredados.
- **El código x86 se mueve a `arch/x86/` (Fase 27-B).** El código de arranque, GDT/IDT/PIC/TSS/PIT, el cambio de contexto, la entrada a modo usuario, el análisis de Multiboot2 y el código de paginación ahora viven en `arch/x86/`. El resto del kernel usa pequeñas interfaces neutras en `include/arch/` (`cpu.h`, `io.h`, `interrupts.h`, `timer.h`, `context.h`) en lugar de `cli`/`sti`/`hlt` en línea, funciones auxiliares de E/S de puertos copiadas y un marco de pila x86 hecho a mano en `process.c`. El comportamiento no cambia. El caso de prueba `source_rules` ahora falla ante ensamblador o una cabecera `arch/` usada fuera de `arch/`.
- `make test-elf` comprueba los programas grandes (por tamaño de archivo o por tamaño en memoria) con pasos de truncado más gruesos y menos rondas de fuzz, así que sigue ejecutándose en segundos.

### Corregido
- Reescribir un archivo en un disco FAT16 lleno (`SYS_WRITE_FILE`) lo corrompía y perdía espacio: `fat16_write_file()` liberaba los clústeres antiguos, escribía sobre ellos y luego fallaba cuando el contenido nuevo no cabía. Ahora comprueba primero el espacio, escribe en clústeres nuevos cuando puede y libera la cadena antigua solo después, y devuelve -1 sin cambiar nada cuando el contenido no puede caber. Lo encontró la nueva prueba de disco lleno del selftest.
- El driver de pruebas leía la tabla de procesos con un tamaño de registro equivocado, así que todos los huecos después del primero eran basura en sus volcados de estado.
- La pila de usuario de un programa nuevo no se borraba, así que podía arrancar con bytes que un proceso anterior había dejado en los mismos marcos. `exec()` ahora pone a cero los marcos de la pila, como el cargador ELF ya hacía con el código y los datos.
- La línea de bienvenida del shell mostraba tres caracteres erróneos en lugar de un guion: el mensaje tenía una raya em en UTF-8, que el modo de texto VGA (página de códigos 437) dibuja como otros tres caracteres. Esa línea, el texto de `help` y la línea de arranque "no module" del kernel ahora usan ASCII puro, y el nuevo caso en el anfitrión `source_rules` falla si un literal de cadena en `kernel/`, `user/` o `sdk/` tiene un carácter que no sea ASCII.

<!-- entry-sha256: d341cb8bd71ae3a6 -->
## [0.26.0] - 2026-12-12 - Fase 26: HID por USB a través de xHCI

BooleOS ahora maneja un teclado y un mouse USB a través de una controladora xHCI, y todos los dispositivos de entrada alimentan una cola de eventos que los programas pueden leer.

### Añadido
- **Teclado y mouse USB a través de xHCI (Fase 26-A a 26-E).** `kernel/drivers/xhci.c`: encuentra la controladora por clase PCI, se la quita a la BIOS, la reinicia, configura el anillo de comandos, el anillo de eventos y el array de contextos de dispositivo (memoria estática por debajo de 8 MB), reinicia los puertos del hub raíz con un dispositivo y enumera cada uno (Enable Slot, Address Device, descriptores, SET_CONFIGURATION, y para un teclado o mouse HID boot SET_PROTOCOL, SET_IDLE y Configure Endpoint para su endpoint de interrupción). Después de la enumeración del arranque, el anillo de eventos se vacía desde la interrupción del temporizador. `kernel/drivers/usb_hid.c` convierte los informes boot en eventos de entrada, con repetición de teclas en el lado del anfitrión (500 ms, luego cada 40 ms). Todavía no hay hotplug, hubs ni interrupciones; Safe Mode sigue siendo solo PS/2. Detalles en `docs/usb.md`.
- **Deflection, una sola cola de entrada para todos los dispositivos (Fase 26-F).** `kernel/input.c` con `input_event_t` y los códigos de tecla de BooleOS en `kernel/input_event.h`. El controlador PS/2 y el controlador HID USB meten eventos de tecla, movimiento y botón; `SYS_READ`, `SYS_READ_RAW` (el editor), la pantalla de fallo y Safe Mode leen de ella, así que un teclado USB funciona en todos los sitios donde funcionaba el PS/2. Detalles en `docs/input.md`.
- `SYS_USB_LIST` (38) con el comando de shell `lsusb`, y `SYS_INPUT_EVENT` (39) con el programa `inputmon`, que imprime eventos hasta Esc. Envoltorios de libnos `nos_usb_list()` y `nos_input_event()`.
- Caso de prueba `usb_hid`: arranca con `qemu-xhci`, `usb-kbd` y `usb-mouse`; comprueba la enumeración, `lsusb`, un comando de shell escrito en el teclado USB, los ids de dispositivo en `inputmon`, la repetición de teclas, el movimiento del mouse y un clic, y que las teclas leídas por `inputmon` no lleguen al shell. `Vm(usb=True)`, `press(..., device=USB)` y `mouse_move()`/`mouse_button()` en el driver de pruebas.
- `pci_find_class()` en `kernel/drivers/pci.c`.

### Cambiado
- `kernel/keyboard.c` ya no guarda un búfer de caracteres: traduce los scan codes a códigos de tecla y los mete en la cola de entrada.
- `kernel/version.h` es `0.26.0`, fase 26.
- `tools/prev/` contiene la instantánea de v0.25.0 (kernel y ramfs compilados desde el tag `v0.25.0` en un worktree limpio), así que la entrada "previous release" de GRUB de la siguiente versión es v0.25.0.
- El caso `stability` del control de release arranca cada VM hasta el prompt del shell, no solo hasta la línea de FAT16, y un arranque de cada dos tiene la controladora USB, el teclado y el mouse.

### Corregido
- **Triple fallo justo después de "Shell started!", en más o menos 1 de cada 200 arranques con carga.** `scheduler_run_once()` marca un proceso como actual y en ejecución unas pocas instrucciones antes de que `context_switch()` guarde el puntero de pila del planificador. Un tick del temporizador en ese hueco que encontraba agotada la porción de tiempo volvía al planificador a través de un puntero de pila que aún no estaba guardado (0 en el primer cambio). La porción puede parecer agotada ahí porque QEMU entrega los ticks atrasados en ráfaga cuando el anfitrión está ocupado. El temporizador ahora desaloja un proceso solo cuando el tick interrumpió a ese proceso, lo que significa que el manejador corre en la pila de kernel del propio proceso. Lo encontró el control de release (`usb_hid` se colgó una vez); una compilación que mantiene el hueco abierto durante 12 ticks se colgaba en cada arranque antes de la corrección y arranca después. Detalles en `docs/scheduler.md`.

<!-- entry-sha256: 5467e74dc718f5ad -->
## [0.25.0] - 2026-12-12 - Fase 25: Controlador de disco AHCI

BooleOS ahora puede usar un disco SATA detrás de una controladora AHCI. La release también añade las comprobaciones que tiene que pasar una release `stable`, una licencia nueva para el código desde esta versión y una hoja de ruta más larga.

### Añadido
- **Controlador de disco AHCI (SATA) (Fase 25).** `kernel/drivers/ahci.c`: encuentra la controladora por clase PCI, arranca el primer puerto SATA, lee IDENTIFY (LBA48 y tamaño) y hace `READ DMA EXT`/`WRITE DMA EXT` un sector cada vez, por sondeo, con las interrupciones desactivadas durante lo que dura un comando, solo búferes estáticos (así que funciona en Safe Mode y antes del PMM/heap/planificador), y cada espera acotada con un reinicio del puerto si falla. La HAL elige el backend: `block_init()` usa el disco IDE si hay uno y el disco AHCI si no; `block_vmm_ready()` mapea los registros de la controladora después de `vmm_init()` (en `kmain` y en la propia inicialización de Safe Mode). El mismo kernel ahora arranca en el `-machine q35` de QEMU. Detalles en `docs/ahci.md`. El nuevo caso `ahci_disk` (arranque solo con AHCI, el selftest 34/34 y una comprobación de persistencia en él, IDE preferido cuando existen los dos, `-machine q35`) y `safemode` ahora también recorren Safe Mode en una máquina solo con AHCI.
- **Control de release para `stable`: `make test-stable`.** Construye el zip de la release con el nuevo `tools/make_release.sh` (ISO, disco vacío, `README.txt` desde `tools/release_readme.txt`) y ejecuta todos los casos de `make test` contra la ISO y el disco del propio zip (`BOOLEOS_TEST_ISO`, `TEST_DISK`), así que Safe Mode, la entrada de GRUB de la release anterior, el selftest y los casos de red prueban el artefacto que se publica. Cuatro casos nuevos, marcados `STAGE = "stable"` y omitidos por el `make test` normal: `zip_artifact` (contenido del zip, disco vacío, entradas BIOS y UEFI, comando del README), `zip_uefi` (la ISO arranca bajo OVMF), `stability` (300 arranques, cualquiera sin el disco falla) y `release_checklist` (versión, CHANGELOG, banner, `SECURITY.md`, `PROGRESS.md`, tabla de llamadas al sistema, `tools/prev`, enlaces de la documentación, texto en inglés, cabeceras SPDX, árbol limpio; también se ejecuta en el contenedor de CI, que no tiene checkout de git).
- `tools/verify_release.sh vX.Y.Z`: comprueba un tag y una Release publicados (tag anotado en `stable`, que no sea borrador, formato del título y del cuerpo, contenido del zip).
- **Licencia nueva desde las compilaciones de desarrollo de la 0.25.0.** Kernel, herramientas y programas de usuario: GPL-3.0-or-later con una excepción de llamadas al sistema (un programa que solo usa las llamadas al sistema no queda cubierto por la GPL, como la nota de syscalls de Linux). `user/lib/` (las bibliotecas contra las que enlazan los programas): LGPL-3.0-or-later. `sdk/` (la plantilla de programa nuevo): MIT. Las versiones hasta la 0.24.2 incluida se publicaron bajo MIT y siguen siendo MIT. Archivos nuevos: `COPYING` (GPLv3), `COPYING.LESSER` (LGPLv3), `LICENSES/MIT.txt`, `LICENSES/LicenseRef-BooleOS-syscall-exception.txt`; `LICENSE` es ahora la vista general. Cada archivo de código recibió una línea `SPDX-License-Identifier:` (119 archivos); `README.md`, `CONTRIBUTING.md`, `docs/quickstart.md`, la plantilla `README.txt` de la release y `CLAUDE.md` (nueva sección "License") se ajustan, y `release_checklist` hace fallar un archivo de código sin la línea.
- `Vm(ahci=True)` en el driver de pruebas pone el disco detrás de una controladora AHCI ICH9 (`ahci="both"`: IDE más un segundo disco AHCI).

### Cambiado
- **Tres ramas en lugar de dos.** `nightly` recibe todo, probado o no. La nueva `current` recibe solo commits que pasaron `make test` y tuvieron una ejecución de CI en verde en `nightly`, con fast-forward hasta ese commit exacto. `main` pasa a llamarse `stable` (la rama por defecto): solo versiones publicadas, todos los tags y zips salen de ella y solo recibe merges de `current`. No se borró nada y los tags de las releases no cambian. `CLAUDE.md` (estrategia de ramas, la lista de control de release, la regla de push, la nota sobre el respaldo de Safe Mode), `docs/setup.md` y `SECURITY.md` se ajustan.
- El CI ejecuta `make test` en los pushes a `nightly` y `current` y `make test-stable` en `stable` (`tools/ci_test.sh` admite `STAGE=stable`, instala `grub-efi-amd64-bin`, `ovmf`, `zip`, `unzip`; el tiempo límite del job es de 60 minutos). Las ejecuciones en `current` y `stable` confirman una promoción.
- `CLAUDE.md`: una sección "Promotion gates" (lo que necesitan `current` y `stable`), la lista de control de release pide `make test-stable` y publicar el zip que construyó, y una regla fija: antes de cerrar cualquier versión, leer CLAUDE.md entero, hacer toda la lista y verificarla punto por punto contra los archivos.
- **ROADMAP.md: nueva Fase 27, rediseño del heap y del mapa de identidad más separación de arquitectura (`arch/x86`).** Las antiguas Fases 27 a 31 son ahora 28 a 31 y 34 (interfaz gráfica, compatibilidad de llamadas al sistema, correcciones de auditoría, pulido, DOOM); las referencias en `README.md`, `PROGRESS.md`, `SECURITY.md`, `docs/` y los comentarios del código se ajustan, y las entradas antiguas del CHANGELOG se dejan como estaban. La Fase 29 (compatibilidad de llamadas al sistema) recibe un punto para hacer la ABI de llamadas al sistema independiente de la arquitectura antes de congelarla, y una breve sección "After 1.0" plantea los ports (x86-64, ARM, LoongArch, RISC-V), la prueba mínima de arranque en x86-64 cerca del final de la 0.x y la LTS congelada de 32 bits. La Fase 25 de la hoja de ruta ya no dice que `-machine q35` sea obligatorio (ver `docs/ahci.md`). También en la hoja de ruta: la Fase 29 recibe una prueba de compatibilidad binaria (los programas compilados de cada release se ejecutan en cada cambio en CI); nueva Fase 32 (FAT32, FAT16 sigue funcionando, más un instalador que pone el sistema en un disco y arranca desde él) y nueva Fase 33 (la suite de pruebas en Bochs y VirtualBox, sin pantalla, además de QEMU), las dos antes del port de DOOM, que ahora es la Fase 34.
- `tools/prev/` contiene la instantánea de v0.24.2 (kernel y ramfs compilados desde el tag `v0.24.2` en un worktree limpio), así que la entrada "previous release" de GRUB de esta versión es v0.24.2.
- `kernel/version.h` es `0.25.0`, fase 25.

### Corregido
- `boot/linker.ld` todavía tenía comentarios en portugués después de la 0.24.1 (encontrado por `release_checklist` ejecutado en el árbol `v0.24.2`); traducidos, y la cabecera ahora dice `i686-elf` en lugar de `x86_64-elf`.

<!-- entry-sha256: b593d52c9ad548fe -->
## [0.24.2] - 2026-12-12 - Parche: errores conocidos de la 0.24.0 corregidos

Los errores que la 0.24.0 dejó abiertos en `docs/TODO.md`, cada uno reproducido o trazado primero, corregido en la causa y cubierto por un caso de `make test` donde una prueba puede alcanzarlo.

### Corregido
- **El `probe()` de ATA reportaba "no disk" en más o menos 1 de cada 100 arranques** (`kernel/drivers/ata.c`). La traza del arranque fallido mostró la causa: después del reinicio por software, BSY se limpia al momento, pero el maestro todavía lee el estado `0x00` (los arranques buenos leen `0x50`), y el IDENTIFY enviado entonces se ignora, así que las cuatro posiciones volvían vacías. `probe()` ahora mantiene SRST durante una espera real, espera 2 ms (un tick) después y sondea el estado hasta DRDY (hasta 300 ms) antes de IDENTIFY; `ata_init()` vuelve a escanear, hasta 3 pasadas, si nada respondió. Medido: 1 fallo en 120 arranques antes, 0 en 300 arranques después (4 VM en paralelo). La traza `TEMP-DEBUG(ata-probe)` se elimina, el caso `boot_flake` ya no lleva XFAIL, y `booted_vm()` y el caso `safemode` ya no reintentan un arranque sin disco. Detalles en `docs/filesystem.md`, "Disk detection".
- **Un proceso matado dentro de un comando ATA dejaba el disco muerto o despertaba al proceso equivocado** (`kernel/drivers/ata.c`, `kernel/process.c`). `process_exit()` ahora llama a `ata_process_exited()`: saca el proceso de la contabilidad de los que esperan la IRQ y la puerta, y si el proceso era dueño de la puerta reinicia el canal y libera la puerta. Antes, la puerta seguía ocupada y todos los accesos al disco posteriores se bloqueaban para siempre, y un hueco reutilizado podía despertarse con una IRQ que no era suya. El nuevo caso `ata_kill` mata `selftest` 12 veces, cada una dentro de una operación de disco, y exige que `ls` funcione después de cada kill: falla con el kernel antiguo (el `ls` posterior al kill no vuelve nunca) y ahora pasa.
- **El heap del kernel perdía 44 bytes cuando se mataba `selftest` durante "file create"** (`kernel/syscall.c`, `kernel/exec.c`, `kernel/process.c`). Los 44 bytes eran la copia de los datos de usuario de `sys_write_file()` (27 bytes más la cabecera del asignador), que se mantiene mientras el proceso se bloquea en el disco; un proceso matado nunca la libera. `sys_write_file()` y `exec()` ahora registran su búfer con `process_track_kbuf()` y `process_exit()` libera lo que siga registrado. `pmm_leak` ahora exige que Heap y PMM sean iguales después del kill (fallaba con `Heap -44 B` en el kernel antiguo). `exec()` también perdía su copia del programa cuando fallaba `vmm_create_directory()`; corregido.
- **Un hijo reservado por `SYS_EXEC_PIPE` quedaba bloqueado para siempre si su padre moría antes** (`kernel/syscall.c`, `kernel/process.c`). `process_t.reserved_by` registra al padre mientras el hijo está reservado; `reap_reserved_children()` recoge a esos hijos cuando el padre sale o es matado. La ventana dura unas pocas instrucciones, así que ningún caso del banco de pruebas la alcanza; esta se corrige leyendo el código, no demostrada con una prueba (`docs/scheduler.md`).
- **`elf_load()` perdía un marco cuando dos segmentos `PT_LOAD` compartían una página** (`kernel/elf.c`): asignaba un marco nuevo para cada página de cada segmento y lo mapeaba encima del primero. Ahora se reutiliza una página ya mapeada. La prueba en el anfitrión (`tools/test_elf_load.c`) tiene una imagen hecha a mano con dos segmentos en una página y cuenta los marcos vivos; falla con el cargador antiguo y ahora pasa. Ningún programa del árbol tenía segmentos así.

### Añadido
- Casos del banco de pruebas `ata_kill` y `elf_load` (12 casos en total). `elf_load` ejecuta `make test-elf` en la carpeta de compilación del propio banco de pruebas.

### Cambiado
- `kernel/version.h` es `0.24.2`; la fase sigue en 24. El banner del README y `SECURITY.md` se ajustan.
- `tools/prev/` todavía contiene la instantánea de v0.24.1, así que la entrada "previous release" de GRUB de esta versión es v0.24.1.
- `docs/TODO.md` conserva solo los cuelgues del selftest, que no se reproducen (0 en 280 ejecuciones desde la corrección del bucle inactivo, y ninguno en las ejecuciones de `make test` posteriores), con el motivo por el que no se corrigió.
- `PROGRESS.md`: la deuda del probe ATA desaparece, y se añadieron dos notas de arquitectura (el estado que se mantiene a través de una llamada que bloquea tiene que liberarlo `process_exit()`; `probe()` espera a que esté listo).

### Cambiado
- `kernel/version.h` es `0.25.0-nightly`.
- `tools/prev/` ahora contiene la instantánea de v0.24.1 (kernel + ramfs compilados desde el tag `v0.24.1` en un worktree limpio), así que la entrada "previous release" de GRUB de la siguiente versión es v0.24.1.

<!-- entry-sha256: 114776b9c71a0545 -->
## [0.24.1] - 2026-12-12 - Parche: auditoría de la 0.24.0, CLAUDE.md en inglés

No cambió ningún comportamiento del kernel ni del espacio de usuario. Este parche corrige documentación que la 0.24.0 (y en dos casos releases anteriores) dejó desactualizada, y actualiza la instantánea de la release anterior.

### Cambiado
- El desarrollo pasó de Claude Code a Claude Duet, y el proyecto está en transición hacia él. `PROGRESS.md` lo dice para la siguiente sesión.
- `tools/prev/` contiene la instantánea de v0.24.0 (kernel + ramfs compilados desde el tag `v0.24.0` en un worktree limpio), así que la entrada "previous release" de GRUB de esta versión es v0.24.0. El paquete de la 0.24.0 tenía ahí la v0.23.0.
- `CLAUDE.md` está ahora en inglés, como pide la regla del proyecto desde la v0.10.1 de que todo lo que se suba tiene que estarlo. Era el único archivo grande que seguía en portugués. Las mismas secciones y reglas, solo cambió el idioma; los nombres de sección que citan otros archivos cambiaron con él (`docs/syscalls.md` ahora apunta a "End-of-phase conventions (syscall numbers)"). La propia regla ahora dice que la documentación y este archivo también están en inglés.
- Auditoría del resto del repositorio en busca de portugués: `boot/linker.ld` (dos comentarios) y `tools/readme.txt`, el `readme.txt` con el que empieza todo disco vacío (además solo listaba los comandos de la Fase 7, y ahora lista los actuales), están traducidos. No queda nada más: el texto acentuado que sigue en `CHANGELOG.md` cita los antiguos nombres de sección en portugués de `CLAUDE.md` en entradas pasadas, y `.claude/skills/de-ai-writing/` solo usa acentos en sus ejemplos.
- `kernel/version.h` es `0.24.1`; la fase sigue en 24. El banner del README se ajusta.

### Corregido
- `SECURITY.md` nombraba `v0.21.0` como la versión soportada; no se actualizaba desde la 0.21.0. Ahora dice `v0.24.1`.
- `README.md`: la sección de compilación no listaba `make test`, `make test-fast` ni `make run-net`, y el listado de la estructura no tenía `.github/workflows/test.yml`, `tools/ci_test.sh` ni `tools/prev/`. Todo añadido.
- `README.md` y `docs/setup.md` decían que el kernel no puede hacer `exec()` desde FAT16 hasta la Fase 19. La Fase 19 está cerrada; el texto ahora dice lo que funciona.
- `docs/setup.md` no tenía ninguna sección sobre `make test`, `make test-fast` ni `make run-net`.
- `docs/testing.md` decía que el workflow de CI todavía no se había ejecutado en GitHub. Se ha ejecutado en cada push a `nightly` desde la 0.24.0.

<!-- entry-sha256: 197d217e2e68f67f -->
## [0.24.0] - 2026-12-12 - Fase 24: Controlador de red e1000 y ping

### Añadido
- **Red: un controlador Intel e1000 y una pila IPv4 mínima, suficiente para responder a ping y para hacer ping (Fase 24).** Validado en QEMU por los casos del banco de pruebas `net_ping_out`, `net_ping_in` y `net_malformed`. Direccionamiento fijo, los valores por defecto del modo usuario de QEMU: 10.0.2.15/24, puerta de enlace 10.0.2.2. Descripción completa en `docs/network.md`.
  - **Controlador (24-A), `kernel/drivers/e1000.c/h`.** Encuentra el 82540EM (`8086:100E`, de una tabla de IDs aceptados), activa Memory Space y Bus Master, mapea su ventana de registros de 128 KB sin caché en el kernel, lo reinicia con todas las interrupciones enmascaradas, lee la MAC (de `RAL0`/`RAH0`, o de la EEPROM a través de `EERD`), levanta el enlace y prepara anillos RX y TX de 16 descriptores en páginas del PMM. `e1000_send()` y `e1000_poll_rx()` mueven tramas en bruto por sondeo. Cada espera tiene un tiempo límite, y un fallo de inicialización libera lo que tomó, incluido el registro de comandos PCI, y deja que el arranque siga sin red. El controlador se queda con 11 páginas del PMM (44 KB).
  - **ARP (24-B), `kernel/net/arp.c/h`.** Una caché de 8 entradas con vida de 60 s (se sustituye la entrada más antigua cuando está llena), `arp_lookup()` (solo la caché), `arp_request()` (un who-has) y `arp_input()`, que comprueba los 28 bytes de ARP, responde a una petición por nuestra IP con una respuesta unicast y aprende al remitente.
  - **IPv4 (24-C), `kernel/net/ip.c/h`.** `ip_input()` descarta, en este orden, una trama de menos de 34 bytes, una versión distinta de 4, IHL menor que 5 (las opciones se saltan), una longitud total menor que la cabecera o que pasa de la trama, una suma de comprobación de cabecera errónea, cualquier fragmento y cualquier destino que no sea 10.0.2.15. `ip_next_hop()` (dentro de 10.0.2.0/24 o la puerta de enlace) e `ip_send_to()` (TTL 64, sin fragmentación, carga útil de hasta 1480 bytes).
  - **ICMP (24-C), `kernel/net/icmp.c/h`.** Una petición de eco dirigida a nosotros recibe una respuesta de eco con el mismo id, seq y datos (comprobado de 0 a 1472 bytes de datos). Una respuesta de eco completa el ping pendiente solo si el origen, el id `0x424F`, el seq y los 32 bytes de datos coinciden; cualquier otra cosa se descarta.
  - `kernel/net/net.c`: el direccionamiento, funciones auxiliares big-endian, `net_checksum()` (RFC 1071), `net_is_local()` y `net_service()`, que vacía las tramas recibidas, las reparte por ethertype y hace avanzar el ping pendiente.
- `SYS_PING` (37), `nos_ping(ip, seq, timeout_ticks)` en libnos: una petición de eco, devuelve el RTT en ticks o -1 (sin tarjeta), -2 (sin respuesta ARP tras 3 who-has separados 500 ms), -3 (tiempo agotado), -4 (otro ping pendiente), -5 (envío fallido).
- Comando de shell `ping <a.b.c.d>`: cuatro peticiones, `Reply from A: seq=N time=T ms` o `Request timed out: seq=N`, y luego `Packets: S sent, R received`. Listado en `help`, docs/shell.md y docs/quickstart.md.
- `pci_config_write32()`/`pci_config_write16()` (la escritura de 16 bits no toca el registro de estado) y `pci_bar_size()` en `kernel/drivers/pci.c`.
- `make run-net` en `tools/Makefile`: `make run` más un e1000 explícito sobre un backend en modo usuario y un volcado de paquetes en `build/net.pcap`. `make run` no cambia y ya recibe el e1000 por defecto de QEMU.
- Banco de pruebas de QEMU sin pantalla, `make test` (docs/testing.md). `tools/test/qemu_driver.py` (Python 3, solo la biblioteca estándar) arranca QEMU con las opciones de `make run` pero `-display none`, un socket QMP, el puerto serie en un archivo y un pcap del e1000. Escribe en el shell con `send-key` de QMP, lee la pantalla desde 0xB8000, pone un tiempo límite estricto a cada espera y conserva los registros de un caso que falla. `tools/test/netpkt.py` construye y analiza tramas Ethernet, ARP, IPv4 e ICMP y permite que un caso inyecte tramas en bruto a través del netdev `dgram` de QEMU. Diez casos: `boot_ok`, `selftest`, `pmm_leak`, `net_ping_out`, `net_ping_in`, `net_malformed`, `ata_timeout`, `boot_flake` (un fallo intermitente conocido, abajo), `safemode` (la entrada Safe Mode de GRUB, y luego cada pantalla de Safe Mode y el shell restringido manejados tecla a tecla) y `prev_release` (la entrada de la release anterior de GRUB arranca la v0.23.0 hasta su shell). `make test` compila en su propio `build-test/` y nunca toca `build/`; `make test-fast` añade `-icount` (rápido, no fiel); `make test CASE=selftest RUNS=N` ejecuta el selftest en N VM nuevas y guarda el estado del invitado de las ejecuciones lentas.
- CI: `.github/workflows/test.yml` ejecuta `make test` en los pushes a `nightly` (`tools/ci_test.sh`, en la imagen `randomdude/gcc-cross-i686-elf`). No es una comprobación obligatoria.
- Red de seguridad `ata_wait_irq()` (`kernel/drivers/ata.c`): la espera se rinde tras 500 ticks (5 s), registra `[ATA] IRQ timeout: <read|write|flush> after N ticks` en el puerto serie, reinicia el canal por software (una unidad que se quedó en BSY o DRQ ignora todos los comandos nuevos, así que una sola IRQ perdida dejaría el disco muerto hasta reiniciar) y devuelve un error. El proceso que espera duerme con el tiempo límite como su tick de despertar, así que el temporizador lo despierta si la IRQ no llega. Lo comprueba el caso `ata_timeout`, que enmascara la IRQ14 a través del monitor de QEMU.
- `tools/Makefile`: el objetivo `user` pasa `BUILD` a `user/`, así que todo el árbol se puede compilar en otro sitio con `make BUILD=...`. `.gitignore` ignora `*.img` y `*.iso` (`tools/prev/ramfs.img` sigue bajo seguimiento).
- Documentación: `docs/network.md`; secciones nuevas en `docs/pci.md`, `docs/memory.md` (mapeos del kernel por encima de 8 MB), `docs/scheduler.md` ("Idle loop"), `docs/filesystem.md` (el tiempo límite de ATA) y `docs/testing.md` (el banco de pruebas). CLAUDE.md hace que `make test` sea parte de la Definition of Done.

### Cambiado
- La pila de red se ejecuta desde el bucle inactivo de kmain (`net_service()` después de `scheduler_run_once()`), al que el temporizador nunca desaloja para dar paso a un proceso, así que nada en ella lleva bloqueo. Un proceso en `SYS_PING` solo deja una petición en un bloque de estado y lee el resultado, bajo `irq_save()`/`irq_restore()`, durmiendo un tick entre lecturas. La IRQ del e1000 sigue enmascarada.
- `vmm_create_directory()` copia todas las PDE del kernel presentes en ese momento, no solo las PDE 0/1, así que los mapeos del kernel hechos al arrancar por encima de 8 MB (los registros del e1000) llegan a todos los procesos. `process_fork()` salta las PDE sin `VMM_USER`, y `vmm_map_user_page_flags()` rechaza una dirección cuya PDE sea del kernel.
- El PMM libre después del arranque es de 3756 KB: las 11 páginas del controlador y una cuarta página para el shell, cuyo código de `ping` llevó `shell.elf` de 10642 a 12290 bytes. Hacer ping no asigna nada.
- `tools/prev/` ahora contiene la instantánea de v0.23.0 (kernel + ramfs compilados desde el tag `v0.23.0` en un worktree limpio), así que la entrada "previous release" de GRUB de esta versión es v0.23.0.
- `kernel/version.h` es `0.24.0`, fase `24` "e1000 network driver and ping"; el banner del README, la tabla de fases y la lista de documentación se ajustan, y ROADMAP.md marca la Fase 24 y de 24-A a 24-C como hechas.

### Corregido
- El bucle inactivo perdía despertares (`kernel/main.c`, `kernel/scheduler.c`): comprobaba que no hubiera nada y se detenía con las interrupciones activadas, así que un proceso despertado por una IRQ entre su bloqueo y el `hlt` (la finalización de ATA, casi siempre) esperaba al siguiente tick del PIT, y el bucle también se detenía después de ejecutar un proceso mientras otros estaban READY. Ahora comprueba `scheduler_has_ready()` con las interrupciones desactivadas y ejecuta `sti; hlt` como una sola sentencia asm solo cuando no hay nada READY. Selftest sin pantalla: de ~120 s a ~7 s. La misma ventana de comprobar y luego hacer `hlt` se cierra en los `read_key()` de Safe Mode, `keyboard_getchar()` y `timer_sleep()` (esas solo podían añadir como mucho un tick de latencia).
- `kernel/drivers/ata.c`: `g_irq_fired` ahora se reinicia antes de `outb(REG_CMD)` para lectura, escritura y vaciado (se reiniciaba después, en lectura y vaciado), así que una IRQ de finalización lanzada justo después de escribir el comando ya no puede borrarse y dejar `ata_wait_irq()` bloqueado para siempre. `ata_wait_irq()` usa `irq_save()`/`irq_restore()` en lugar de un `cli`/`sti` a secas.
- `timer_poll_delay_ms()` esperaba la mitad de lo pedido: el canal 0 funciona en modo 3 (onda cuadrada), donde el contador da la vuelta dos veces por periodo de 10 ms, y contaba una vuelta. Ahora cuenta dos. La pantalla roja y la espera de reinicio del manejador de fallos (`kernel/crashdump.c`) la usan, y ahora duran lo documentado.
- `pt_next` en `kernel/memory/vmm.c` empezaba encima de las dos tablas de páginas del mapa de identidad, así que la primera tabla de páginas nueva del kernel habría sobrescrito el mapa de 0 a 4 MB. Nada lo tocaba hasta el mapeo del e1000, el primer mapeo del kernel fuera de 0 a 8 MB.

### Problemas conocidos
- `probe()` en `kernel/drivers/ata.c` a veces reporta "no disk" al arrancar: en torno al 3% de los arranques sin pantalla, más con el anfitrión ocupado, también en la v0.23.0. El caso `boot_flake` está marcado como fallo esperado hasta que se corrija (`docs/TODO.md`).
- La red hace un ping a la vez (un segundo llamador recibe -4), el RTT tiene la resolución de 10 ms del PIT, no se envían errores ICMP y los fragmentos se descartan. El e1000 de QEMU retiene las tramas recibidas durante cerca de 1 s después de activar el receptor, así que un ping escrito justo tras el arranque puede necesitar un segundo who-has. Detalles en `docs/network.md`, "Limits".
- Los problemas antiguos listados en `docs/TODO.md` siguen abiertos: cuelgues del selftest vistos solo antes de la corrección del bucle inactivo (ninguno desde entonces, en 280 ejecuciones), un proceso ATA en espera obsoleto después de matar un proceso a mitad de un comando, un hijo reservado que queda bloqueado si su padre muere antes, una posible fuga de marcos en `elf_load()`, y 44 bytes de heap del kernel perdidos cuando se mata `selftest` durante "file create".

<!-- entry-sha256: c5f888aa2eea2dbd -->
## [0.23.0] - 2026-10-02 - Fase 23: liberación de la memoria de los procesos

### Añadido
- **El directorio de páginas y las tablas de páginas de un proceso se liberan cuando sale (Fase 23-B).** Hasta ahora `process_exit()` liberaba las páginas de datos de usuario (desde la Fase 21), pero conservaba el directorio de páginas y cada tabla de páginas del proceso, de 3 a 4 páginas por proceso, así que cada `run`, `fork()` y `exec()` que terminaba sacaba memoria de la reserva para siempre. La nueva `vmm_destroy_directory()` en `kernel/memory/vmm.c` hace todo el desmontaje en una sola sección con las interrupciones desactivadas:
  1. Si el directorio que se libera es el cargado en CR3, primero carga el directorio del kernel. Ese directorio tiene las mismas PDE 0 y 1 (el mapa de identidad de 0 a 8 MB), así que un proceso que está saliendo sigue ejecutándose en su pila de kernel estática hasta `scheduler_yield()`, y solo pierde su mapeo de usuario.
  2. Para cada PDE desde la 2 en adelante con `VMM_USER`, suelta una referencia a cada página de usuario presente y libera la tabla de páginas. Una página todavía compartida en copy-on-write con otro proceso sigue asignada hasta que su último dueño la suelta.
  3. Libera la página del directorio.
  - Las PDE 0 y 1 apuntan a las dos tablas de páginas estáticas del kernel, que comparten todos los directorios; nunca se tocan, y una PDE sin `VMM_USER` se salta. Se rechazan el propio directorio del kernel y el 0.
  - No hay estado zombi ni recolector diferido, porque la pila de kernel es un array estático por hueco y nada más necesita sobrevivir a la salida. `process_exit()` copia y pone a cero `cr3`, libera el directorio y marca el hueco como libre en la misma sección, así que una segunda salida del mismo proceso encuentra el hueco libre y no hace nada.
  - Un proceso matado mientras estaba bloqueado en `waitpid`, una tubería o un comando ATA no vuelve a planificarse nunca, así que nada recorre su directorio liberado.
- Pruebas 33 y 34 del selftest (34 en total, antes 32): 30 ciclos de `fork()`+salida (cada hijo fuerza una copia copy-on-write) y 20 ciclos de `exec()`+salida de `cat` deben dejar el recuento de páginas libres del PMM exactamente donde estaba.
- `pmm_free_page()` de una página que no está asignada (ya libre, o fuera de rango) imprime `pmm: ERROR free of a page that is not allocated (double free?): 0x...` en el puerto serie. Antes volvía sin decir nada. Nada más cambia en ese caso.
- Documentación: "Freeing a process's address space" y "Double frees" en `docs/memory.md`, "Exit and the CR3 in use" en `docs/scheduler.md`, pruebas 33 y 34 en `docs/testing.md`.

### Cambiado
- Las rutas de fallo de `fork()` y `exec()` (carga del ELF, pila de usuario, sin hueco libre) liberan el directorio a medio construir, sus tablas de páginas y las páginas ya mapeadas. Antes las perdían.
- `sys_kill()` del pid propio del llamador ahora abandona la CPU como `sys_exit()`. Antes volvía al modo usuario, lo que solo funcionaba porque el directorio se perdía.
- ROADMAP.md: la Fase 23 y las subfases 23-A a 23-C se marcan como hechas. La nota anterior de que la Fase 23 arreglaría el diseño del heap y del mapa de identidad era errónea: el heap de kernel fijo de 256 KB, el límite de 192 KB de los programas FAT16 que se deriva de él y la forma en que el kernel llega a los marcos físicos solo a través del mapa de identidad de 0 a 8 MB no se tocaron. Ese trabajo no tiene fase programada y tiene que hacerse antes del port de DOOM (Fase 31). Ahora ROADMAP.md, `PROGRESS.md` y `docs/memory.md` lo dicen.
- `docs/kernel.md`, `docs/testing.md`, `docs/security.md` y `docs/pipes.md` ya no describen la fuga del directorio como presente, y `docs/kernel.md` apunta a la Fase 28 (no la 23) para la retirada de llamadas al sistema.
- `tools/prev/` ahora contiene la instantánea de v0.22.1 (kernel + ramfs compilados desde el tag `v0.22.1` en un worktree limpio), así que la entrada "previous release" de GRUB de esta versión es v0.22.1.
- `kernel/version.h` es `0.23.0`, fase `23` "process memory release"; el banner del README y la tabla de fases se ajustan.

### Problemas conocidos
- En `docs/TODO.md` quedan anotados cuatro problemas antiguos sin corregir. El primero, visto al validar esta release: después de matar `selftest` con Ctrl+C durante su prueba "file create", el heap del kernel se redujo en 44 bytes (de 229344 B a 229300 B) y se quedó así; no se conoce la causa. Los otros tres se encontraron haciendo este trabajo: un proceso matado a mitad de un comando ATA deja un puntero de espera obsoleto en `kernel/drivers/ata.c` (puede despertar al proceso equivocado si el hueco se reutiliza, y la puerta ATA nunca se libera si el proceso la tenía); un hijo reservado por `fork()` o `SYS_EXEC_PIPE` queda bloqueado para siempre si su padre es matado antes de ponerlo listo; `elf_load()` perdería un marco si dos segmentos de un programa compartieran una página, cosa que no hace ningún programa del árbol.

<!-- entry-sha256: 8e835caeb0778a2c -->
## [0.22.1] - 2026-10-02 - Parche: condición de carrera en la salida de la consola corregida

### Corregido
- **Condición de carrera en la salida de la consola, encontrada al validar la Fase 22.** Escribir en el shell mientras un programa en segundo plano lanzado con `run` seguía imprimiendo corrompía la pantalla: caracteres perdidos o duplicados, el nombre de un comando revuelto y, en el peor caso, lo que parecía un comando ejecutándose otra vez solo.
  - Causa: `vga_putchar()`, `vga_clear()` y `vga_set_cursor()` en `kernel/drivers/vga.c` leían y escribían `term_col`, `term_row` y el búfer VGA sin que nada impidiera un desalojo. Cualquier proceso llega a ellas a través de `SYS_WRITE` (incluido el eco de teclas del shell), `SYS_CLEAR` y `SYS_GOTOXY`. Un tick del temporizador que caía a mitad de una escritura dejaba ese estado compartido a medio actualizar para el proceso que se ejecutara después. Un tick dentro del bucle de copia de unas 2000 celdas de `vga_scroll()` podía romper un desplazamiento entero, duplicando o perdiendo una línea; ese era el síntoma de "el comando se ejecutó otra vez solo".
  - El búfer de línea del shell y el búfer circular del teclado se revisaron y no están implicados: el primero es privado de cada proceso y el segundo tiene un productor y un consumidor.
  - Corrección: el cuerpo entero de cada una de las tres funciones ahora se ejecuta entre `irq_save()` e `irq_restore()`, el mismo patrón que usa `fat16.c`. Aquí es seguro porque nada en `vga.c` espera una IRQ, a diferencia de la E/S de disco.
  - No cambia: dos procesos que imprimen a la vez siguen intercalando su salida línea a línea, y el eco de lo que escribes se mezcla con la salida de otro proceso. Así se comporta una terminal compartida. Los búferes FAT16 mantenidos a través de escrituras de disco que bloquean (bloqueo previsto para la Fase 29) son un problema aparte y no se tocaron.

### Añadido
- Prueba 32 del selftest (32 pruebas en total, antes 31): cuatro hijos y el padre escriben cada uno unos 4000 bytes a la vez, lo que fuerza la condición de carrera de arriba. Ninguna llamada al sistema lee la pantalla, así que la prueba comprueba lo que puede: se recoge cada hijo y una llamada no relacionada sigue comportándose con normalidad después.
- Una prueba manual en `docs/testing.md`: escribir un comando mientras `run selftest` sigue imprimiendo y comprobar a ojo que ninguna línea se duplica ni se pierde y ningún comando se ejecuta dos veces.

### Cambiado
- `kernel/version.h` sube a `0.22.1` (PATCH: sin fase nueva, `BOOLEOS_PHASE` sigue en `22`); el banner del README se ajusta.
- `docs/hal.md` y `PROGRESS.md` describen la sección con interrupciones desactivadas en `vga.c`; el problema conocido sobre escribir mientras un programa imprime desaparece de `docs/TODO.md`.

<!-- entry-sha256: 49211af4fe9065fc -->
## [0.22.0] - 2026-09-28 - Fase 22: unlink()/rmdir()

### Añadido
- **`unlink()`/`rmdir()` (Fase 22).** `fat16_unlink()`/`fat16_rmdir()` marcan la entrada de carpeta con `0xE5` y liberan la cadena de clústeres en todas las copias de la FAT, primero la entrada y luego la FAT (un fallo entre las dos pierde espacio, nunca deja una entrada viva apuntando a clústeres liberados). `rmdir` rechaza una carpeta no vacía (no es recursivo) y los dos rechazan un archivo abierto en cualquier proceso vivo o una carpeta que sea el cwd de cualquier proceso, comprobado con un callback `fat16_busy_fn` para que `fat16.c` siga sin saber nada de procesos. `SYS_UNLINK` (35) y `SYS_RMDIR` (36); envoltorios de libnos `nos_unlink()`/`nos_rmdir()`. Liberar y asignar clústeres de la FAT ahora se hace con las interrupciones desactivadas (la E/S de disco no puede: `ata_wait_irq()` se bloquea esperando la IRQ con las interrupciones activadas).
- Pruebas 25–31 del selftest (31 en total, antes 24): `unlink()` de un archivo y un segundo `unlink()` que falla, `unlink()` que rechaza un archivo abierto y luego funciona tras cerrarlo, `rmdir()` de una carpeta vacía y un segundo `rmdir()` que falla, `rmdir()` que rechaza una carpeta no vacía y luego funciona una vez vaciada, `unlink()`/`rmdir()` que rechazan el tipo equivocado y la raíz/`.`/`..`, `rmdir()` que rechaza una carpeta que es el cwd de un proceso vivo (incluido el propio), y una limpieza contada que borra todos los archivos y carpetas que creó la suite. La antigua nota `[INFO]` sobre los archivos que quedaban en el disco desaparece.
- Documentación de la fase: una sección "Deleting files and directories" en `docs/filesystem.md` (los pasos del borrado, por qué la entrada se escribe antes que la FAT, las comprobaciones de uso y la condición de carrera del sector de carpeta que queda como deuda de la Fase 29, con un caso reproducido: dos `run selftest` a la vez pueden fallar la limpieza, aunque los nombres de prueba compartidos y el rechazo por cwd pueden causarlo por sí solos, así que no prueba la carrera por sí mismo); filas 35/36 de `docs/syscalls.md`; `docs/sdk.md` lista los nuevos envoltorios.
- `SECURITY.md` (raíz del repositorio, el archivo que muestra la pestaña Security de GitHub): versiones soportadas (solo el último tag, `v0.21.0` en ese momento), cómo informar una vulnerabilidad (correo `theshannondev@gmail.com`, en la medida de lo posible, sin SLA, sin recompensa, se confirma la recepción del informe) y una sección "Phase 21: Copy-on-write fork() hardening" (recuento de referencias por página, `user_kptr_write()` que rompe el copy-on-write antes de las escrituras del kernel, `CR0.WP`, límites conocidos). El material de las Fases 14 y 19 sigue en `docs/security.md` y se enlaza, no se copia.

### Cambiado
- `sys_kill()` ahora cierra los fds y los extremos de tubería del proceso matado antes de `process_exit()` (antes solo lo hacía `sys_exit()`), así que `unlink()` ya no rechaza para siempre un archivo solo porque el proceso que lo tenía abierto fue matado en lugar de salir.
- Dos problemas conocidos encontrados al validar esta fase, anotados y no corregidos: dos `run selftest` concurrentes pueden fallar la prueba de limpieza (30/31, causa no aislada, ver `docs/filesystem.md`); escribir en el shell mientras un programa lanzado con `run` sigue imprimiendo estropea la entrada (caracteres perdidos o duplicados, un comando que se vuelve a ejecutar solo: `run` no espera al programa, así que la lectura de líneas del shell y la salida del programa corren a la vez), anotado en `docs/TODO.md`.
- `CLAUDE.md`, "Regra de push": una línea de alcance deja explícito que la sección (incluida la excepción de solo documentación) solo decide qué justifica un push a `main`; `nightly` siempre recibe un push al final de una unidad de trabajo terminada o de una sesión, incluso si es solo documentación. La única viñeta que se refería a `nightly` entre paréntesis ahora dice correctamente `main`.
- `docs/security.md`: la breve nota de la Fase 21 pasa a ser una sección completa, "Copy-on-write fork() and memory safety (Phase 21)", y el bloque "Relevant files" lista los archivos de la Fase 21.
- La fila 25 de `docs/syscalls.md` ya no describe `fork()` como "not copy-on-write" (desactualizado desde la Fase 21).
- `tools/prev/` ahora contiene la instantánea de v0.21.0 (kernel + ramfs compilados desde el tag `v0.21.0` en un worktree limpio), así que la entrada "previous release" de GRUB de esta versión es v0.21.0.

<!-- entry-sha256: 13f10396c6ac04ac -->
## [0.21.0] - 2026-09-27 - Fase 21: fork() con copy-on-write

### Añadido
- **`fork()` con copy-on-write (Fase 21).** `process_fork()` ya no copia las páginas del padre. Cada página de usuario se mapea en el hijo en el mismo marco físico, una página con escritura pasa a ser de solo lectura con el nuevo bit de PTE `VMM_COW` (bit 9, uno de los bits que la CPU deja al sistema operativo) en los dos procesos, y el recuento de referencias del marco sube en uno. La entrada TLB del padre se vacía con `invlpg` justo después de cambiar su PTE. Toda la pasada se ejecuta con las interrupciones desactivadas. Una página que ya era de solo lectura sin `VMM_COW` sigue siendo de solo lectura en los dos, y escribir en ella sigue siendo un fallo real.
- Recuento de referencias por página en el PMM (`pmm_refcount[]`, un `uint16_t` por página, 4 KB en `.bss`; `PROCESS_MAX` es 16, y una comprobación en tiempo de compilación hace fallar la compilación si alguna vez llega al límite del tipo). Cada asignación empieza en 1; `pmm_page_ref()` suma uno, y `pmm_free_page()` ahora resta uno y devuelve la página a la reserva solo en 0. Una página mapeada sin recuento (reservada con `pmm_mark_used()`) cuenta como si tuviera un dueño, así que compartirla nunca puede hacer que parezca libre. La asignación, la referencia y la liberación se ejecutan con las interrupciones desactivadas.
- `vmm_cow_break()`: convierte una página copy-on-write en privada y con escritura. El último dueño recupera la página con escritura en su sitio, sin copia; cualquier otro dueño recibe una copia nueva y suelta su referencia a la compartida. El manejador de fallos de página la llama ante una escritura en una página presente (`exception_handler()`, bits 0 y 1 del código de error) y vuelve para que la CPU reintente la escritura; si no hay memoria para la copia, el fallo sigue el camino fatal como antes.
- Las escrituras del kernel en memoria de usuario (`copy_to_user()`, `SYS_GETARG`) pasan por un nuevo `user_kptr_write()` que primero rompe el copy-on-write. El kernel escribe a través de direcciones físicas, así que la PTE de solo lectura por sí sola no le impediría escribir en un marco que otro proceso sigue mapeando.
- `SYS_PAGEREF` (34) / `nos_pageref(addr)`: recuento de referencias de la página detrás de una dirección de usuario (1 = privada, N = compartida por N procesos), para pruebas.
- `kernel/irq.h`: `irq_save()`/`irq_restore()`, sacados de `process.c` y compartidos con `pmm.c`/`vmm.c`.
- Pruebas 22–24 del selftest (24 pruebas en total): las escrituras del padre y del hijo siguen siendo privadas en los dos órdenes, con el recuento en 2 después de `fork()` y en 1 después de la primera escritura; tres generaciones comparten una página y el recuento va 3 → 2 → 1 a medida que el más joven y luego el proceso intermedio salen sin escribir, con el contenido de la página intacto; cuatro hijos reescriben cuatro páginas compartidas durante unos 300 ms cada uno bajo desalojo por temporizador, y el padre termina con su propio contenido y un recuento de 1 en cada página.
- Documentación de la fase: una sección "Copy-on-write fork()" en `docs/memory.md` (el bit `VMM_COW`, el recuento de referencias, lo que hacen `fork()` y el manejador de fallos de página, `CR0.WP`, lo que libera `process_exit()` y lo que todavía se pierde), `SYS_PAGEREF` en `docs/syscalls.md` y actualizaciones de `docs/scheduler.md`, `docs/security.md` y `docs/testing.md` (pruebas 22 a 24, 24 pruebas en total).
- `.claude/skills/de-ai-writing/`: skill del proyecto para reescribir texto sin las señales de escritura de IA catalogadas en la guía "Signs of AI writing" de Wikipedia (`SKILL.md` con el flujo de trabajo, `references/signs.md` con el catálogo completo y una corrección para cada señal). `CLAUDE.md` gana una sección que exige que el texto público (README, CHANGELOG, CONTRIBUTING, comentarios de código, publicaciones en redes, plantillas de issues) pase por ella; los hechos, números y afirmaciones no cambian. No se añadió el escáner opcional `scripts/check_ai_signs.py`; la pasada manual por `references/signs.md` es el respaldo. Todavía no se ha aplicado a la documentación existente.
- Plantillas de issues de GitHub en `.github/ISSUE_TEMPLATE/` (informe de error, petición de función, informe de arranque/compatibilidad).
- `CONTRIBUTING.md`: guía de contribución con la política de pull requests. Los PR tienen que estar generados por IA, y el commit debe demostrarlo con un trailer `Co-Authored-By` que nombre la herramienta de IA (Claude Code lo añade automáticamente); los PR sin el trailer se cierran, y el código que se lee como escrito a mano a pesar de él se devuelve para rehacerlo. También lista qué leer antes de abrir un PR (`CLAUDE.md`, `ROADMAP.md`), la expectativa de compilar y arrancar en local y qué tipos de contribuciones son bienvenidas.

### Cambiado
- `process_exit()` ahora suelta la referencia del proceso que sale a cada una de sus páginas de usuario, así que una página se libera cuando ya ningún proceso la mapea (la parte de páginas de datos de 23-A/23-C del ROADMAP, adelantada a la Fase 21). El directorio de páginas y las tablas de páginas todavía se pierden (23-B). La liberación, el borrado de `cr3` y el marcado del hueco como libre se hacen en una sola sección con interrupciones desactivadas, y un hueco reclamado por `fork()`/spawn empieza con `cr3 = 0`, así que matar un proceso a medio construir nunca recorre el directorio del ocupante anterior.
- CR0.WP se activa junto con la paginación, así que una escritura en ring 0 a través de una PTE de usuario de solo lectura falla (y se resuelve si es copy-on-write) en lugar de escribir en el marco compartido.
- `vmm_map_user_page()` ahora es un envoltorio de `vmm_map_user_page_flags()`; nueva `vmm_get_user_pte()`.
- ROADMAP.md: la Fase 26 gana la subfase 26-E (controlador de teclado USB HID) y el evento de entrada canónico, que era 26-E, pasa a ser 26-F y se llama **Deflection**; la Fase 27 se divide en 27-A **Cathode** (API gráfica / controlador de framebuffer) y 27-B **Raster** (lanzador/cuadrícula, la interfaz gráfica entregada en la fase, sobre Cathode).
- `tools/prev/` ahora contiene la instantánea de v0.20.1 (kernel + ramfs compilados desde el tag `v0.20.1`), así que la entrada "previous release" de GRUB de la siguiente versión es una release real.
- ROADMAP.md: la Fase 21 se marca como cerrada; las partes de páginas de datos de 23-A y 23-C se marcan como hechas en el trabajo de la Fase 21.
- `kernel/version.h` sube a `0.21.0`, fase `21` "Copy-on-write fork()".

### Corregido
- `make test-elf` fallaba en el programa que cargara en último lugar cuando `selftest.elf` creció (sus nuevos búferes de prueba alineados a página): `tools/test_elf_load.c` nunca desmapeaba las páginas y los búferes de imagen de cargas anteriores, y sus miles de cargas de fuzzing agotaban el espacio `mmap` de 32 bits del anfitrión. Cada carga ahora se libera antes de la siguiente. El cargador ELF del kernel no estaba implicado.
- `CONTRIBUTING.md`: se eliminó una referencia a un componente (`cathode_host`, SDL2) que no existe en el kernel de BooleOS.
- Los enlaces del repositorio en `README.md`, `docs/quickstart.md` y `docs/setup.md` (página de releases, enlace al código, URL de `git clone`) ahora apuntan a `github.com/BooleSystems/BooleOS`; todavía tenían la ruta anterior a la mudanza.

<!-- entry-sha256: bb97f4bb4eff5345 -->
## [0.20.1] - 2026-09-25 - Parche: el argumento de arranque `debug` funciona; cambio de nombre a BooleOS y mudanza del repositorio

### Añadido
- ROADMAP.md: nueva subfase 26-E (un `input_event_t` canónico que unifica la entrada PS/2 y USB HID), que cierra la Fase 26.
- Tags de release para todas las versiones de este registro: `v0.2.0` a `v0.16.0` se crearon retroactivamente (anotados, en el commit que cerró cada versión, con la fecha original del commit), sumándose a los ya existentes `v0.0.1`, `v0.1.0` y `v0.17.0`–`v0.20.0`. Ahora existen los 26 tags `v0.0.1`–`v0.20.0`.
- Paquetes de release retroactivos para `v0.0.1`–`v0.20.0`, cada uno compilado desde un checkout limpio de su tag: la ISO arrancable (con el nombre que producía la compilación, `nullos.iso`), un `disk.img` FAT16 vacío para las versiones que lo tienen (0.10.0 y posteriores), un `README.txt` por versión que describe lo que hace esa ISO concreta y cómo ejecutarla en QEMU, la documentación original de esa versión sin tocar y una traducción al inglés de la documentación de las versiones en portugués (0.0.1–0.10.0).

### Cambiado
- **El proyecto cambia de nombre de NullOS a BooleOS.** El nombre antiguo era demasiado genérico y ya estaba saturado en GitHub (varios proyectos sin relación llamados "NullOS"). El nuevo nombre hace referencia a George Boole y al álgebra booleana, la base matemática de todos los circuitos digitales.
  - La prosa y el texto de la interfaz (banner de arranque, logo ASCII, `fetch`, entradas de GRUB, README, ROADMAP, `docs/*.md`, `CLAUDE.md`) ahora dicen "BooleOS".
  - Macros/prefijos `NULLOS_*` -> `BOOLEOS_*` (`kernel/version.h`, variables de entorno de compilación, `@BOOLEOS_VERSION@` en `tools/grub.cfg.in`).
  - Artefactos de compilación: `nullos.elf` -> `booleos.elf`, `nullos.iso` -> `booleos.iso`, `/boot/prev-booleos.elf`, zip de release `booleos-X.Y.Z.zip`, etiqueta de volumen FAT `BOOLEOS`; `user/lib/nullos.{c,h}` -> `user/lib/booleos.{c,h}`; `tools/prev/nullos.elf` solo se renombra (el contenido de la instantánea v0.20.0 no se toca).
  - Deliberadamente sin cambios: el prefijo de API `nos_*`/`libnos`/`nosstdio`, los enlaces del repositorio dentro de la documentación (todavía hay que apuntarlos a la nueva ubicación del repositorio), la terminología de `NULL` de C y "null-terminated", y las entradas históricas de este registro.
- El repositorio se mudó a la organización BooleSystems (`github.com/BooleSystems/BooleOS`); se conservaron el historial del proyecto y los tags.
- Se actualizó la atribución de copyright y licencia para reflejar al mantenedor actual.
- El historial de Git se reescribió para la mudanza: se normalizaron la identidad de autor, committer y tagger, el titular del copyright en `LICENSE` y los enlaces del repositorio en la documentación histórica. Todos los hashes de commit cambiaron, así que los hashes citados en notas o issues antiguos ya no se resuelven; los mensajes de commit, las fechas y los nombres de los tags no cambian en lo sustancial.
- `.gitignore` gana `*.log` (los registros serie capturados a mano con `make run ... | tee boot_serial.log` no deberían estar bajo seguimiento; ver Eliminado).
- `kernel/version.h` sube a `0.20.1` (PATCH: sin fase nueva, solo la corrección del argumento de arranque `debug` de abajo); el banner del README se ajusta.

### Corregido
- **El argumento de arranque `debug` de la entrada de GRUB "serial debug mode" no hacía nada.** GRUB lo pasaba y el kernel podía leer la línea de comandos, pero ningún código lo buscaba nunca, así que esa entrada arrancaba exactamente igual que la predeterminada. `hal_boot_init()` ahora activa un indicador global, `g_debug_boot`, cuando la palabra `debug` está en la línea de comandos. Mientras está activo, `kmain` escribe detalle `[DEBUG]` adicional solo en el puerto serie (en la pantalla no cambia nada): la línea de comandos y el mapa de memoria del cargador de arranque región por región, los valores de configuración de arranque que deciden Safe Mode (`fail_count`, umbral, indicador `safemode`, fallo pendiente) y una línea por paso de arranque (ATA, configuración de arranque, PMM, paginación, heap, planificador, FAT16, PCI, ramfs/shell) con el recuento de ticks del PIT. Sin subsistema nuevo y sin asignaciones. Sin el argumento la salida de arranque no cambia. Documentación: `docs/setup.md` ("Debug via serial"), `docs/quickstart.md`, `docs/safemode.md`.

### Eliminado
- `kernel/main.c.save`: un archivo de copia de seguridad del editor que se había subido por error.
- `tools/boot_serial.log`: una transcripción serie de 491 líneas capturada a mano al probar el manejador de fallos de la v0.20.0, subida por error en el pulido de esa versión; sale del seguimiento ahora que `.gitignore` excluye `*.log`.
- Un tag `Untagged` suelto (resto de un borrador de release) que no correspondía a ninguna versión.

<!-- entry-sha256: 5ecea46838deda15 -->
## [0.20.0] - 2026-09-20 - Fase 20: El manejador de fallos lleva a Safe Mode

### Añadido

- **Un fallo reinicia en Safe Mode.** Una excepción de CPU sin manejar terminaba
  antes en una pantalla roja y un bucle `hlt`; ahora `exception_handler()`
  guarda un registro del fallo en el sector de configuración de arranque (LBA 1,
  el mismo que `boot_fail_count`), muestra la pantalla roja durante unos 3 s y
  reinicia la máquina (el pulso del 8042, y luego un triple fallo si no
  responde en unos 0.5 s contados en el PIT en bruto). El siguiente arranque va
  directo a Safe Mode con un banner de fallo (`system crashed: #PF Page
  Fault at EIP 0x...`) y una opción de menú nueva "6. View last crash details"
  (excepción, EIP, código de error, CR2 y los indicadores decodificados para un
  fallo de página, tiempo encendido). El registro (claves `crash_pending`,
  `crash_type`, `crash_eip`, `crash_err`, `crash_cr2`, `crash_ticks`) se da por
  visto con "Reboot normally" y se elimina después del siguiente arranque normal
  completo, así que entrar y salir de Safe Mode nunca lo pierde. Un fallo que no
  se pudo guardar (todavía sin disco, sin sector de configuración) se detiene
  con la pantalla legible, como antes, en lugar de reiniciar. Una segunda
  excepción durante el manejo omite el volcado y va directa al reinicio. El
  nuevo `kernel/crashdump.c/h` contiene el formato del registro y la lógica de
  guardar, cargar y borrar.
- La ruta de guardado no depende de nada que pueda estar roto: E/S ATA solo por
  sondeo (`ata_crash_read_sector`/`ata_crash_write_sector`, `block_*_polled()`
  en la HAL: sin bloqueo, sin IRQ, sin planificador, esperas acotadas, reinicio
  por software de un canal que quedó a mitad de un comando), un búfer estático,
  sin heap. Nuevas funciones `bootcfg_buf_*` (el almacén de texto sobre un búfer
  explícito, números hexadecimales, `bootcfg_remove()`),
  `timer_poll_delay_ms()` (nuevo `kernel/timer.c/h`), `power_reboot_request()`
  (separado de `power_reboot()`), `exception_name()`.
- Una traza temporal, solo por el puerto serie, de cada paso del `probe()` de
  ATA (`[ATADBG]`, marcada `TEMP-DEBUG(ata-probe)` en `kernel/drivers/ata.c`) se
  queda en el kernel para cazar el raro "no disk" intermitente al arrancar (ver
  `PROGRESS.md`); solo escribe en el puerto serie.
- **Comando de shell `crash <de|pf|gpf>`**, una herramienta de depuración que
  falla a propósito (#DE, una lectura de `0xDEADBEEF`, #GP) para poder probar
  toda la cadena repetidamente con `make run-reboot-test`. Documentado en
  `docs/safemode.md`.
- `tools/boot_serial.log`: una transcripción serie capturada a mano del comando
  `crash` ejercitando los tres tipos de fallo, añadida al árbol durante las
  pruebas de esta fase y que más tarde se vio que se había subido por error
  (eliminada en la 0.20.1).

### Cambiado

- **Hoja de ruta renumerada:** la fase del manejador de fallos tomó el número
  20, así que todas las fases previstas posteriores subieron en uno (`fork()`
  con copy-on-write es ahora la 21, `unlink()` la 22, la liberación de memoria
  la 23, `e1000` la 24, AHCI la 25, xHCI la 26, framebuffer/interfaz gráfica la
  27, la retirada de llamadas al sistema la 28, la segunda pasada de auditoría
  la 29, el pulido la 30 y el port de DOOM la 31). Se actualizaron las
  referencias en `ROADMAP.md`, `PROGRESS.md`, la documentación y los
  comentarios del código; las entradas antiguas del CHANGELOG conservan los
  números de su época.
- `power_reboot()` se dividió: `power_reboot_request()` solo pulsa la línea de
  reinicio.
- Documentación: `docs/safemode.md` (el manejador de fallos, el formato del
  registro, el flujo, cómo probarlo), `docs/kernel.md`, `docs/hal.md` (la E/S
  de bloques por sondeo), `docs/shell.md` (`crash`), `docs/testing.md` (la
  prueba manual de fallos), `docs/setup.md` (`make run-reboot-test` para la
  prueba de fallos) y el README.

<!-- entry-sha256: 0420fa271fe0f626 -->
## [0.19.0] - 2026-09-20 - Fase 19: SDK / experiencia de desarrollo de apps

### Añadido

- **`exec()` ejecuta programas desde FAT16**, no solo desde el ramfs incluido
  en la ISO. El programa se busca con `vfs_open()`, la misma búsqueda que usa
  cualquier apertura de archivo: primero el ramfs (así que un archivo del disco
  nunca puede tapar a un programa del sistema) y luego FAT16 resuelto contra el
  cwd del llamador, así que `run dir/prog.elf` funciona. Un programa de FAT16 se
  lee entero del disco según el tamaño de su entrada de carpeta (como mucho
  192 KB) en un búfer temporal del heap, se carga y se libera; la ruta del
  ramfs sigue sin copias. El formato en disco no cambia.
- **SDK para escribir programas fuera del árbol del kernel:** `sdk/hello.c` (la
  plantilla) y `sdk/Makefile`, que compila cada `*.c` en `build/<name>.elf`
  reutilizando las opciones de compilador, el script de enlazado
  (`user/link.ld`) y las fuentes de biblioteca del propio sistema, y
  `make inject PROG=<name>` para copiar el resultado a `build/disk.img` sin
  volver a generar la ISO. Nueva guía `docs/sdk.md` para quien escribe un
  programa (reglas, compilación, ejecución, la biblioteca, `printf`).
- **La familia `printf` en libnos** (`user/lib/nosstdio.c`, 253 líneas nuevas):
  `printf`, `vprintf`, `sprintf`, `snprintf`, `vsnprintf` con los nombres de la
  libc estándar: `%d %i %u %x %X %c %s %p %%`, los indicadores
  `- 0 + space`, ancho y precisión (también `*`), `h`/`hh`/`l`. Sin coma
  flotante, sin 64 bits, sin `#`. Un objeto aparte que solo se enlaza en los
  programas que lo usan.
- **`make test-elf`** (`tools/test_elf_load.c`, 151 líneas nuevas): una prueba
  en el anfitrión del `kernel/elf.c` real sobre cada programa de usuario
  compilado, más truncado, fuzzing de cabeceras y cabeceras hostiles hechas a
  propósito.
- selftest: tres pruebas nuevas (exec de un programa que solo existe en FAT16;
  programas mal formados, truncados y ausentes rechazados; la familia printf),
  154 líneas nuevas en `user/selftest.c`; 21 pruebas en total.
- `docs/quickstart.md` (124 líneas nuevas) y `docs/sdk.md` (103 líneas nuevas).

### Cambiado

- `elf_load()` (`kernel/elf.c`/`elf.h`) recibe el tamaño del archivo y ya no
  confía en la imagen: la tabla de cabeceras de programa y los datos de archivo
  de cada segmento se comprueban contra él, los segmentos deben estar en
  `[0x00800000, 0x02000000)` y todas las comprobaciones usan aritmética de 64
  bits para que un campo de 32 bits no pueda dar la vuelta. Todas las cabeceras
  se validan antes de mapear nada. Esto también cierra el punto
  "`elf_load` never receives the file size / `page_end` overflow" del plan de la
  Fase 28. `exec()`/`exec.h` transmiten el tamaño.
- El heap del kernel se amplía a 256 KB al inicializarse, y `heap_expand()`
  toma exactamente la página física en `heap_end` (`pmm_alloc_page_at()`, nueva
  en `kernel/memory/pmm.c/h`) en lugar de la libre más baja: las direcciones
  virtuales del heap son las físicas con mapeo de identidad (ver Corregido). El
  heap ya no puede crecer una vez que existen procesos, un límite anotado en
  `PROGRESS.md` para la Fase 22.
- `tools/Makefile`: los ELF de usuario tienen el objetivo `user` como
  prerrequisito solo de orden, así que cualquier objetivo que los necesite
  compila `user/` primero.
- `tools/prev/` contiene la compilación v0.18.0 (la entrada de GRUB "previous
  release" de esta versión).
- Documentación puesta al día para esta fase: `docs/testing.md` (el selftest de
  21 pruebas y `make test-elf`), `docs/filesystem.md` (`exec()` como consumidor
  de `vfs_open()` y el riesgo del búfer compartido), `docs/syscalls.md`
  (resolución de nombres de `SYS_EXEC` / `SYS_EXEC_PIPE`), `docs/security.md`
  (el cargador ELF no confía en el archivo), `docs/shell.md` (`run` de un
  programa FAT16), `docs/setup.md` (`make test-elf`, la regla solo de orden) y
  el README (lista de archivos, lista de documentos, `make test-elf`).
- `CLAUDE.md`: una lista de control "Definition of Done" (literal, no prosa)
  arriba: lo que hay que hacer en cada commit de subtarea (un rastro en
  `docs/TODO.md`, una entrada `[Unreleased]` en el CHANGELOG) y en el commit de
  cierre de una fase (la entrada consolidada del CHANGELOG como punto
  bloqueante, README, ROADMAP, `version.h`, el TODO convertido en documentación
  real, PROGRESS, tabla de llamadas al sistema, selftest), que termina con "lee
  esta lista punto por punto contra el estado real de los archivos"; además de
  las convenciones de release: cada versión mezclada en `main` recibe un tag
  anotado `vX.Y.Z`, `make snapshot` se ejecuta en el árbol etiquetado y
  `tools/prev/` se vuelve a subir a `nightly`, y se publica una GitHub Release
  con un zip listo para ejecutar (ISO arrancable, una imagen de disco vacía, un
  README con el comando de QEMU): una versión no está publicada solo con el
  tag.
- `ROADMAP.md`: se anota una fase propuesta "Crash handler leads into Safe
  Mode" (sin número, fuera del orden de prioridad hasta que tenga sitio): un
  fallo del kernel guarda su volcado en el sector de configuración de arranque,
  reinicia solo y acaba en Safe Mode con el motivo y una opción "view last
  crash".
- Documentación dividida por público: el nuevo `docs/quickstart.md` cubre solo
  "descarga un zip de release, instala QEMU, ejecuta un comando" (sin cadena de
  herramientas, sin Docker, sin compilar), y `docs/setup.md` ahora es solo para
  desarrolladores. `setup.md` se volvió a comprobar contra `tools/Makefile` y
  los scripts: ahora dice que el Makefile ejecuta `grub2-mkrescue` (el nombre
  de Fedora) y que el script de Docker no instala ni `dosfstools` ni `python3`
  (ambos sin verificar), documenta `make disk`, `make snapshot`, las opciones
  exactas de `make run` (incluido `-display sdl`), el menú de GRUB de cuatro
  entradas, que el argumento de arranque `debug` se lee pero todavía no se usa,
  y añade una sección "Branches and versions" (`main` = última release con tag
  anotado, `nightly` = trabajo diario, el sufijo `-nightly`, `tools/prev/`).
  `README.md` y `docs/kernel.md` ahora enlazan el documento correcto en cada
  caso.
  Seguimiento: los números de versión en el texto explicativo del inicio rápido
  son ahora los marcadores `vX.Y.Z` (actual) y `vA.B.C` (release anterior) en
  lugar de valores fijos; la sección de instalación de QEMU cubre Linux, macOS
  (Homebrew, MacPorts) y Windows por igual; una sección nueva explica cómo
  ejecutar la ISO y la imagen de disco en otras máquinas virtuales (requisitos
  generales, más VirtualBox y VMware Workstation/Player paso a paso, incluida
  la conversión única de raw a VDI/VMDK; es orientación general, no verificada
  por el proyecto); y `setup.md` ahora explica cómo cambiar a la rama `nightly`
  para compilar la versión de desarrollo.

### Corregido

- Un fallo de página del kernel (`#PF` dentro de
  `vmm_get_user_phys_from_dir`) cuando el heap tenía que crecer después de que
  existiera un proceso. `heap_expand()` mapeaba `heap_end`, una dirección dentro
  del rango con mapeo de identidad de 4 a 8 MB, a la página física libre más
  baja, lo que redirigía la vista del kernel de la página física en esa
  dirección; si contenía el directorio o la tabla de páginas de un proceso, el
  kernel leía a través de él el contenido de otra página. Latente desde que el
  heap y los procesos compartían ese rango; lo destapó el primer `kmalloc` lo
  bastante grande como para ampliar el heap después del arranque (un `exec()`
  desde FAT16).
- `make run` (o cualquier objetivo que necesite los programas de usuario) justo
  después de `make clean` fallaba con "No rule to make target
  ../build/user/init.elf"; ahora compila `user/` primero.

<!-- entry-sha256: 00a50fed56a209d9 -->
## [0.18.0] - Fase 18: Base de seguridad y portabilidad (HAL, msg(ID), Safe Mode)

### Añadido
- **Capa de abstracción de hardware** (`kernel/hal.h`, `kernel/hal.c`,
  `docs/hal.md`): una interfaz neutra respecto a la arquitectura sobre los
  controladores existentes, como envoltorios finos que reenvían (los
  controladores no se reescribieron).
  - Consola: `console_putc`, `console_puts`, `console_put_hex`,
    `console_put_dec`, `console_set_color`, `console_clear`,
    `console_set_cursor`, `console_color_t` (`CONSOLE_*`).
  - Entrada: `input_poll_key`, `input_poll_raw`, `input_flush`.
  - Dispositivo de bloques: `block_read_sector`, `block_write_sector`.
  - Energía: `power_reboot`, `power_shutdown` (accesibles a través de `hal.h`).
  - Información de arranque: `hal_boot_init`, `boot_get_memory_map`,
    `boot_get_module`, `boot_get_info_region`, `boot_get_cmdline`,
    `boot_has_flag`, respaldadas por nuevos analizadores Multiboot2 (mapa de
    memoria, línea de comandos) en `kernel/multiboot2.h`. El kernel antes
    ignoraba por completo la línea de comandos (la palabra `debug` de la entrada
    de GRUB "serial debug mode" no se leía nunca).
- **`msg(ID)`**, una tabla central para todo el texto visible para el usuario
  (una sola columna en inglés; no es un sistema de traducción):
  `kernel/messages.h/.c` (279/288 líneas nuevas) para el kernel (registro de
  arranque, errores, volcados, nombres de excepciones, estados de `ps`) y
  `user/lib/messages.h/.c` (85/98 líneas nuevas) para el shell, el editor y
  `cat` (`umsg_id_t`, `UMSG_*`, enlazados solo en esos programas). `msg()` nunca
  devuelve NULL (`"(?)"` para un ID erróneo) y funciona desde el manejador de
  excepciones. La salida no cambia. `selftest`/`forktest` e `init`/`spintest` no
  se migran.
- **Safe Mode** (`docs/safemode.md`), un entorno de recuperación dentro del mismo
  binario del kernel que se ejecuta en ring 0 antes de que existan el PMM, el
  VMM, el heap, el planificador, `exec` y las llamadas al sistema:
  - un almacén de configuración de arranque en un sector en bruto (LBA 1, dentro
    de la región reservada de FAT16, leído y escrito solo a través de la E/S de
    bloques de la HAL, línea mágica `# nullos-config v1`, valores vacíos por
    defecto cuando el sector no es válido, protegido por `reserved_sectors` del
    sector de arranque): `kernel/bootcfg.h/.c` (64/175 líneas nuevas);
  - un contador de fallos de arranque (`boot_fail_count`): se incrementa justo
    después de que el disco esté listo y se reinicia con la primera lectura de
    teclado; con `BOOTCFG_FAIL_THRESHOLD` (3) arranques fallidos seguidos, o con
    `safemode` en la línea de comandos de arranque, el kernel entra en Safe Mode
    en lugar de arrancar;
  - una interfaz de texto (`kernel/safemode.c`, 392 líneas nuevas, búferes
    estáticos, sin heap): reinicio normal (reinicia el contador), un submenú de
    reinicio, información del disco a partir del sector de arranque en bruto y
    un volcado hexadecimal de sectores; de Safe Mode solo se sale reiniciando;
  - un shell restringido de solo lectura (opción de menú 5,
    `kernel/safeshell.c`, 180 líneas nuevas) que inicializa el PMM, el VMM, el
    heap y FAT16 bajo demanda, una vez por sesión, y ofrece `help`, `ls`, `cat`,
    `pwd`, `cd`, `back` llamando directamente a FAT16: sin procesos, sin `exec`;
  - entradas de GRUB "NullOS (Safe Mode)" (indicador `safemode`) y "NullOS
    v<version> (previous release)", que arranca el kernel y el ramfs de la
    última release, guardados juntos en `tools/prev/` bajo seguimiento;
    `make snapshot` guarda ahí la compilación actual (se ejecuta a mano después
    de etiquetar una release, nunca automáticamente). `tools/prev/` contiene la
    compilación v0.17.1.

### Cambiado
- Todo lo que está fuera de los controladores pasa por la HAL: `kmain`,
  `syscall.c`, `process.c`, `scheduler.c`, `exec.c`, `power.c`,
  `memory/{pmm,vmm,heap}.c`, `drivers/pci.c`, todo el acceso a disco en
  `fs/fat16.c` y el manejador de excepciones y las líneas de progreso de
  `idt.c` (la consola de la HAL no tiene estado propio, así que esto no añade
  riesgo ahí). Las llamadas de puesta en marcha de controladores siguen siendo
  directas. La comprobación del número mágico Multiboot de `kmain` pasa por
  `hal_boot_init()`.
- `ata_init()` se ejecuta justo después de activar las interrupciones, antes del
  PMM (se sigue llamando una sola vez), así que el registro de arranque muestra
  `[ATA]` antes que `[PMM]`.
- `pmm_init()` consume el mapa de memoria real del cargador de arranque en lugar
  de un bloque contiguo fijo: solo se liberan las regiones utilizables
  (redondeadas hacia dentro a páginas, se admiten mapas fragmentados), el
  primer MB y el rango de 1 a 4 MB siguen reservados, y `kmain` marca como
  usados el módulo ramfs y el bloque de información Multiboot2 por sus
  direcciones reales. El techo de asignación es un 8 MB explícito
  (`PMM_LIMIT_ADDR`, 2048 páginas): el kernel toca las páginas físicas a través
  de su mapa de identidad de 0 a 8 MB, así que no se entrega nada por encima.
  Es una mitigación de un error previo anotado en `PROGRESS.md` (arreglo: Fase
  22); `[PMM] Total` en el registro de arranque ahora muestra los 8192 KB
  asignables (antes mostraba el antiguo tope de 32768 KB en tiempo de
  compilación).
- `tools/make_disk.sh` pasa `-R 8` a `mkfs.vfat` para que el sector 1 quede
  explícitamente fuera de FAT16 (los discos existentes ya lo tienen: 4 sectores
  reservados).
- `PROGRESS.md` anota dos problemas previos encontrados durante esta fase: el
  kernel escribe en páginas físicas a través del mapa de identidad sin
  comprobar (`elf.c`, `process.c`; Fase 22), y `edit` sin nombre de archivo no
  puede guardar (Ctrl+S informa el engañoso "saved (no disk)").
- `kernel/version.h`: `0.18.0`, fase `18`, "Safety/portability foundation".

### Corregido
- `pmm_free_pages()` informaba de más en el total de páginas desde la Fase 2:
  `pmm_used` empezaba en 0 mientras el mapa de bits empezaba con todo usado, así
  que liberar una región lo volvía negativo (el registro de arranque antiguo
  mostraba `Free: 61440KB` para `Total: 32768KB`). Ahora empieza en el total; lo
  libre al arrancar son 1024 páginas (4096 KB), la cifra real.

<!-- entry-sha256: 88390aa5d6f86d15 -->
## [0.17.1] - Parche de documentación: huecos del cierre de la v0.17.0 + reestructuración del ROADMAP

### Corregido
- README.md/PROGRESS.md: "For planned Phases 17–31" corregido a "17–30" (el ROADMAP se reestructuró para terminar en la Fase 30, el port de DOOM, con la v1.0.0 cerrándose justo después).
- README.md: `make run` documentado como que conserva `-no-reboot`; los nuevos objetivos `make run-reboot-test`/`make inject` de `[0.17.0]` documentados en la sección "Build and run".
- docs/testing.md: el bloque de salida esperada del selftest se actualizó a la salida real de 18/18 pruebas introducida en `[0.17.0]` (todavía mostraba el antiguo bloque 13/13).

### Cambiado
- PROGRESS.md: anotado que la entrada de GRUB de respaldo permanente "NullOS vX.Y.Z (anterior)" que CLAUDE.md exige en cada merge a `main` en realidad nunca se implementó para los merges de `v0.16.0`/`v0.17.0`, y queda pendiente para la Fase 18-B del ROADMAP.

<!-- entry-sha256: 0fb74f1393701226 -->
## [0.17.0] - Fase 17: Limpieza A (correcciones de auditoría, herramientas de libnos/shell, infraestructura de pruebas y compilación)

### Añadido
- **Gestión de energía** (`kernel/power.c/h`): `power_reboot()` pulsa la controladora 8042 (`0xFE` → puerto `0x64`) después de vaciar su búfer de entrada, e imprime un mensaje de fallo si la máquina sigue funcionando después; `power_shutdown()` encuentra la función de gestión de energía PIIX4 (8086:7113) con `pci_find_device()` y escribe SLP_EN/SLP_TYP=0 en su registro de E/S `PM1a_CNT` (ACPI S5, funciona en QEMU). `SYS_REBOOT (31)`/`SYS_SHUTDOWN (32)` y los comandos de shell `reboot`/`shutdown`.
- `pci_find_device(vendor, device, &bus, &dev, &fn)` y `SYS_PCI_FIND (33)` / `nos_pci_find()`, para que `selftest` pueda buscar un dispositivo concreto (Intel 440FX, 8086:1237) en lugar de solo "found ≥ 1"; anotado como algo que se espera que se rompa cuando la Fase 24 pase QEMU a `-machine q35`. Las lecturas de BAR PCI ahora son según el tipo de cabecera (tipo 0: 6 BAR, puente de tipo 1: 2, CardBus de tipo 2: 1).
- `fat16_get_path(cluster, out, size)` / `SYS_GETCWD (30)` / `nos_getcwd()` / `pwd` del shell: reconstruye la ruta absoluta de una carpeta recorriendo las entradas `..` y buscando el nombre de cada hijo en su padre, con un tope en `FAT16_PATH_MAX_DEPTH` (16) contra una cadena corrupta.
- `vfs_write_all()` (sustitución del archivo completo, respalda `SYS_WRITE_FILE`) ahora es distinto de `vfs_write()` (escritura en flujo en `fd->pos`, respalda `SYS_WRITE`); `fat16_write_at(parent_cluster, name, pos, ...)` hace la escritura posicional, hace crecer la cadena de clústeres según haga falta, vuelve a buscar la entrada de carpeta en cada llamada y escribe datos → FAT → entrada en ese orden para que un fallo de E/S no pueda dejar una entrada que diga más de lo que se escribió.
- Shell: `cat [file]` (`user/cat.c` ampliado para imprimir un archivo con nombre, o copiar stdin si no se le da ninguno), `cmd < file` / `cmd > file` (`run_redirected()`): el shell abre el archivo y lo pasa como fd por el mismo `SYS_EXEC_PIPE` que usa el operador de tubería (solo programas externos, no se puede combinar con `|`, los comandos internos no se pueden redirigir).
- `user/lib/nullos.c/h` gana funciones auxiliares de cadenas y memoria con nombres estándar (`memcpy`/`memset`/`memmove`/`memcmp`/`strlen`/`strcmp`/`strncmp`, más `nos_uitoa`), necesarias porque el propio GCC puede emitir llamadas a `memcpy`/`memset`/`memmove` (copias de structs, reconocimiento de bucles); las `mem*` usan `rep movsb`/`rep stosb` para que GCC no pueda convertir la implementación en una llamada a sí misma. Se eliminaron las copias por programa de estas funciones.
- `tools/Makefile`: `make run-reboot-test` (igual que `make run` pero sin `-no-reboot`, para que `reboot` reinicie de verdad el invitado en lugar de parecer un apagado); `make inject FILE=... [NAME=...]` copia un archivo a `build/disk.img` con `mcopy` sin volver a generar la ISO (solo del lado del anfitrión: `exec()` todavía no puede cargar desde FAT16, eso es la Fase 19).
- `docs/TODO.md`: un archivo de apuntes para la documentación que se debe y aún no está escrita, que se vacía en el pulido de cada versión (según la nueva convención "Definition of Done" de CLAUDE.md).
- `user/selftest.c`: 6 pruebas más (18 en total): `SYS_WRITE` acumulando más de 128 bytes a través de un límite de clúster, la comprobación PCI del 440FX, una tubería real de dos procesos (`fork()` + cat con `SYS_EXEC_PIPE`), la corrección de `waitpid` con 3 hijos saliendo a la vez y `mkdir`/`cd`/`pwd` a 3 niveles de profundidad.

### Corregido
- **`vmm_map_page()`/`vmm_map_user_page()` devolvían `void` y se tragaban en silencio una dirección fuera de rango o una reserva de tablas de páginas agotada.** Ahora devuelven `int` (0 éxito, `VMM_ERR_RANGE`/`VMM_ERR_NOMEM`); todos los que llaman (`heap_expand()`, el bucle de la pila de usuario de `exec()`, `elf_load()`, `process_fork()`) comprueban el resultado, y los tres puntos de llamada a `vmm_map_user_page` ahora liberan la página física que ya habían asignado en lugar de perderla en caso de fallo.
- `vmm_map_user_page()` ahora rechaza `virt < 0x800000`: los primeros 8 MB son el mapa de identidad del kernel que comparten los directorios de páginas de todos los procesos, así que un mapeo de usuario ahí lo habría alterado para todos.
- **La fórmula del recuento de páginas de `pmm_init(mem_upper)`, `(1024 + mem_upper) * 1024 / PAGE_SIZE`, desbordaba `uint32_t` con un `mem_upper` grande y daba la vuelta a un recuento de páginas diminuto.** Sustituida por `256 + mem_upper / 4`; ahora, si `total_pages <= 256`, se omite con una advertencia la liberación de memoria por encima de 1 MB.
- `alloc_pid()` usaba un `cli`/`sti` a secas, que volvería a activar las interrupciones demasiado pronto al llamarse desde dentro de la sección `cli` del propio `process_fork()`; se pasó a `irq_save()`/`irq_restore()` (guarda y restaura EFLAGS).
- `process_spawn_user()` ahora reserva su hueco en la tabla de procesos de forma atómica (`cli`/guardar EFLAGS, elegir hueco, marcar `PROCESS_BLOCKED`, asignar pid) igual que ya hacía `process_fork()`, cerrando la carrera ya documentada entre dos spawns concurrentes y el planificador ejecutando un hueco cuyo `esp`/`cr3` aún no estaban montados.
- `fat16_init()` ahora rechaza un BPB con `sectors_per_cluster == 0` antes de usarlo como divisor.
- `fat16_write_file()` rechaza una entrada de carpeta y ya no vuelve a leer el sector de la entrada que `dir_lookup()` acaba de dejar en `dir_buf`.
- `sys_read()` ya no hace eco de un retroceso en una línea vacía, lo que antes borraba el prompt `> ` del propio shell.
- `SYS_READ_RAW` ahora empaqueta un bit de Shift (bit 9) junto al de Ctrl (bit 8), ya que el kernel consume él mismo los scancodes de pulsar y soltar Shift antes de que `user/edit.c` llegue a verlos; `edit.c` gana su propia tabla `sc_map_shift[]`.
- `sys_exec_pipe()` borra la global `exec_arg`, ya que no lleva argumento propio; sin esto, un `arg` sobrante de un `exec()` normal anterior podía llegar al `SYS_GETARG` del proceso nuevo (por ejemplo, un `cat` en tubería que veía un nombre de archivo antiguo en lugar de limitarse a leer su stdin redirigida).

### Eliminado
- Se eliminó la ruta muerta de creación de tareas de kernel, `process_spawn()`/`scheduler_spawn()` y `scheduler_task_bootstrap()` (sin uso desde que los procesos de usuario reales la sustituyeron).
- Se eliminó `tools/run_qemu.sh`, el antiguo script independiente que arrancaba la ISO sin conectar el disco, a favor de `cd tools && make run`; los siguientes pasos que imprime `tools/setup_env.sh` se actualizaron en consecuencia.
- Se quitó `-no-reboot` de las `QEMU_FLAGS` base (se mantiene solo en las nuevas `QEMU_FLAGS_RUN` que usan `run`/`debug`) para que `run-reboot-test` pueda omitirlo.

### Cambiado
- `docs/setup.md`/`docs/kernel.md`/`docs/pipes.md`/`docs/filesystem.md`/`docs/scheduler.md`/`docs/syscalls.md`/`docs/shell.md`/`docs/testing.md`/`docs/pci.md`/`docs/memory.md` actualizados por todo lo anterior; `PROGRESS.md` reorganizado y condensado según su propia regla de mantenimiento de más de 200-300 líneas (el detalle de las fases cerradas se redujo a una línea cada una, con remisión a CHANGELOG.md/README.md).

<!-- entry-sha256: 51454f500582513a -->
## [0.16.0] - Fase 16: tuberías y waitpid de verdad

### Añadido
- **Tuberías entre procesos** (`kernel/pipe.c/h`): una reserva estática fija, `pipe_table[PIPE_MAX]` (`PIPE_MAX=8`, `PIPE_BUF_SIZE=512` bytes cada una), nunca con `kmalloc()`, siguiendo el mismo estilo de array fijo que `process_table`/`g_gate_waiters` y evitando a propósito una segunda asignación de heap sin recuperar además de la fuga conocida de `process_exit()`. Un lector y un escritor por tubería, como el precedente de `g_irq_waiter` en `ata.c`.
- `vfs_fd_t` gana dos etiquetas de backend, `VFS_PIPE_READ`/`VFS_PIPE_WRITE`, y un nuevo `vfs_dup()` que sube el recuento de referencias de una tubería al duplicarla (`fork()`, `SYS_EXEC_PIPE`): hace falta porque una copia en bruto del struct sin él permitiría que el `close()` de un dueño bajara el recuento por debajo del número de copias que de verdad siguen abiertas.
- Lectura y escritura con bloqueo en las tuberías, reutilizando `PROCESS_BLOCKED`/`scheduler_block_current()`: una escritura con el búfer lleno se bloquea en `pipe->write_waiter`, una lectura con el búfer vacío se bloquea en `pipe->read_waiter` (salvo que `write_refs == 0`, en cuyo caso devuelve EOF al momento); cada lado despierta al otro bajo `cli`/`sti` cuando libera espacio o produce datos. La salida del escritor propaga EOF a un lector bloqueado; la salida del lector propaga un error de tubería rota (-1) a un escritor bloqueado.
- `SYS_PIPE (28)` / `nos_pipe(fds)`: crea una tubería y devuelve un fd de lectura y uno de escritura que se usan con `SYS_READ`/`SYS_WRITE` como cualquier otro fd.
- `SYS_EXEC_PIPE (29)` / `nos_exec_pipe(name, stdin_fd, stdout_fd)`: lanza una etapa de tubería sin `fork()`+`dup2()`+`exec()` (que aquí no sirve: el `exec()` de NullOS crea un proceso completamente nuevo en lugar de sustituir la imagen del llamador, la misma razón por la que existió el error de `cwd_cluster` de la Fase 15). `process_spawn_user()` gana un parámetro `start_blocked`, pasado por `scheduler_spawn_user()`/`exec()` igual que `cwd_cluster` en la Fase 15: el proceso nuevo queda en `PROCESS_BLOCKED` hasta que `sys_exec_pipe()` siembra su `fd_table` con los extremos redirigidos y fija `stdin_redirect`/`stdout_redirect` (nuevos campos de `process_t`, por defecto `-1`), y luego llama al nuevo `process_make_ready()` para pasarlo a `PROCESS_READY`.
- `sys_read()`/`sys_write()` resuelven de forma transparente los fd 0/1/2 a través de `stdin_redirect`/`stdout_redirect` cuando están fijados, así que un programa (por ejemplo `user/cat.c`, un sumidero mínimo de tubería que lee stdin y escribe stdout) no necesita saber nada de tuberías.
- Shell: `cmd1 | cmd2` (`run_pipeline()` en `user/shell.c`): los dos lados tienen que ser programas reales del ramfs, no comandos internos (los internos escriben directo a VGA, nunca por el fd 1). El shell cierra sus propias copias de los fds de lectura y escritura de la tubería después de lanzar las dos etapas (si no lo hiciera, el recuento del extremo de escritura quedaría por encima de 0 incluso después de salir el escritor real, dejando colgado al lector para siempre) y llama a `nos_wait()` sobre los dos pids.
- `waitpid` con bloqueo de verdad: `process_t.waiting_for_pid` se fija justo antes de bloquearse y se borra justo después de despertar (dentro de una sola sección `cli`/`sti`, con la misma disciplina que `ata_wait_irq()`); `process_exit()` busca cualquier proceso `PROCESS_BLOCKED` cuyo `waiting_for_pid` coincida y despierta solo a esos. La interfaz de `SYS_WAIT` (que ya era un pid concreto, no "cualquier hijo") no cambia; solo se sustituye la implementación anterior que sondeaba cada 100 ms (`scheduler_sleep_current(10)`).
- `docs/pipes.md`: archivo nuevo con el diseño completo de las tuberías (almacenamiento, protocolo de bloqueo, recuento de referencias y EOF, `SYS_EXEC_PIPE`, prueba manual).
- `user/cat.c`: un sumidero mínimo de tubería, añadido específicamente para tener un segundo extremo real con el que probar `forktest | cat` (los comandos internos como `ps`/`echo` se saltan el fd 1 por completo).

### Corregido
- **`kernel/keyboard.c` no manejaba Shift en absoluto**; se descubrió porque impedía escribir `cmd1 | cmd2` en el shell (`Shift+\` nunca producía `|`, `Shift+5` nunca producía `%`). No había tabla de scancodes con Shift ni seguimiento de pulsar y soltar Shift (solo existía `ctrl_pressed`); cada carácter salía de la única `scancode_map` sin Shift. Se corrigió siguiendo Shift (`0x2A`/`0x36` pulsar, `0xAA`/`0xB6` soltar) y añadiendo una segunda tabla `scancode_map_shift` con los mismos índices. La ruta de scancodes en bruto que usa la tabla `sc_map` propia de `user/edit.c` tiene el mismo hueco y se dejó sin corregir a propósito (fuera de alcance; ver abajo).
- La limpieza de fd de `sys_exit()` ponía `fd_table[slot][j].used` a cero directamente, saltándose `vfs_close()`: inofensivo para ramfs/FAT16 (no hace nada más que ese indicador), pero para las tuberías este era el único sitio donde se liberaban al salir las referencias de un proceso a los extremos de tubería. `sys_exit()` ahora llama a `vfs_close()` por cada fd usado.

### Cambiado
- A la copia en bruto de `fd_table` que ya hacía `SYS_FORK` le sigue ahora `vfs_dup()` en cada entrada duplicada, para que la referencia de un hijo creado con fork al extremo de tubería se cuente correctamente (no hace nada en las entradas de ramfs/FAT16).
- `process_fork()` también copia del padre al hijo los nuevos campos `stdin_redirect`/`stdout_redirect`.

### Eliminado / limitaciones conocidas
- La entrada de scancodes en bruto de `user/edit.c` todavía no admite Shift (escribir una mayúscula o un símbolo con Shift dentro del editor no se ve afectado por la corrección del teclado de esta fase); queda como deuda técnica conocida y necesita su propio arreglo en la ruta en bruto de `keyboard.c` y en la tabla `sc_map` de `edit.c`.
- `SYS_EXEC_PIPE` no tiene parámetro `arg`: los 3 registros de la llamada se gastan en `name`+`stdin_fd`+`stdout_fd`, así que un comando en tubería no puede recibir un argumento de nombre de archivo al estilo `SYS_EXEC` en esta primera versión.

<!-- entry-sha256: 87a2359938f551e9 -->
## [0.15.1] - libnos: biblioteca compartida de envoltorios de llamadas al sistema en espacio de usuario

### Añadido
- `user/lib/nullos.c/h` ("libnos"): un envoltorio fino `nos_*` por llamada al sistema (`nos_write`, `nos_open`, `nos_fork`, `nos_mkdir`, etc.), que hace `int $0x80` con el número `SYS_*` correspondiente incluido directamente desde `kernel/syscall.h` y devuelve lo que el kernel ponga en `eax`, sin lógica añadida ni reintentos. Sustituye seis copias independientes y escritas a mano de los mismos envoltorios que antes estaban duplicadas en `shell.c`, `edit.c`, `forktest.c`, `selftest.c`, `init.c`, `spintest.c`.
- `user/Makefile`: `lib/nullos.c` se compila una vez en `$(BUILD)/lib/nullos.o`, que ahora incluye la línea de enlazado de cada programa junto a su propio `.c`.
- `docs/kernel.md`: nueva sección "User-space syscall library (libnos)" que documenta el diseño y los pasos para añadir un envoltorio para una llamada al sistema nueva (una función en `nullos.c`/`nullos.h`, sin cambios en los programas que no la necesitan).

### Cambiado
- `nos_write`/`nos_read` reciben un argumento `fd` explícito. Los envoltorios que sustituyen tenían `fd` fijado dentro (`1` para escribir, `0` para leer) en algunos programas, aunque las llamadas reales `SYS_WRITE`/`SYS_READ` siempre recibieron `(fd, buf, len)`; `edit.c` y `selftest.c` ya habían llegado por su cuenta a la forma explícita, así que se estandariza en ella.
- `nos_exec(name, arg)` sustituye la antigua división de `shell.c` entre `sys_exec(name)` / `sys_exec_arg(name, arg)` con la firma real de 2 argumentos de la llamada al sistema (`arg` puede ser `NULL`).

### Corregido
- El antiguo ensamblador en línea de `sys_exec(name)` de un solo argumento nunca restringía `ecx`, así que el `sys_exec` del kernel leía como puntero al argumento cualquier basura que hubiera en `ecx`. En la práctica era inofensivo (una dirección inválida solo hacía que `copy_user_str` fallara en silencio), pero queda corregido con la forma unificada de 2 argumentos de `nos_exec` en lugar de conservarse.

<!-- entry-sha256: 0cb1dea06eec0fd6 -->
## [0.15.0] - Fase 15: subcarpetas FAT16

### Añadido
- **Subcarpetas FAT16**: `mkdir`/`cd`, y `touch`/`edit`/`ls` que entienden rutas (por ejemplo `edit docs/notes.txt`). Una subcarpeta es una entrada corriente con `ATTR_DIRECTORY` cuyo `first_cluster` inicia una cadena FAT normal (crece como los datos de un archivo); su primer sector contiene las entradas `.`/`..`. La raíz sigue siendo la antigua región de tamaño fijo sin cadena y sin `.`/`..`.
- Un núcleo compartido de búsqueda, inserción y recorrido de rutas en `kernel/fs/fat16.c`, que sustituye el antiguo recorrido solo de la raíz, para que todas las rutas de código FAT16 pasen por la misma lógica en lugar de duplicarla: `dir_iter_t`/`dir_iter_next_sector()` (avanza por los sectores de una carpeta, raíz o cadena), `dir_lookup()` (el único sitio que construye el nombre de 11 bytes y lo compara), `dir_insert()` (el único sitio que encuentra un hueco libre o borrado y escribe una entrada, ampliando la cadena de una subcarpeta con `fat16_alloc_cluster()` cuando está llena), `resolve_path()` (recorre una ruta separada por `"/"` con `dir_lookup()`, deteniéndose justo antes del último componente), `fat16_flush_fat()`, `fat16_free_chain()`. `fat16_find`, `fat16_create`, `fat16_mkdir`, `fat16_readdir`, `fat16_resolve_dir` son ahora envoltorios finos sobre este núcleo.
- `process_t.cwd_cluster` (`kernel/process.h`): la carpeta actual del proceso (0 = raíz). Se copia del padre al hijo en `process_fork()`. `exec()` gana un parámetro `cwd_cluster` explícito (`kernel/exec.c/.h`), pasado por `scheduler_spawn_user()`/`process_spawn_user()`, para que `run`/`edit` (que crean un proceso completamente nuevo, no un fork del llamador) también hereden el cwd del proceso que lanza en lugar de empezar siempre en la raíz.
- `SYS_CHDIR (26)` / `chdir(path)`: cambia el `cwd_cluster` del llamador, solo si el éxito está confirmado (`fat16_resolve_dir()` devuelve 1); ningún camino de fallo lo toca.
- `SYS_MKDIR (27)` / `mkdir(path)`: crea una carpeta; es idempotente si ya existe una carpeta con ese nombre y falla si existe un archivo.
- La firma de `SYS_READDIR` cambió para recibir un argumento de ruta opcional (NULL o vacío = cwd del llamador); una ruta dada se resuelve con `fat16_resolve_dir()` antes de imprimir nada, y una ruta que no se puede resolver se informa sin caer al cwd. La salida de `ls` ahora marca las carpetas con `<DIR>` en lugar de un tamaño en bytes.
- `user/selftest.c`: cuatro pruebas nuevas (`mkdir`, ida y vuelta de escritura y lectura de un archivo dentro de una subcarpeta, `fork()` que hereda `cwd_cluster`, archivos de subcarpeta que no se cuelan en la raíz), que dejan la suite en 11/11. Los nombres de los archivos de prueba se cambiaron a propósito para que tengan codificaciones FAT 8.3 distintas (`st_root.txt`/`st_sub.txt`/`st_mark.txt`) después de que una revisión anterior con nombres `selftest_*.txt` chocara (ver Corregido).
- `docs/setup.md`: lista de paquetes manual para Arch Linux y una sección para Windows/macOS que documenta la vía de `tools/docker_build.sh` (sin probar en ninguna de las dos plataformas, marcada como tal).

### Corregido
- **`to_8_3()` perdía la extensión de cualquier nombre base de más de 8 caracteres** (por ejemplo, `"selftest_tmp.txt"` → `"SELFTEST"` en lugar de `"SELFTEST.TXT"`): el bucle del nombre base dejaba de recorrer en el tope de 8 caracteres sin mirar más adelante en busca de un `.` real. Ahora sigue recorriendo (sin escribir) pasado el tope hasta encontrar el `.` o el final de la cadena. Esto ya había provocado una colisión real: `selftest_tmp.txt`/`selftest_sub.txt`/`selftest_fork_marker.txt` quedaban todos con el mismo nombre en disco, `SELFTESTTXT`, causando un falso fallo en la comprobación de aislamiento de subcarpetas de `user/selftest.c` (corregido renombrando los archivos de prueba, no cambiando más la regla de truncado: es una limitación propia de 8.3).
- `to_8_3(".")`/`to_8_3("..")` ahora se tratan como caso especial desde el principio en lugar de pasar por la división normal de nombre y extensión, que tomaba el `.` inicial como separador de extensión y producía bytes erróneos para los dos; sin esto, `resolve_path()` nunca podía coincidir con las entradas `.`/`..` que escribe `fat16_mkdir`, lo que rompía `cd .`/`cd ..` en todas las subcarpetas.
- **`g_irq_fired` (`kernel/drivers/ata.c`) ahora se reinicia en el momento en que se emite un comando ATA nuevo** (`ata_read_sector`/`ata_write_sector`, para `CMD_READ`/`CMD_WRITE`/`CMD_FLUSH`), no solo cuando termina una espera. Se encontró por un error intermitente durante las pruebas de esta fase: las unas 65 lecturas de arranque de `fat16_init()` van por el camino de sondeo (todavía no hay proceso actual) y nunca consumen `g_irq_fired`, así que una IRQ de finalización real de una de ellas podía quedarse ahí hasta que una espera posterior, esta sí por IRQ, la tomaba como la finalización de su propio comando y volvía sin haber esperado de verdad.
- `run`/`edit` (`exec()`/`SYS_EXEC`) antes siempre arrancaban el proceso nuevo en la raíz sin importar el cwd del llamador, a diferencia de `fork()`, que ya lo heredaba; se encontró durante las pruebas manuales de esta fase.
- Un clúster de carpeta recién asignado ahora se pone a cero explícitamente sector a sector antes de escribir `.`/`..` en él, para que los datos sobrantes de un clúster reutilizado no puedan leerse como entradas reales en el primer recorrido.

### Cambiado
- `fat16_find`/`fat16_create`/`fat16_mkdir`/`fat16_resolve_dir` reciben ahora un parámetro explícito de clúster de carpeta (cwd) y resuelven las rutas relativas contra él; `vfs_open`/`vfs_create` (`kernel/fs/vfs.c`) pasan el `cwd_cluster` del llamador. `vfs_fd_t` guarda en caché `parent_cluster` + el último componente de la ruta al abrir o crear, en lugar de la ruta completa, para que un `vfs_write()` posterior no dependa del cwd del proceso en el momento de escribir (que podría haber cambiado con `cd` desde que se abrió el archivo).
- `fat16_write_file(parent_cluster, name, buf, len)` ahora recibe un clúster padre ya resuelto y un solo componente final de la ruta en lugar de una ruta completa.
- Política de colisión de nombres: `fat16_create` falla si ya existe una carpeta con ese nombre; `fat16_mkdir` falla si ya existe un archivo con ese nombre (los dos siguen siendo idempotentes para una entrada existente del mismo tipo).
- Los números de fase del ROADMAP a partir de la 15 se desplazaron en uno: las subcarpetas FAT16 estaban previstas como "Phase 17", pero llegaron antes que las dos fases relacionadas con procesos (tuberías, fork con copy-on-write) que las precedían en la lista, y tomaron el siguiente hueco de fase completada disponible (15); esas dos se renumeran como 16/17.

<!-- entry-sha256: 40385bf3e4721035 -->
## [0.14.2] - Correcciones de la auditoría de documentación, LICENSE, convención de regla de push, `make debug`

### Añadido
- `LICENSE`: archivo de licencia MIT (antes el README solo decía "MIT" sin ningún archivo de licencia en el repositorio).
- `tools/Makefile`: nuevo objetivo `make debug` que usa `qemu-system-i386` (no `qemu-system-x86_64`) con `-s -S` para GDB; el gdbstub del binario x86_64 de QEMU siempre envía por el cable el conjunto de registros de 64 bits sin importar `-cpu`, y GDB lo rechaza con "g packet reply is too long"; el binario i386 informa i386 normal, como se espera. `make run` no se ve afectado y sigue usando `qemu-system-x86_64`.
- `.gitignore`: artefactos de editor e IDE (`.vscode/`, `.idea/`, `*.swp`/`*.swo`, `*~`, `.DS_Store`, `Thumbs.db`).
- `CLAUDE.md`: nueva sección "Regra de push" (el push a la rama de trabajo requiere que la tarea haya cambiado al menos un archivo `.c`/`.h`/`.asm`; los cambios solo de documentación no provocan un push salvo que corrijan retroactivamente una versión ya subida) y un flujo de CHANGELOG "`[Unreleased]`" refinado: el trabajo intermedio se acumula bajo `[Unreleased]` y `kernel/version.h` solo se sube cuando el usuario pide explícitamente cerrar una versión, lo que sustituye la regla anterior de subir PATCH de inmediato en cada tarea pequeña.

### Corregido
- `docs/setup.md`: se corrigieron varias afirmaciones desactualizadas o erróneas encontradas al auditar contra los scripts reales: el compilador cruzado tiene que ser `i686-elf-gcc` (32 bits), no `x86_64-elf-gcc` como sugería el texto antiguo; la sección de Docker ahora describe el `tools/docker_build.sh` real del proyecto en lugar de una imagen genérica `ghcr.io/osdev/osdev-env`; las instrucciones de crosstool-ng apuntan a `i686-unknown-elf` en lugar de `x86_64-unknown-elf`.
- `docs/kernel.md`: la sección "Using the ramfs" describía `tools/mkramfs` como "por implementar" y daba pasos de compilación manuales; se corrigió para reflejar que `tools/make_ramfs.py` está totalmente implementado y ya conectado a `make`/`make all`, y se sustituyó por los pasos reales para añadir un programa de usuario nuevo al ramfs.
- `README.md`: la línea de licencia ahora enlaza al nuevo archivo `LICENSE` en lugar de limitarse a nombrar "MIT".

<!-- entry-sha256: d59bcdd63e1fa80c -->
## [0.14.1] - Reorganización de la documentación + herramienta selftest

### Añadido
- `user/selftest.c`: una suite automática de pruebas de regresión (`run selftest` desde el shell) que cubre crear, escribir y leer archivos con `SYS_CREATE`/`SYS_WRITE_FILE`/`SYS_READ`, `fork()`+`SYS_WAIT` y el recuento de dispositivos de `SYS_PCI_LIST`: un resultado PASS/FAIL en lugar de probar a mano `touch`/`edit`/`ls`/`fork` después de cada cambio en el kernel.
- `docs/kernel.md`, `docs/memory.md`, `docs/scheduler.md`, `docs/syscalls.md`, `docs/filesystem.md`, `docs/security.md`, `docs/pci.md`, `docs/shell.md`, `docs/testing.md`: documentación técnica por sistema separada del `README.md`, un archivo por subsistema.
- `kernel/drivers/pci.c`/`pci.h`: `pci_device_count()`, que devuelve el recuento del último `pci_scan_bus()` sin volver a escanear, para que un llamador pueda comprobar si "encontró algo" sin analizar la salida de texto VGA.

### Cambiado
- `README.md` se reestructuró como un índice ligero: resumen corto, banner de versión, una tabla solo con las fases *completadas*, enlaces a `ROADMAP.md` (nuevo; la planificación de fases futuras se mudó ahí) y a cada `docs/<subject>.md`, instrucciones de compilación y licencia. La sección detallada de planificación de las Fases 15-21, que estaba dentro del README, se movió a `ROADMAP.md` sin cambiar el contenido.
- `kernel/syscall.c`: `SYS_PCI_LIST` ahora devuelve `pci_device_count()` en lugar de `0` siempre.
- `CLAUDE.md`: documenta la nueva división README/ROADMAP/docs y el esquema de versiones `MAJOR.MINOR.PATCH` (MINOR reservado solo para el número de una fase completada; PATCH para trabajo intermedio, como reorganizar documentación, herramientas de prueba o pequeñas funciones aditivas, que no toca MINOR/`NULLOS_PHASE`).
- Esta release es en sí un PATCH bajo ese nuevo esquema (`0.14.0` → `0.14.1`): ninguna fase nueva, solo la división de la documentación y `selftest.c`/`pci_device_count()`.

<!-- entry-sha256: b7bb4d22c56fc748 -->
## [0.14.0] - Fase 14: endurecimiento de la seguridad de memoria del kernel

### Añadido
- `PROGRESS.md`: nuevo archivo de memoria de trabajo para sesiones futuras: estado de la fase actual, decisiones de arquitectura poco obvias y deuda técnica conocida, sin duplicar a propósito el contenido del README.
- `kernel/version.h`: única fuente de verdad para la cadena de versión (`NULLOS_VERSION`/`NULLOS_PHASE`/`NULLOS_PHASE_DESC`, compuestas en `NULLOS_BANNER`/`NULLOS_SHORT_BANNER`); el banner de arranque de `kernel/main.c`, `fetch`/`uname` de `user/shell.c` (incluido directamente porque son macros de texto sin tipos del kernel) y `tools/grub.cfg` (generado al compilar desde un nuevo `tools/grub.cfg.in`) lo leen todos en lugar de fijar cada uno la cadena de versión.
- `kernel/syscall.c`: `user_ptr_valid()`/`copy_from_user()`/`copy_to_user()`: confirman que todo el rango `[addr, addr+len)` está mapeado **y** lleva `VMM_USER` (mediante la nueva y más estricta `vmm_get_user_phys_from_dir()`) antes de tocar un solo byte. `sys_write`, `sys_read`, `sys_write_file` y `sys_meminfo` se reconectaron para pasar por ellas, cerrando 4 errores confirmados de lectura/escritura arbitraria de memoria de ring 3 → ring 0 en los que un proceso podía apuntar una llamada al sistema a la memoria del propio kernel con mapeo de identidad (heap, tablas de páginas) para leerla o corromperla.
- `kernel/memory/vmm.c`/`vmm.h`: `vmm_get_user_phys_from_dir()`, como la ya existente `vmm_get_phys_from_dir()` pero además exige `VMM_USER` en la PDE y en la PTE, no solo "present" (el directorio de páginas de cada proceso clona las PDE0/PDE1 del kernel, así que esa región siempre está "present" en todas partes pero nunca `VMM_USER`).
- `kernel/memory/heap.c`: `kmalloc()` ahora rechaza de entrada cualquier `size > HEAP_MAX - HEAP_START`, antes de la aritmética de "alinear a 4 bytes" (`size + 3`), que de otro modo podría desbordarse en silencio con un tamaño cercano a `UINT32_MAX` y devolver un bloque mucho más pequeño del pedido.

### Corregido
- `kernel/syscall.c`: `user_kptr()` (la función auxiliar de resolución de bytes detrás de la copia de nombres de archivo y argumentos de `sys_open`/`sys_create`/`sys_exec`/`sys_getarg`) ahora resuelve mediante `vmm_get_user_phys_from_dir()` en lugar de la más laxa `vmm_get_phys_from_dir()`, cerrando el mismo hueco de divulgación de memoria del kernel en esas cuatro llamadas sin cambiar ninguno de sus puntos de llamada.
- `sys_open`: se eliminó salida de depuración sobrante.

<!-- entry-sha256: 8f9734d753e2e6cd -->
## [0.13.0] - Fase 13: fork()

### Añadido
- `process_fork()` (`kernel/process.c`): duplicación completa (no copy-on-write) del espacio de direcciones: un directorio de páginas nuevo, una página física nueva por cada página realmente mapeada en el padre (código/datos/pila) y una entrada duplicada en la tabla de fd por cada archivo abierto. Reclama de forma atómica un hueco libre de la tabla de procesos bajo `cli`/`sti` (pid asignado y estado puesto a `PROCESS_BLOCKED` en un solo paso ininterrumpible), para que dos `fork()` concurrentes no puedan chocar en el mismo hueco.
- Reanudación del hijo mediante una pila de kernel fabricada: el marco de 13 palabras capturado en la entrada de la llamada del padre (8 registros de `pusha` + el marco de trap ring3→ring0 de la CPU) se copia en la pila del hijo con `eax` forzado a 0, y la dirección de retorno apunta a una nueva etiqueta `isr128_resume` en `isr.asm` (justo antes del `popa`/`iret` existente) en lugar de la función de arranque normal. El primer cambio del planificador hacia el hijo cae en `isr128_resume` y reanuda en ring 3 en la instrucción siguiente a la llamada `fork()` del padre con `eax=0`.
- `g_syscall_frame` (`kernel/syscall.c`): lo fija `isr128` justo después de `pusha`; `sys_fork()` lo copia a un búfer local como su primerísima acción (antes de cualquier cosa desalojable) para que la entrada de llamada de otro proceso no pueda sobrescribirlo a media copia.
- `SYS_FORK` (25): `fork() → child pid (parent) / 0 (child) / -1`. Cuando `process_fork()` tiene éxito, duplica `fd_table[parent_slot]` en `fd_table[child_slot]` (una copia superficial: cada fd lleva después su propia posición de lectura y escritura de forma independiente, no la semántica de desplazamiento compartido de POSIX).
- `user/forktest.c`: llama a `fork()` e imprime si es el padre o el hijo.
- `CLAUDE.md`: nueva sección "Documentação" que exige actualizar el README como parte de la misma tarea siempre que se complete una fase o función y se confirmen las pruebas.

Limitaciones conocidas y explícitamente fuera de alcance, documentadas en comentarios del código: `process_spawn()`/`process_spawn_user()` todavía reclaman un hueco libre sin protección `cli`/`sti`; `process_exit()` nunca libera el `cr3` de un proceso ni sus páginas mapeadas (incluidos los hijos creados con fork); la copia de páginas supone que las páginas físicas caen en los primeros 8 MB con mapeo de identidad, la misma suposición que ya hace `elf_load()`.

<!-- entry-sha256: 20d49e23196a0522 -->
## [0.12.0] - Fase 12: ATA por IRQ

### Cambiado
- `kernel/drivers/ata.c`: `ata_read_sector`/`ata_write_sector` ahora esperan a que termine el comando mediante IRQ14/15 en lugar de sondear en espera activa, siempre que se llamen desde un proceso planificado; el camino de sondeo original se mantiene como respaldo cuando no hay proceso actual (arranque temprano, por ejemplo `fat16_init()` leyendo el BPB antes de que el planificador ejecute nada). `probe()` y el camino de reinicio y detección no cambian: solo se ejecutan una vez al arrancar.
- `kernel/isr.asm`/`idt.c`: nuevos stubs `irq14`/`irq15` (vectores 46/47) siguiendo el patrón ya existente de IRQ0/IRQ1; `ata_init()` registra el manejador y desenmascara la línea del canal detectado, además de la línea de cascada IRQ2 del PIC maestro (necesaria para que cualquier IRQ del PIC esclavo llegue a la CPU).
- `ata_irq_handler()`: deliberadamente mínimo: reconoce la IRQ de la unidad (leer Status limpia la línea) y devuelve a `PROCESS_READY` el proceso que esperaba; nunca toca el planificador ni hace un cambio de contexto por sí mismo.
- `ata_wait_irq()`: comprueba un indicador de "¿ya saltó la IRQ?" y, si no está puesto, marca el proceso como `PROCESS_BLOCKED` y llama a la nueva `scheduler_block_current()`; la comprobación y el cambio de estado ocurren dentro de la misma sección `cli`/`sti`, así que nunca se pierde una IRQ que salte antes de que el bloqueo se complete.
- Nueva puerta de exclusión (`ata_gate_acquire`/`ata_gate_release`) que serializa el acceso a la controladora ATA entre procesos, ya que un proceso ya no retiene la CPU durante toda una operación de disco; un segundo proceso esperando la puerta también se bloquea de verdad (sin espera activa) y vuelve a comprobar el estado de la puerta al despertar.

### Añadido
- `PROCESS_BLOCKED` (`kernel/process.h`): un estado de proceso nuevo, distinto de `PROCESS_SLEEPING`, para que el despertar por ticks del temporizador (`process_wake_sleepers`) nunca toque a un proceso que espera un evento externo como una IRQ de disco.
- `scheduler_block_current()` (`kernel/scheduler.c`): hermana de `scheduler_yield()` que deja la CPU sin obligar al estado del proceso a volver a `READY`; el llamador (o quien sea dueño de la espera) es responsable de esa transición. Tanto el manejador de IRQ como la puerta vuelven a comprobar que el que espera siga en `PROCESS_BLOCKED` antes de despertarlo, así que un proceso matado mientras esperaba no puede resucitar un hueco de la tabla de procesos quizá ya reutilizado.

<!-- entry-sha256: 56f108c3679e0540 -->
## [0.11.0] - Fase 11: enumeración del bus PCI

### Añadido
- `kernel/drivers/pci.c`/`pci.h`: acceso al espacio de configuración PCI mediante el Configuration Mechanism #1 heredado (`outl`/`inl` de 32 bits sobre `CONFIG_ADDRESS`/`0xCF8` y `CONFIG_DATA`/`0xCFC`); `pci_config_read32/16/8` siempre leen el dword que lo contiene y desplazan y enmascaran para los anchos menores.
- `pci_scan_bus()`: recorre bus 0-255 × dispositivo 0-31 × función 0-7 (vendor ID `0xFFFF` = ranura vacía; solo sondea las funciones 1-7 cuando el tipo de cabecera de la función 0 declara que es multifunción con el bit `0x80`), y guarda vendor/device ID, clase/subclase/prog IF, tipo de cabecera y los 6 BAR en bruto de hasta 64 dispositivos en una tabla estática.
- `pci_print_list()`: vuelca esa tabla a VGA como `bus:device.function  vendor=XXXX device=XXXX class=XX/XX progif=XX htype=XX`, más una línea `bars:` para los dispositivos con al menos un BAR distinto de cero.
- `SYS_PCI_LIST` (24): vuelve a imprimir la tabla capturada al arrancar sin volver a escanear; `user/shell.c` gana el comando `lspci`.
- `kmain` llama a `pci_scan_bus()` + `pci_print_list()` justo después de inicializar FAT16 (`[PCI]` en el registro de arranque): descubrimiento de hardware independiente, fuera del camino crítico de montar el disco.

<!-- entry-sha256: 2b8d8c4dfb89533d -->
## [0.10.1] - Fase 10: traducción al inglés

Una pasada de traducción solo de texto y comentarios, sin cambios funcionales. Todos los archivos fuente del kernel, del espacio de usuario y de las herramientas con comentarios, cadenas de arranque/error/ayuda e identificadores en portugués se tradujeron al inglés (`boot/boot.asm`, `docs/setup.md`, todo `kernel/drivers/`, `kernel/fs/`, `kernel/memory/`, `kernel/{gdt,idt,isr,keyboard,main,pic,process,ramfs,scheduler,syscall,timer,usermode}.*`, `tools/{Makefile,grub.cfg,make_disk.sh,make_ramfs.py,setup_env.sh}`, `user/{edit,init,shell,spintest}.c`), en total 46 archivos. `README.md` se reescribió por completo en inglés (antes mezclaba portugués e inglés).

### Cambiado
- `CLAUDE.md`: ampliado considerablemente: nueva sección "Debug e instrumentação temporária" (impresiones de depuración solo por serie, nunca duplicar una llamada `serial_putchar` reflejada, quitar la instrumentación temporal después de investigar, reproducir siempre con un disco limpio) y sección "Convenções técnicas" (C99 estricto, sin libc, sin asignaciones fuera de `kmalloc`/`kfree`, cuidado con los arrays de tamaño fijo de las entradas FAT16 y el comportamiento indefinido, vigilar la lógica de búsqueda y comparación duplicada entre `fat16_find` y `fat16_write_file`, distinguir "falló la operación de E/S principal" de "falló el vaciado o la confirmación" en las funciones de disco de bajo nivel). Añade una nueva regla **"Idioma do código"**: desde esta versión, todo el código nuevo (comentarios, mensajes de arranque, cadenas de error, texto de ayuda, identificadores) debe escribirse en inglés, y tocar un archivo existente es una oportunidad para traducir el texto en portugués cercano que aún quede dentro del alcance; los prompts del chat siguen en portugués, solo la salida de código y del sistema pasa a ser en inglés.

<!-- entry-sha256: 0ca34a204a15062d -->
## [0.10.0] - Fase 10: disco persistente (ATA PIO + FAT16)

### Añadido
- `kernel/drivers/ata.c`/`ata.h`: controlador ATA PIO solo por sondeo (sin IRQ/DMA). `ata_init()` sondea las cuatro unidades posibles (primario/secundario × maestro/esclavo) con `IDENTIFY` (`0xEC`) y rechaza los dispositivos ATAPI por su firma `LBA_MID=0x14`/`LBA_HI=0xEB`; `ata_read_sector`/`ata_write_sector` hacen `READ SECTORS`(`0x20`)/`WRITE SECTORS`(`0x30`)+`CACHE FLUSH`(`0xE7`) con LBA28, sondeando los bits de estado `BSY`/`DRQ` (`wait_not_busy`/`wait_drq`) en lugar de usar una espera fija.
- `kernel/fs/fat16.c`/`fat16.h`: sistema de archivos FAT16 sobre el controlador ATA. Lee el BPB del sector 0, guarda en caché toda la tabla FAT en el heap del kernel; `fat16_find`/`fat16_readdir` recorren la carpeta raíz (nombres 8.3 mediante `to_8_3`); `fat16_read_at` sigue la cadena de clústeres desde un desplazamiento de bytes cualquiera; `fat16_write_file` libera la cadena de clústeres antigua del archivo, asigna una nueva (`fat16_alloc_cluster`), escribe los datos y vuelca la FAT actualizada al disco (`fat16_flush_fat`); `fat16_create` encuentra una entrada libre o borrada de la carpeta raíz y escribe una entrada vacía (idempotente: tiene éxito sin decir nada si el archivo ya existe).
- `kernel/fs/vfs.c`/`vfs.h`: un único despachador que usan las llamadas de archivo: `vfs_open` prueba primero el ramfs (solo lectura) y luego FAT16; `vfs_create` prueba primero `vfs_open` y solo crea una entrada FAT16 si no se encontró nada; `vfs_write` se niega a escribir en un fd respaldado por el ramfs.
- Once llamadas al sistema nuevas: `SYS_READ_RAW` (13, lectura bloqueante de scancodes en bruto sin eco, `scancode | (ctrl<<8)`), `SYS_GOTOXY` (14), `SYS_CLEAR` (15), `SYS_GETARG` (16, lee la cadena de argumento pasada por el `SYS_EXEC` ampliado), `SYS_KBD_FLUSH` (17), `SYS_SETCOLOR` (18), `SYS_SET_RAW_MODE` (19, desactiva el eco de `SYS_READ`), `SYS_WAIT` (20, bloquea hasta que un PID sale), `SYS_READDIR` (21, lista las entradas del ramfs y de FAT16 por VGA), `SYS_WRITE_FILE` (22, escribe en un fd respaldado por FAT16), `SYS_CREATE` (23, abrir o crear sobre FAT16).
- `kernel/keyboard.c`/`.h`: un segundo búfer circular paralelo de scancodes en bruto (`kb_raw_buf`) junto al existente de caracteres traducidos, más `keyboard_raw_nowait()` y `keyboard_flush()` (vacía los dos búferes), que respaldan `SYS_READ_RAW`/`SYS_KBD_FLUSH`.
- `user/edit.c`: un editor de texto a pantalla completa: carga un archivo en un búfer en memoria (`load_file`, creándolo con `SYS_CREATE` si no existe y dejando abierto el fd), dibuja con `SYS_GOTOXY`/`SYS_SETCOLOR`/`SYS_CLEAR`, lee pulsaciones en bruto con `SYS_READ_RAW` con `SYS_SET_RAW_MODE` activado y guarda todo el búfer con `SYS_WRITE_FILE` en Ctrl+S (la línea de estado muestra "salvo" o "salvo (sem disco)" si no hay disco detrás); Ctrl+Q cierra el fd y sale.
- `user/shell.c`: nuevos comandos `touch <name>` (crea un archivo vacío con `SYS_CREATE`+`SYS_CLOSE`) y `ls` (lista por separado las entradas del ramfs y de FAT16 con `SYS_READDIR`); `run` ahora también pasa una cadena de argumento a través del `SYS_EXEC`/`SYS_GETARG` ampliado.
- `tools/make_disk.sh`, `tools/Makefile` (objetivo `disk`): genera un `build/disk.img` FAT16 de 32 MB con `mkfs.vfat` solo si todavía no existe, así que los datos del disco persisten entre recompilaciones; `make run` lo conecta como `-drive file=build/disk.img,format=raw,if=ide`.
- `tools/readme.txt`: archivo de plantilla que se copia en la imagen de disco FAT16 generada.

### Cambiado
- `kmain` ahora llama a `ata_init()` y `fat16_init()` justo después de arrancar el planificador; si no hay disco o no es un FAT16 válido, el arranque sigue con normalidad y las operaciones de archivo sobre el disco simplemente devuelven -1 en lugar de fallar.
- `SYS_WRITE` (fd 1/2) sigue escribiendo solo en VGA; las escrituras en archivos pasan por la nueva `SYS_WRITE_FILE` dedicada, que va por `vfs_write`/`fat16_write_file`; el ramfs sigue siendo de solo lectura.

<!-- entry-sha256: a8abbb10570bf610 -->
## [0.9.0] - Fase 9: `SYS_OPEN`/`SYS_CLOSE`/`SYS_READ` para archivos del ramfs

### Añadido
- `SYS_OPEN` (11): `open(name) → fd (≥3) or -1`. Copia el nombre desde el espacio de usuario (la misma técnica `user_kptr` que `SYS_EXEC`), lo busca con `ramfs_find` y asigna el primer hueco libre de una nueva tabla de descriptores de archivo por proceso.
- `SYS_CLOSE` (12): `close(fd) → 0 or -1`, libera el hueco del fd.
- `kernel/syscall.c`: una global `fd_table[PROCESS_MAX][FD_PER_PROC]` (8 descriptores por proceso, fds 0-2 reservados para stdin/stdout/stderr, los fds de archivo empiezan en 3) que lleva `{used, offset, size, pos}` de cada archivo del ramfs abierto, indexada por `proc_slot()` (el índice del proceso en la tabla de procesos). `sys_exit()` ahora pone a cero todos los huecos de fd del proceso que sale para evitar fugas de huecos.
- `kernel/ramfs.h`: expone `ramfs_base` (antes local al archivo `ramfs.c`) para que `syscall.c` pueda leer los bytes de un archivo directamente de la imagen montada.

### Cambiado
- `SYS_READ` ahora es polimórfico: el fd 0 sigue bloqueándose en el teclado con eco y retroceso como antes; un fd ≥ 3 lee hasta `len` bytes de `ramfs_base + offset + pos` para un fd abierto con `SYS_OPEN`, avanza la posición sin bloquear y devuelve 0 en EOF en lugar de bloquearse.

<!-- entry-sha256: 091a7c6e79d9c804 -->
## [0.8.0] - Fase 8: `SYS_EXEC`, Ctrl+C, PID en primer plano

### Añadido
- `SYS_EXEC` (10): `exec(name) → pid or -1`. `sys_exec()` copia el nombre del programa byte a byte desde el espacio de direcciones virtual del proceso llamador con `vmm_get_phys_from_dir(cur->cr3, vaddr)` (la nueva función auxiliar `user_kptr()`), luego llama al `exec()` del kernel y devuelve el PID del proceso nuevo.
- `kernel/keyboard.c`: sigue la pulsación y liberación del Ctrl izquierdo (scancodes `0x1D`/`0x9D`); cuando Ctrl está pulsado y se pulsa `C` (`0x2E`), inyecta `0x03` en el búfer circular en lugar de un carácter normal.
- `kernel/syscall.c`: `sys_read()` vuelve de inmediato con `buf[0] = 0x03` y hace eco de `^C\n` cuando ve ese byte, en lugar de tratarlo como una pulsación corriente.
- `user/shell.c`: nuevo comando `run <program>` (llama a `sys_exec`); el shell sigue el PID creado en `foreground_pid` y, al recibir Ctrl+C de `sys_read`, llama a `sys_kill(foreground_pid)` y lo borra. `foreground_pid` se reinicia cada vez que se escribe un comando distinto.

<!-- entry-sha256: 6f08d285118bd613 -->
## [0.7.0] - Fase 7: `SYS_READ` + shell interactivo en espacio de usuario

### Añadido
- Cinco llamadas al sistema nuevas: `SYS_READ` (5, `read(fd, buf, len)`, lee del búfer circular del teclado), `SYS_UPTIME` (6, ticks del PIT desde el arranque), `SYS_MEMINFO` (7, `meminfo(*pmm_pages, *heap_bytes, *nprocs)`), `SYS_PS` (8, vuelca la tabla de procesos a VGA), `SYS_KILL` (9, `kill(pid)`).
- `kernel/keyboard.c`/`.h`: `keyboard_getchar_nowait()`, una lectura sin bloqueo del búfer circular (devuelve -1 si está vacío), que usa el bucle de sondeo de `sys_read`.
- `kernel/syscall.c`: `sys_read(fd=0, buf, len)` sondea `keyboard_getchar_nowait()` con `scheduler_sleep_current(1)` entre intentos (para no dejar sin CPU a otros procesos), hace eco de cada carácter en VGA y maneja el retroceso bajando el índice de escritura sin guardarlo en el búfer.
- `kernel/memory/heap.c`/`.h`: `heap_free_bytes()`, que suma los tamaños de los bloques libres sin la salida VGA de `heap_dump()`, para que la consuma `SYS_MEMINFO`.
- `user/shell.c`: el primer shell interactivo. Lee una línea con `SYS_READ` y la despacha a `help`, `uname`, `fetch` (banner ASCII con SO/arquitectura/tiempo encendido/PMM libre/heap libre/número de procesos en ejecución), `ps`, `mem`, `echo <text>`, `kill <pid>`, `clear`, `exit`. Con sus propias `sh_strlen`/`sh_strcmp`/`sh_strncmp`/`sh_uitoa` hechas a mano (sin libc).
- `tools/Makefile`, `user/Makefile`: compilan y empaquetan `shell.elf`.

### Cambiado
- `kernel/keyboard.c`: el manejador de IRQ1 ya no hace eco de los caracteres directamente en VGA (se quitó `vga_putchar(c)` de `keyboard_callback`); ahora el eco es responsabilidad de `sys_read`, ya que un eco ciego a nivel de hardware duplicaría el de la llamada al sistema.
- `kernel/process.c`: `process_exit()` ahora devuelve el proceso a `PROCESS_UNUSED` (liberando su hueco para reutilizarlo) en lugar de `PROCESS_ZOMBIE`, que el planificador nunca recuperaba.
- `kernel/main.c`: se eliminan las tareas de depuración en segundo plano del kernel `heartbeat_task`/`heap_watch_task` de la Fase 3, y `kmain` ahora hace `exec()` de `shell` en lugar de `init`/`spintest`: el shell es dueño exclusivo de VGA y del teclado al arrancar.
- `user/init.c`: simplificado a `SYS_WRITE` + `SYS_EXIT` (antes daba vueltas para siempre llamando a `SYS_YIELD`).

<!-- entry-sha256: 526359e0cf1ca11a -->
## [0.6.0] - Fase 6: valores de retorno de las llamadas + desalojo por IRQ0

### Añadido
- `kernel/timer.c`: el manejador de IRQ0 del PIT ahora aplica una porción de tiempo de desalojo: después de `scheduler_tick()`, si el proceso en ejecución ha tenido la CPU durante `PREEMPT_TICKS` (10 ticks = 100 ms a 100 Hz), llama a `scheduler_yield()` en su nombre, así que un proceso que nunca llama a `yield`/`sleep` ya no monopoliza la CPU.
- `user/spintest.c`: un nuevo programa de prueba en espacio de usuario con un bucle cerrado que nunca cede (imprime "spintest: still spinning" cada 5,000,000 iteraciones), añadido específicamente para ejercitar el nuevo camino de desalojo.
- `kmain` ahora hace `exec()` de `init` y de `spintest` cuando hay un módulo ramfs.
- `tools/Makefile`, `user/Makefile`: compilan y empaquetan `spintest.elf` en la imagen ramfs junto a `init.elf`.

### Corregido
- `kernel/isr.asm`: `isr128` ahora escribe el valor de retorno de la llamada en el hueco `eax` guardado del marco de `pusha` antes de `popa`, así que un programa en ring 3 de verdad recibe el resultado de la llamada en `eax` después de `int 0x80`; esto se había implementado una vez en la v0.4.0 y luego se revirtió en la v0.5.0.
- `user/init.c`: los bloques `int $0x80` en línea de `sys_write`/`sys_yield` ganaron las restricciones de salida y entrada `"=a"`/`"0"` para que GCC no suponga que `eax` no cambia a través de la llamada (sin esto, `-O2` podía reutilizar un valor viejo de `eax` en la siguiente llamada en lugar de volver a cargar el número de llamada).

<!-- entry-sha256: 851c48f080720cc6 -->
## [0.5.0] - Fase 5: ramfs + cargador ELF32 + `exec()`

### Añadido
- `kernel/multiboot2.h`: analizador mínimo de la información Multiboot2 (`multiboot2_find_module()`) que recorre la lista de etiquetas alineadas a 8 bytes del MBI en busca de una etiqueta de tipo 3 (módulo) y devuelve la dirección física de inicio y fin del módulo si GRUB cargó uno.
- `kernel/ramfs.c`/`ramfs.h`: ramfs plano de solo lectura sobre un módulo de GRUB: `ramfs_init(data, size)` lee un recuento de entradas `uint32_t` seguido de un array de `ramfs_entry_t` (nombre de 32 bytes + desplazamiento + tamaño), y `ramfs_find(name)` hace un recorrido lineal con un `strcmp` hecho a mano (sin libc).
- `kernel/elf.c`/`elf.h`: cargador ELF32 mínimo (`elf_load(cr3, elf_data, &entry_point)`). Valida el número mágico ELF, la clase (32 bits), el endianness (little-endian), el tipo (`ET_EXEC`) y la máquina (`EM_386`); recorre las cabeceras de programa `PT_LOAD`, asigna y pone a cero una página física por cada página que cubre `[vaddr, vaddr+memsz)`, las mapea en el directorio de páginas del proceso destino con `vmm_map_user_page` y copia `p_filesz` bytes de datos del archivo en las páginas mapeadas (resolviendo cada destino con la nueva `vmm_get_phys_from_dir()`, ya que el CR3 destino todavía no está activo).
- `kernel/exec.c`/`exec.h`: `exec(name)` une la búsqueda en el ramfs, la carga del ELF y la creación del proceso: encuentra el archivo en el ramfs, crea un directorio de páginas nuevo, carga el ELF en él, mapea una pila de usuario de 8 KB (`USER_STACK_PAGES` = 2) en `0x02000000` y lo lanza con `scheduler_spawn_user`.
- `tools/make_ramfs.py`: construye la imagen ramfs (cabecera `num_entries` + tabla de entradas de tamaño fijo + datos de los archivos concatenados) a partir de argumentos `name=path` en la línea de comandos.
- `user/Makefile`, `user/link.ld`, `user/init.c`: el primer programa en espacio de usuario. Enlazado estáticamente en `0x01000000` con `-nostdlib`, llama a `SYS_WRITE`/`SYS_YIELD` directamente con `int $0x80` en línea e imprime `"init: hello from userland!\n"` en un bucle con `sys_yield()`.
- `tools/Makefile`: el nuevo objetivo `user` compila `user/init.c` mediante `user/Makefile`; una regla `$(RAMFS_IMG)` ejecuta `make_ramfs.py` sobre el `init.elf` compilado, y la regla de la ISO ahora copia `ramfs.img` junto al kernel y lo registra con `module2` en `tools/grub.cfg` (tanto en la entrada de GRUB predeterminada como en la de depuración serie).

### Cambiado
- `kernel/main.c`: se eliminan el blob de prueba en ring 3 embebido de las Fases 3b/4 (`user_blob`, `spawn_user_test`) y la función auxiliar `test_heap()` sin uso; `kmain` ahora busca un módulo de GRUB y, si lo hay, llama a `ramfs_init()` sobre él y a `exec("init")`. La ausencia de módulo no es fatal: el kernel lo registra y sigue sin proceso de usuario.
- `kernel/isr.asm`: `isr128` ya no escribe el valor de retorno de la llamada en el hueco `eax` guardado antes de `popa`, así que un programa en ring 3 ahora recupera su propio `eax` original después de `int 0x80`, no el resultado de la llamada. (El valor de retorno de `SYS_GETPID`, por ejemplo, ya no se puede observar en el espacio de usuario tras este cambio; ningún llamador depende de él por ahora.)

<!-- entry-sha256: 0ac8f8c29783e14b -->
## [0.4.0] - Fase 3b + Fase 4: cambio de contexto, manejadores de excepciones, modo usuario en ring 3, llamadas al sistema

El banner de versión del propio proyecto se quedó en `v0.4.0` en las dos fases de esta entrada: la Fase 4 salió sin su propia subida de versión (el diff de abajo está combinado en lugar de dividirse en una versión intermedia inventada que el proyecto nunca usó).

### Añadido
- `CLAUDE.md`: primera versión de las reglas de verificación del proyecto (nunca arrancar QEMU automáticamente, nada de esperas largas, informar siempre el comando exacto para que el usuario lo ejecute a mano).
- `kernel/tss.c`/`tss.h`: Task State Segment (`tss_entry_t`, el diseño completo de 26 campos del TSS de x86): `tss_init()` lo pone a cero y fija `ss0`/`esp0` (la pila de ring 0 que la CPU carga en una transición de ring 3 → ring 0) más los valores de segmento de ring 3; `tss_set_stack()` actualiza `ss0`/`esp0` por proceso antes de cada cambio de contexto; se carga una nueva entrada de la GDT (`GDT_TSS`, selector `0x28`) con `ltr` en `gdt_init()`.
- `kernel/usermode.asm`/`usermode.h`: `jump_to_usermode(entry, user_esp)` construye el marco de `iret` de 5 palabras (`ss`, `esp`, `eflags` con `IF` forzado, `cs`, `eip`) apuntando a los selectores de ring 3 (`CS=0x1B`, `SS/DS/ES/FS/GS=0x23`) y ejecuta `iret` para bajar a ring 3. No vuelve.
- `kernel/syscall.c`/`syscall.h`: despachador de llamadas al sistema (`syscall_handler(num, arg1, arg2, arg3)`) con cuatro llamadas: `SYS_WRITE` (escribe solo en VGA, todavía sin tabla de fd real), `SYS_EXIT` (sale y cede, nunca vuelve), `SYS_YIELD`, `SYS_GETPID`. Los números de llamada desconocidos imprimen una advertencia y devuelven `-1`.
- `kernel/idt.c`/`kernel/isr.asm`: IDT completa de 256 entradas (antes 48), manejo de excepciones de CPU para los vectores 0-31 mediante un par de macros NASM `ISR_NOERRCODE`/`ISR_ERRCODE` que generan `isr0`-`isr31`, un stub común `isr_exc_common` que llama a la nueva `exception_handler(int_no, err_code, eip)` en C, que imprime el nombre de la excepción (una tabla de 32 nombres), EIP, el código de error y (para `#PF`) `CR2` más los indicadores de fallo de página decodificados (protection/write/user) antes de detenerse. La puerta de llamadas al sistema (`isr128`, vector `0x80`) se instala con DPL=3 para que ring 3 pueda invocarla directamente con `int 0x80`; copia `eax`/`ebx`/`ecx`/`edx` a los argumentos de llamada cdecl de `syscall_handler` y restaura los registros con `popa` antes de `iret`.
- `kernel/serial.c`/`serial.h`: controlador de COM1 (`0x3F8`) (`serial_init`, `serial_putchar`) que refleja toda la salida VGA en el puerto serie para capturarla con `-serial stdio`; `vga_putchar()` ahora también llama a `serial_putchar()` por cada carácter (incluido el `\r` automático en `\n`).
- `kernel/memory/vmm.c`/`vmm.h`: `vmm_create_directory()` asigna un directorio de páginas nuevo (tiene que estar en los primeros 8 MB), clona en él las dos entradas de tablas de páginas del kernel (mapa de identidad de 0-8 MB) y deja el resto a cero; `vmm_map_user_page(pd_phys, virt, phys)` mapea una página con indicadores de usuario y escritura en un directorio cualquiera (no activo) recorriéndolo por su dirección física con mapeo de identidad; `vmm_get_kernel_directory()`, `vmm_switch_directory()`.
- `kernel/process.c`/`process.h`: añade los campos `cr3`, `user_stack`, `user_esp`; `process_spawn()` ahora crea un directorio de páginas privado por proceso (usa el del kernel si la creación falla); la nueva `process_spawn_user()` construye un proceso cuyo campo `arg` guarda el EIP de entrada en ring 3 y `user_esp` el puntero de pila de ring 3.
- `kernel/scheduler.c`/`scheduler.h`: `scheduler_spawn_user()` envuelve `process_spawn_user` con un trampolín `user_task_bootstrap` que actualiza el TSS (`tss_set_stack`) y llama a `jump_to_usermode`. `scheduler_run_once()` ahora también llama a `tss_set_stack()` antes de cambiar a cualquier proceso (de kernel o de usuario) para que un `int 0x80` o excepción posterior vuelva a la pila de kernel correcta.
- `kernel/context_switch.asm`: `context_switch()` ganó un tercer argumento, `new_cr3`: si no es cero, se carga en `CR3` entre guardar la pila antigua y cambiar a la nueva, dando a cada proceso su propio espacio de direcciones a través de un cambio de contexto.
- `kernel/main.c`: añade un programa de prueba en ring 3 embebido (`user_blob`, código máquina x86 en bruto que hace `SYS_WRITE`, `SYS_GETPID` y luego un bucle de `SYS_YIELD`) y `spawn_user_test()`, que crea un directorio de páginas aislado, mapea las páginas de código y pila del blob y lo lanza con `scheduler_spawn_user`.
- `tools/Makefile`: añade `kernel/{serial,syscall,tss}.c` y `kernel/usermode.asm`; cambia `grub-mkrescue` por `grub2-mkrescue`.

El camino de retorno de `isr128` también escribe el resultado de `syscall_handler` en el hueco `eax` del marco guardado de `pusha` antes de `popa`, así que ring 3 recibe el valor de retorno de la llamada en `eax` después de `int 0x80` (esto se deshizo en la v0.5.0; ver esa entrada).

<!-- entry-sha256: 6e16088de8d9fef6 -->
## [0.3.0] - Fase 3a: planificador cooperativo

### Añadido
- `kernel/process.c`/`process.h`: tabla de procesos de tamaño fijo (`PROCESS_MAX` = 16), cada uno con su propia pila de kernel de 4 KB (`process_stacks[PROCESS_MAX][PROCESS_STACK_SIZE]`). `process_spawn()` construye un marco de pila inicial con `build_initial_stack()` (mete el punto de entrada de arranque más cuatro huecos callee-saved a cero para que los `pop` de `context_switch` caigan bien en la primera ejecución) y asigna un nombre (`copy_name`, por defecto `"kernel-task"`), un PID siempre creciente y el estado `PROCESS_READY`. Estados: `UNUSED`/`READY`/`RUNNING`/`SLEEPING`/`ZOMBIE`. `process_sleep`/`process_wake_sleepers` (por ticks), `process_exit` (marca `ZOMBIE`, todavía sin recuperación), `process_dump()` para una tabla de PID/estado/ejecuciones/ESP/nombre.
- `kernel/scheduler.c`/`scheduler.h`: planificador cooperativo round-robin sobre `process.c`. `scheduler_spawn()` envuelve `process_spawn` con un trampolín `scheduler_task_bootstrap` que llama al punto de entrada de la tarea y, cuando vuelve, hace `process_exit` y `scheduler_yield()`. `scheduler_run_once()` recorre la tabla de procesos a partir del último índice ejecutado y cambia al primero que esté `READY`; `scheduler_yield()`/`scheduler_sleep_current(ticks)` permiten que una tarea en ejecución ceda la CPU voluntariamente. `scheduler_tick()` (llamada desde la IRQ del PIT) despierta a los procesos dormidos cuyo plazo ha pasado.
- `kernel/context_switch.asm`: `context_switch(uint32_t *old_esp, uint32_t new_esp)`: guarda `ebp`/`ebx`/`esi`/`edi` en la pila actual, almacena `esp` en `*old_esp`, cambia `esp` a `new_esp` y restaura los cuatro registros antes de volver (ya en la pila nueva).
- `kernel/timer.c`: el callback de IRQ0 del PIT ahora también llama a `scheduler_tick(ticks)` en cada tick.
- `kernel/main.c`: lanza dos tareas de kernel con `scheduler_spawn`: `heartbeat_task` (imprime un contador de latidos cada 100 ticks) y `heap_watch_task` (vuelca el heap cada 250 ticks), y el bucle principal ahora llama a `scheduler_run_once()` antes de cada `hlt` en lugar de solo detenerse.
- `tools/docker_build.sh`, `tools/run_qemu.sh`: nuevos scripts auxiliares que envuelven la imagen de compilación cruzada de Docker (`randomdude/gcc-cross-i686-elf`) y la invocación de QEMU, en sustitución de las instrucciones manuales de `tools/setup_env.sh`.
- `tools/Makefile`: el compilador cruzado pasa de `x86_64-elf-gcc`/`-ld` a `i686-elf-gcc`/`-ld`; añade `kernel/context_switch.asm` a `ASM_SRCS` y `kernel/{process,scheduler}.c` a `C_SRCS`.

### Corregido
- `kernel/memory/heap.c`: el camino de ampliación del heap de `kmalloc()` ahora añade la región recién crecida a la lista de bloques libres existente (recorre hasta la cola y la fusiona con ella si está libre) en lugar de sobrescribir `heap_start_ptr` con un bloque que solo cubre la última página; el comportamiento de la v0.2.0 perdía en la práctica todas las páginas asignadas antes de la primera ampliación.
- `kernel/memory/pmm.c`: la región marcada como usada para la imagen del kernel en `pmm_init()` creció de `0x10000` (64 KB) a `0x300000` (3 MB) bytes a partir de `0x100000`, ahora que las pilas de proceso y otras estructuras colocadas estáticamente necesitan reservar más memoria baja.
- `boot/boot.asm`: `MB2_CHECKSUM` ahora se calcula como `0x100000000 - (...)` en lugar de una negación directa, para no depender de cómo NASM trata un inmediato negativo en un campo de 32 bits sin signo.
- `boot/linker.ld`: la sección `.multiboot2` recibe `ALIGN(8)` y su cabecera se envuelve en `KEEP(...)` para que el enlazador no pueda eliminarla por no estar referenciada.

<!-- entry-sha256: ee60a2fcf36cef4d -->
## [0.2.0] - Fase 2: PMM, VMM, heap del kernel

### Añadido
- `kernel/memory/pmm.c`/`pmm.h`: gestor de memoria física basado en mapa de bits. Mapa de bits fijo en `0x202000` (justo después de la IDT), rastrea hasta 8192 páginas (32 MB); `pmm_init(mem_upper)` marca todo como usado por defecto, libera la memoria alta por encima de 1 MB y luego vuelve a marcar como usados la imagen del kernel (`0x100000`, 64 KB), la región de la IDT (`0x200000`, 12 KB) y la memoria baja (`0x0F0000`, 64 KB). `pmm_alloc_page`/`pmm_free_page`/`pmm_mark_used`/`pmm_mark_free`/`pmm_free_pages`/`pmm_total_pages`/`pmm_dump`.
- `kernel/memory/vmm.c`/`vmm.h`: gestor de memoria virtual con un directorio de páginas en la dirección física fija `0x10A000` y tablas de páginas a partir de `0x10B000`. `vmm_init()` mapea en identidad los primeros 8 MB (dos tablas de páginas, `pt0`/`pt1`) y activa la paginación fijando `CR3` y el bit `CR0.PG`. `vmm_map_page`/`vmm_unmap_page`/`vmm_get_phys`/`vmm_dump`; las tablas de páginas para entradas de directorio aún sin mapear se asignan bajo demanda desde un puntero incremental (`pt_next`) en el rango reservado `PAGE_TABLE_START`-`PAGE_TABLE_END`.
- `kernel/memory/heap.c`/`heap.h`: heap del kernel (`kmalloc`/`kfree`) a partir de `0x400000` (4 MB), que crece hasta `0x800000` (8 MB) con `heap_expand()`, que asigna páginas físicas del PMM y las mapea con el VMM. Los bloques son una lista doblemente enlazada de `block_header_t` (magic `MAGIC_FREE`/`MAGIC_USED`, tamaño, siguiente/anterior), asignación first-fit con división de bloques, fusión de bloques libres contiguos en `kfree` y `heap_dump()` para el recuento de bytes libres y usados. (Un problema conocido en este punto: ampliar el heap cuando ningún bloque libre sirve vuelve a crear un único bloque que solo cubre la página recién añadida, en lugar de añadirlo a la lista libre existente; corregido en la v0.3.0.)
- `kernel/main.c`: añade una función auxiliar `test_heap()` que ejercita `kmalloc`/`kfree`/`heap_dump` (asigna bloques de 64/128/256 bytes, libera el del medio, vuelve a asignar y libera el resto), conecta la inicialización PMM → VMM → heap en la secuencia de arranque con salida `OK`/volcado para cada uno y actualiza el banner de estado de la Fase 2. En este commit `test_heap()` no se llama desde el camino de arranque normal.
- `tools/Makefile`: añade `kernel/memory/{pmm,vmm,heap}.c` a `C_SRCS` y crea `build/kernel/memory/` en `dirs`.

<!-- entry-sha256: 8a68b95f099faf9f -->
## [0.1.0] - Fase 1: GDT, IDT, PIC, PIT, teclado PS/2

### Añadido
- `kernel/gdt.c`/`gdt.h`: GDT de 5 entradas (nula, código de kernel, datos de kernel, código de usuario, datos de usuario; las entradas de ring 3 están definidas pero ningún camino de código las usa todavía) construida con `gdt_set_entry()` y cargada con el nuevo `kernel/gdt_flush.asm` (`lgdt` + recarga de registros de segmento + salto lejano para recargar `CS`).
- `kernel/idt.c`/`idt.h`, `kernel/isr.asm`: IDT de 48 entradas colocada en la dirección física fija `0x200000`, `idt_flush` (`lidt`), un `isr_handler()` genérico que imprime `*** EXCEPTION N ***` y se detiene, una tabla de despacho `irq_handler()` (`idt_register_handler`) que envía el EOI al PIC (`0x20`, más `0xA0` para el esclavo) antes de invocar el callback registrado, y stubs `irq0`/`irq1` escritos a mano en ensamblador (`pusha`/`call irq_handler`/`popa`/`iret`).
- `kernel/pic.c`/`pic.h`: controlador del PIC 8259: `pic_init()` reasigna IRQ0-7 a los vectores de interrupción 32-39 e IRQ8-15 a 40-47 (secuencia ICW1-ICW4 con esperas `io_wait()`), más `pic_mask_irq`/`pic_unmask_irq`.
- `kernel/timer.c`/`timer.h`: controlador del PIT a una frecuencia configurable (100 Hz desde `kmain`) usando el canal 0 (`0x40`) y el puerto de comandos (`0x43`), registrado como manejador de IRQ0; `timer_get_ticks()` y un `timer_sleep(ms)` que espera con `hlt`.
- `kernel/keyboard.c`/`keyboard.h`: controlador de teclado PS/2: una tabla de scancodes de 128 entradas con distribución US, un búfer circular de 256 bytes alimentado por el manejador de IRQ1 (`keyboard_callback`, puerto `0x60`), `keyboard_getchar()` (se bloquea en `hlt` hasta que haya una tecla en el búfer) y `keyboard_haschar()`. Cada carácter recibido también se hace eco directamente en `vga_putchar`.
- `kernel/main.c`: `kmain` ahora ejecuta GDT → PIC (las 16 IRQ enmascaradas al principio) → IDT → PIT (100 Hz) → inicialización del teclado, luego `sti`, e imprime una línea de estado `OK`/`FALHOU` por paso (`print_tag`/`print_ok`) en lugar de la salida de la Fase 0.
- `tools/Makefile`: `CFLAGS`/`ASM_SRCS`/`C_SRCS` ampliados para los cinco archivos nuevos; el objetivo `debug`/GDB y la opción `-nostdinc` de la Fase 0 se quitaron en esta pasada.

### Corregido
- Nada: esta es la primera fase después del esqueleto de arranque inicial, así que todavía no hay nada contra lo que hacer regresión.

Nota: un `kernel/main.c.save` suelto, copia de seguridad del editor (un duplicado accidental de `main.c` de mitad de sesión con un par de errores en los `#include`, por ejemplo `#include "timer.c"` en lugar de `timer.h`), se subió junto con esta fase y se quedó en el árbol hasta que se eliminó en la v0.20.1.

<!-- entry-sha256: 3a47bd382c94f48d -->
## [0.0.1] - Fase 0: arranque + controlador VGA

Commit inicial. Estado del árbol en este tag:

### Añadido
- `boot/boot.asm`: cabecera Multiboot2 (`mb2_header`, magic `0xE85250D6`, etiqueta de arquitectura i386, suma de comprobación calculada como suma negativa, una etiqueta de fin obligatoria) y `_start`, que desactiva las interrupciones, monta una pila de 16 KB en `.bss` (`stack_bottom`/`stack_top`), mete en la pila el magic de Multiboot y el puntero de información que GRUB deja en `eax`/`ebx` y llama a `kmain`.
- `boot/linker.ld`: enlaza el kernel en `0x100000` (1 MB, donde lo carga GRUB), con las secciones `.multiboot2`, `.text`, `.rodata`, `.data`, `.bss` en ese orden y `.comment`/`.note*`/`.eh_frame*` descartadas.
- `kernel/drivers/vga.c`/`vga.h`: controlador VGA en modo texto 80x25 que escribe directamente en `0xB8000`. `vga_init`/`vga_clear`/`vga_set_color`/`vga_set_cursor`/`vga_putchar`/`vga_puts`/`vga_puthex`/`vga_putdec`; `vga_putchar` maneja `\n`/`\r`/`\t`/`\b`, desplaza el búfer una línea arriba con `vga_scroll` al pasar la fila 25 y mueve el cursor de hardware por los puertos de E/S `0x3D4`/`0x3D5`.
- `kernel/main.c`: `kmain(multiboot_magic, multiboot_info_addr)` inicializa la VGA, imprime un banner ASCII "NullOS" y una línea de estado "Fase 0", valida el magic de Multiboot2 (`0x36d76289`) y se detiene con un mensaje de error si no coincide, imprime la dirección de carga del kernel y confirma que la VGA está activa, y luego se queda en un bucle `cli`/`hlt` (todavía sin planificador).
- `tools/Makefile`: compila de forma cruzada con `x86_64-elf-gcc`/`x86_64-elf-ld`/`nasm` (`-m32 -std=c99 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib -nostdinc -O2 -Wall -Wextra`), enlaza con el `linker.ld` propio y empaqueta una ISO arrancable con `grub-mkrescue`. Objetivos: `all`, `run` (QEMU con serie por stdio, sin reinicio ni apagado), `debug` (QEMU + GDB conectado en `kmain`), `clean`.
- `tools/grub.cfg`, `tools/setup_env.sh`: entrada del menú de GRUB y un script auxiliar que documenta las opciones para preparar el compilador cruzado.
- `docs/setup.md`: notas de configuración de la compilación y la cadena de herramientas.
- `README.md`: presentación del proyecto ("un sistema operativo experimental construido por completo con ayuda de IA"), tabla de la hoja de ruta por fases (0 hecha, 1–9 previstas) y un diagrama de arquitectura en texto (`User Applications` / `Core Apps + GUI` / `libnull` / `System Services` / `NullKernel` / `Hardware`).

En este punto todos los comentarios del código, los mensajes de arranque y el README estaban en portugués o en una mezcla de portugués e inglés (la regla de solo inglés no llegó hasta la v0.10.1).
