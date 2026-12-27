<!-- translation-source-sha256: 2093d286c02a6638 -->
# Hoja de ruta

Lo que está planeado. Lo que ya se publicó está en [CHANGELOG.md](../CHANGELOG.md), y cómo funciona cada sistema está en [docs/](../docs/README.md).

## v1.0.0

`v1.0.0-rc.7` lleva la candidata a ABI 1.0 ([docs/abi-review-1.0.md](../docs/abi-review-1.0.md)) y DOOM listo para ejecutar.

- La persona dueña del proyecto prueba la versión candidata en un PC real, DOOM incluido. Si aparece un problema, sale como `v1.0.0-rc.8`, y así sucesivamente; mientras se prueban las candidatas, la ABI todavía puede cambiar.
- `v1.0.0` se etiqueta solo después de que esa persona la haya probado y lo haya dicho. A partir de ahí, un cambio sigue la Fase 29: un número nuevo, la llamada antigua se conserva marcada como `obsolete`, y los programas `compat` guardados (`tools/compat/1.0/`) son las pruebas que todo kernel 1.x debe pasar en la CI.

## No bloquean la versión

- Safe Mode: una acción de borrado y una comprobación de disco con "solo verificar" y "verificar y reparar".
- VirtualBox en las pruebas, cuando haya un anfitrión de pruebas con virtualización por hardware.
- Probar [docs/setup.md](../docs/setup.md) de principio a fin en Windows.

En esta hoja de ruta no hay gestor de paquetes: se consideró y se decidió no hacerlo.

## Después de la 1.0: Anode, el SDK en su propio repositorio

Anode es el nombre del SDK de BooleOS, elegido por la persona dueña del proyecto el 2026-12-12. Hasta la 1.0 se queda en este repositorio (`sdk/`, libnos en `user/lib/`, `docs/sdk.md`), porque la ABI cambia con cada versión y un repositorio aparte necesitaría cada vez dos versiones coordinadas. Cuando la Fase 35 congele la ABI, Anode pasa a su propio repositorio como un paquete listo para descargar: el compilador cruzado, las cabeceras y la biblioteca de libnos, y Balun para ejecutar programas en el propio sistema de quien desarrolla.

## Después de la 1.0: ventanas

Salió de la Fase 28, que entrega un lanzador a pantalla completa (Raster) y la tecla Super. Un sistema de ventanas es API nueva sobre la ABI congelada, así que es trabajo MINOR, no un MAJOR nuevo.

- Ventanas: varios programas en pantalla a la vez, cada uno dibujando en su propio rectángulo; Cathode los compone.
- **Alt+Tab** cambia entre los programas abiertos (el teclado va al que está delante y los demás esperan, como ya hace el Raster de la tecla Super con el programa de debajo).
- La tecla Super sigue abriendo y cerrando Raster encima de las ventanas.

## Después de la 1.0: otras arquitecturas

Un plan breve, no un compromiso de fechas. El orden importa más que la lista.

- **1.0 = la ABI congelada**, con compatibilidad para los programas antiguos: un programa compilado para la 1.0 sigue ejecutándose en todas las versiones 1.x (la Fase 29 fija las reglas, incluida una ABI que no depende de la arquitectura).
- **Los ports vienen después:** x86-64, ARM, LoongArch y RISC-V, cada uno como un directorio nuevo junto a `arch/x86` (Fase 27) detrás de las mismas interfaces. Un port es trabajo MINOR (aditivo), no un MAJOR nuevo, mientras la ABI de las llamadas al sistema no cambie.
- **Cerca del final de 0.x, un x86-64 mínimo que solo arranca en QEMU** (modo largo, paginación, salida serie, la HAL respondiendo) para demostrar que la separación de la Fase 27 y la ABI independiente de la arquitectura de la Fase 29 aguantan antes de que la 1.0 las congele. Es una prueba del diseño, no un port con soporte.
- **Un formato de programa portable, en el espíritu de WebAssembly.** Un binario que se ejecuta en todas las arquitecturas, compilado o interpretado por el sistema en la primera ejecución, para que un programa no necesite una compilación por arquitectura. Se investigará después de la 1.0; el paquete multiarquitectura de la Fase 29 cubre el hueco hasta entonces.
- **Un traductor de x86-32 para los demás ports**, para que los programas compilados para x86 de 32 bits en 1.x sigan ejecutándose en x86-64, ARM, LoongArch y RISC-V (como Rosetta o FEX). x86-64 puede ejecutarlos primero de forma nativa en un modo de compatibilidad; el traductor es para el resto.
- **El sistema x86 de 32 bits pasa a ser una LTS congelada** (solo correcciones de seguridad y de errores) en la versión 1.x en la que los demás ports estén listos.
