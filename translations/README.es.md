<!-- translation-source-sha256: 82af32479cc5ada1 -->
# BooleOS

[English](../README.md) | [Português](README.pt-BR.md) | **Español** | [简体中文](README.zh-CN.md) | [हिन्दी](README.hi.md) | [Français](README.fr.md)

```
  ____                 _         ___   ____  
 | __ )   ___    ___  | |  ___  / _ \ / ___| 
 |  _ \  / _ \  / _ \ | | / _ \| | | |\___ \ 
 | |_) || (_) || (_) || ||  __/| |_| | ___) |
 |____/  \___/  \___/ |_| \___| \___/ |____/ 

 BooleOS v1.0.0-rc.8 - Phase 35: ABI 1.0 release candidate
```

BooleOS es un sistema operativo pequeño para PC, escrito desde cero. Tiene su propio kernel, así que no hay Linux ni BSD por debajo. Lo inicias, aparece un lanzador y desde ahí llegas a un shell, un editor de texto y DOOM.

Es un proyecto hecho por afición. Todo el código lo escribe una IA (Claude), bajo la dirección de la persona dueña del proyecto.

## Qué puedes hacer con él

**Iniciar programas.** Arranca en **Raster**, un lanzador gráfico que se maneja con el teclado o el mouse. La tecla Super (Windows) vuelve a mostrar Raster encima de lo que se esté ejecutando, y el programa de debajo espera donde estaba. Si prefieres escribir, sal de Raster y estarás en el shell.

**Trabajar con archivos.** El shell lista carpetas y entra en ellas, copia, mueve y borra archivos, une programas con tuberías, redirige su entrada y su salida, y acepta varios comandos en una línea. `edit` es un editor de texto pequeño. Los archivos están en un disco real (FAT16 o FAT32), así que siguen ahí después de reiniciar.

**Jugar a DOOM.** Escribe `run doom` o elige DOOM en Raster: BooleOS trae el primer nivel de Freedoom (censurado). Para el juego completo, pon en el disco tu propio `doom1.wad` o Freedoom. Guardar y cargar partidas funciona. En el juego no hay sonido ni mouse.

**Mirar cómo está la máquina.** `ps` muestra qué se está ejecutando, `mem` cuánta memoria hay libre, `lspci` el hardware que encontró, y `ping` comprueba si otra máquina de la red responde.

**Instalarlo.** `run install` pone BooleOS en un disco vacío, que después arranca por sí solo, sin la ISO.

**Escribir programas para él.** El SDK tiene una plantilla, una biblioteca de C y una guía. Un programa que compiles puede ir al disco y ejecutarse sin recompilar el sistema.

## Cuando algo sale mal

Un programa que falla se cierra y el resto sigue funcionando. Si falla el propio sistema, o no consigue iniciar tres veces seguidas, vuelve en **Safe Mode**: un menú sencillo donde puedes ver qué pasó, mirar el disco y reiniciar. El menú de arranque también conserva la versión anterior, por si una nueva no funciona en tu máquina.

## Dónde funciona

En un PC con un procesador x86 de 32 bits, o en cualquier cosa que emule uno. Acepta teclados y mouse por PS/2 o USB, y discos IDE o SATA.

## Pruébalo

La forma más rápida es en tu navegador: [prueba BooleOS en el sitio](https://boolesystems.github.io/booleos/try/), sin instalar nada.

Para ejecutarlo en tu propia máquina no necesitas compilar nada. Descarga el zip de la versión más reciente en la [página de versiones](https://github.com/BooleSystems/BooleOS/releases), instala [QEMU](https://www.qemu.org/download/) y sigue el `README.txt` que viene dentro. La [guía de inicio rápido](../docs/quickstart.md) tiene los mismos pasos con más detalle. En el prompt, `help` lista los comandos.

## Lo que no es

No puedes usar BooleOS en lugar de tu sistema de todos los días. No hay navegador web, ni sonido, ni Wi-Fi, y se prueba en emuladores (QEMU y Bochs), todavía no en PC reales. Solo ejecuta sus propios programas.

Para ejecutar programas de BooleOS en Linux o Windows, sin máquina virtual, existe [Balun](https://github.com/BooleSystems/balun).

## Hacia dónde va

Esta es una versión candidata de la 1.0: a partir de la 1.0, un programa compilado para BooleOS debería seguir funcionando en todas las versiones 1.x posteriores. La [hoja de ruta](ROADMAP.es.md) dice lo que falta.

## Para desarrolladores

Cómo funciona, cómo compilarlo y cómo escribir programas para él está en [la documentación](../docs/README.md). Para contribuir, lee [CONTRIBUTING.md](../CONTRIBUTING.md).

## Licencia

GPL-3.0-or-later, con una excepción para que tus programas para BooleOS no tengan que ser GPL. Las bibliotecas con las que se enlazan los programas y la plantilla del SDK son MIT. Las versiones hasta la 0.24.2 eran MIT. Los detalles están en [LICENSE](../LICENSE).
