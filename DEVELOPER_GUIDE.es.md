# Forclip — Guía de desarrollo y arquitectura

[English](DEVELOPER_GUIDE.md) · [Guía de usuario](USER_GUIDE.es.md) · [Política de seguridad](SECURITY.es.md)

Esta guía está dirigida a quienes modificarán, compilarán, revisarán o empaquetarán Forclip 1.1.0. Describe la aplicación nativa actual y la extensión activa de Shell según los archivos del proyecto. Los módulos JavaScript antiguos de la raíz pertenecen a una extensión retirada y no forman parte de la compilación RPM actual.

## Contenido

1. [Orientación del proyecto](#1-orientación-del-proyecto)
2. [Estructura del repositorio](#2-estructura-del-repositorio)
3. [Topología de ejecución](#3-topología-de-ejecución)
4. [Captura e historial](#4-captura-e-historial)
5. [Flujos de privacidad y caducidad](#5-flujos-de-privacidad-y-caducidad)
6. [Extensión GNOME Shell y D-Bus](#6-extensión-gnome-shell-y-d-bus)
7. [Límites de memoria y entrada](#7-límites-de-memoria-y-entrada)
8. [Compilar, probar y empaquetar](#8-compilar-probar-y-empaquetar)
9. [Configuración y datos persistentes](#9-configuración-y-datos-persistentes)
10. [Guía de contribución](#10-guía-de-contribución)
11. [Invariantes de seguridad](#11-invariantes-de-seguridad)
12. [Brechas y solución de problemas](#12-brechas-y-solución-de-problemas)

## 1. Orientación del proyecto

Forclip tiene dos componentes de ejecución que cooperan:

1. La aplicación nativa GTK 4/libadwaita administra el modelo del historial, la interfaz y los ajustes, el acceso al portapapeles con la ventana activa, los búferes protegidos y las interfaces D-Bus de bandeja.
2. La extensión de GNOME Shell se ejecuta dentro de Shell. Proporciona avisos de cambios del portapapeles en segundo plano, escritura/vaciado cuando Wayland lo requiere, alojamiento de bandeja y autocompletado de un solo uso mediante accesibilidad.

La extensión es opcional para el uso básico con ventana, pero el comportamiento de Wayland en segundo plano depende de ella. La app y la extensión se comunican mediante el bus de sesión. El RPM instala el ejecutable nativo, metadatos/iconos de escritorio y archivos de la extensión.

### Qué está vigente y qué es histórico

| Ruta | Estado | Función |
| --- | --- | --- |
| `native/src/` | Activo | App nativa C y auxiliares sensibles a seguridad. |
| `native/shell/forclip@abismalmx.github/` | Activo | Extensión GNOME Shell que se empaqueta con la app. |
| `native/data/` | Activo | Entrada de escritorio, datos AppStream e iconos. |
| `native/packaging/forclip.spec` | Activo | Dependencias RPM, reglas de compilación/instalación y changelog. |
| `native/scripts/build-rpm.sh` | Activo | Compilación y ejecución de pruebas en Fedora/Podman. |
| `extension.js`, `clipboard.js`, `history.js`, `indicator.js`, `prefs.js`, `memory.js`, `schemas/`, `tests/` de la raíz | Retirado | Implementación anterior de la extensión, conservada como referencia; el RPM actual no la instala. |

## 2. Estructura del repositorio

```text
Forclip/
├── native/
│   ├── src/
│   │   ├── main.c          # GApplication, UI, portapapeles, ajustes y D-Bus
│   │   ├── history.c/.h    # Entradas en memoria limitadas y con caducidad
│   │   ├── secure.c/.h     # Memoria bloqueada, crecimiento, borrado y endurecimiento
│   │   ├── util.c/.h       # MIME, texto, metadatos de imagen y retención
│   │   ├── tray.c/.h       # StatusNotifierItem y D-BusMenu
│   │   └── autocomplete.c/.h # Lectura/inserción de texto por AT-SPI
│   ├── shell/forclip@abismalmx.github/
│   │   ├── extension.js    # Puente del portapapeles, temporizador y atajos
│   │   └── metadata.json   # Identidad y versiones compatibles de Shell
│   ├── data/               # .desktop, AppStream e iconos hicolor
│   ├── tests/test-core.c   # Pruebas nativas de memoria/historial/utilidades
│   ├── packaging/forclip.spec
│   └── scripts/build-rpm.sh
├── auditor-security/REPORTE_AUDITORIA_SEGURIDAD.md
├── LICENSE
├── README.md / README.es.md
├── USER_GUIDE*.md
├── DEVELOPER_GUIDE*.md
└── SECURITY*.md
```

No hay manifiesto npm, lockfile, manifiesto Cargo ni otro grafo declarado de dependencias de terceros. Las dependencias nativas de compilación y ejecución son paquetes del sistema indicados en la especificación RPM y el script.

## 3. Topología de ejecución

```text
Dueño del portapapeles ── GDK / extensión de Shell ── D-Bus de sesión ── app nativa
                                                                         ├─ historial protegido
                                                                         ├─ UI GTK/libadwaita
                                                                         └─ StatusNotifierItem / D-BusMenu
App enfocada ── acelerador GNOME Shell + AT-SPI ── D-Bus de sesión ── búfer de un uso
```

El proceso nativo es una `GApplication` única. `forclip_startup()` inicializa restricciones del proceso, el modelo de historial, observadores/objetos del bus y listeners de portapapeles; `forclip_activate()` muestra la ventana principal. Los valores predeterminados en `main.c` son 5 minutos de retención, 50 entradas, 5 segundos de privacidad y 5 segundos de autocompletado.

Sin la extensión, GDK puede avisar de cambios mientras la app está activa, pero Wayland no proporciona notificaciones confiables de segundo plano a un cliente nativo común. Con la extensión, Shell lee los MIME del portapapeles y envía contenido aceptado a Forclip por D-Bus. El lado nativo vuelve a validar tamaño y bytes antes de guardar.

## 4. Captura e historial

1. `request_capture()` elige un MIME compatible e inicia una lectura GDK asíncrona.
2. Se limita la entrada antes de reservar/procesar: texto máximo 1 MiB e imágenes máximo 4 MiB.
3. El texto debe ser UTF-8 estricto y no contener NUL. Se leen dimensiones PNG/JPEG y se limitan antes de decodificar; el máximo es 16 megapíxeles y 32.768 píxeles por lado.
4. La ruta de imagen usa GdkPixbuf/glycin para crear una representación de miniatura limitada.
5. `history_add()` guarda el `SecureBuf` recibido, deduplica según el modelo y elimina entradas por antigüedad, cantidad o límite lógico de 64 MiB.
6. La UI y la bandeja actualizan vistas previas. La bandeja muestra como máximo ocho entradas recientes; el historial puede retener hasta 500.

`history.c` es responsable del ciclo de vida y llama a la limpieza segura al quitar, vencer, vaciar o destruir el historial. Mantén explícita la propiedad de MIME y datos: después de transferir un búfer correctamente al historial, el llamador ya no debe liberarlo.

## 5. Flujos de privacidad y caducidad

El modo privacidad pertenece a la sesión; no es una preferencia persistente. Al activarlo se borra el historial, se pausa la captura nativa y se pide a la extensión de Shell limpiar/reemplazar el portapapeles y aplicar caducidad por copia cuando está disponible. El portapapeles se vacía después de 1 a 60 segundos (5 por defecto). Si la extensión no está disponible, la app usa su ruta nativa cuando es posible. Al desactivar privacidad, se vacía la última copia privada antes de reanudar la captura normal.

Si cambia el plazo, se recalcula la caducidad de la copia actual desde su hora original; no se reinicia su reloj. Los manejadores de bloqueo y cierre de sesión limpian historial/portapapeles al recibir las señales GNOME compatibles. Cerrar la ventana la oculta; salir desmonta temporizadores, observadores, registros D-Bus y búferes propios.

El autocompletado de un solo uso es independiente del modo privacidad. La app acepta solicitudes de atajos, comprueba identidad y fecha de solicitud, lee o inserta mediante AT-SPI y conserva como máximo 64 KiB en un búfer protegido. Caduca entre 1 y 60 segundos, 5 por defecto, y se limpia al usar, vencer, recibir el evento de bloqueo/cierre compatible o terminar la app.

## 6. Extensión GNOME Shell y D-Bus

La extensión activa está en `native/shell/forclip@abismalmx.github/extension.js`. Expone el servicio de privacidad/portapapeles y solicita acciones a la app nativa. Durante la captura filtra MIME no compatibles/sensibles y limita el tamaño; la app nativa también comprueba al remitente y valida los bytes.

Controles D-Bus relevantes en la app nativa:

- Los métodos `com.canonical.dbusmenu` y `org.kde.StatusNotifierItem` solo aceptan al remitente que posee actualmente `org.gnome.Shell`.
- La ingestión del portapapeles requiere que el remitente posea tanto el nombre de privacidad de Forclip como `org.gnome.Shell`, consistente con la extensión ejecutada dentro de Shell.
- Las solicitudes de autocompletado validan identidad del remitente y rechazan fechas futuras o antiguas fuera de la ventana aceptada.

La auditoría registra pruebas de clientes locales falsos y de un anfitrión Shell simulado aceptado. Conserva la autorización en cada método expuesto; un nombre D-Bus conocido por sí solo no demuestra identidad del proceso.

## 7. Límites de memoria y entrada

`secure.c` usa regiones anónimas de `mmap` y exige que `mlock()` tenga éxito. Solicita `MADV_DONTDUMP` y, cuando existe, `MADV_WIPEONFORK`; sobrescribe la región completa mediante escrituras volátiles y luego la desbloquea y desmonta. Al crecer un búfer, reserva otra región bloqueada, copia los bytes vivos y limpia la anterior. Si no puede bloquear memoria, falla la reserva en vez de guardar silenciosamente el portapapeles en heap desprotegido.

Al iniciar, `secure_runtime_init()` solicita `RLIMIT_CORE=0`, `PR_SET_DUMPABLE=0`, `PR_SET_NO_NEW_PRIVS` y `umask(077)`. En el código actual varias llamadas son de mejor esfuerzo; la documentación debe decir “solicita/intenta” y no asegurar que el kernel aceptó todos los controles. Cadenas/píxeles GTK, el compositor y proveedores AT-SPI pueden generar copias fuera de `SecureBuf`.

`util.c` concentra comparación MIME, reconocimiento de marcas sensibles, validación UTF-8, vistas previas y conversión/rangos de retención. No agregues formatos de imagen sin actualizar límites de bytes/dimensiones y pruebas.

## 8. Compilar, probar y empaquetar

### Comando de compilación

Desde la raíz del proyecto en un host con Podman:

```bash
./native/scripts/build-rpm.sh
```

El script inicia un contenedor Fedora 45, instala compilador y paquetes de desarrollo, prepara solo los archivos que enumera, compila el RPM con `rpmbuild`, compila el binario de pruebas nativas, lo ejecuta y escribe artefactos en `dist/` y `native/build/`. Necesita acceso a repositorios Fedora salvo que la imagen/caché ya tenga los paquetes. No firma el RPM. La etapa de empaquetado copia actualmente `README.md` y `LICENSE`; revísala si cambian el README o los archivos necesarios para el release.

### Evidencia de pruebas nativas

`native/tests/test-core.c` cubre memoria segura, validación/utilidades y límites del historial. `%check` del RPM y el script compilan y ejecutan este binario. El informe de seguridad existente registra 4.180 aserciones exitosas para el binario 1.1.0 revisado. Ese conteo no cubre todas las rutas GTK, UI, extensión Shell o D-Bus. La carpeta `tests/` de la raíz prueba la implementación JavaScript retirada y no la ejecuta el script RPM actual.

### Contenido del paquete y releases

`native/packaging/forclip.spec` instala `/usr/bin/forclip`, archivos de escritorio/AppStream/iconos, la extensión GNOME y su documentación. Declara dependencias del sistema y opciones de endurecimiento del compilador/enlazador. La raíz publicable incluye `.github/workflows/codeql.yml` para C/C++ y JavaScript y `renovate.json`, adaptado de la configuración de MySecret. Renovate agrupa actualizaciones de GitHub Actions, fija sus referencias a digests, espera tres días para versiones normales y permite PR de vulnerabilidad fuera del calendario semanal. La integración de alertas GitHub requiere habilitar Dependabot alerts y el grafo de dependencias, y dar permiso de lectura a la app; no hay manifests compatibles aquí, así que no está establecido el alcance de PR de vulnerabilidad de paquetes. La opción OSV de Renovate es experimental y este árbol no tiene dependencias directas compatibles que pueda analizar. Esta configuración no actualiza los paquetes Fedora sin versión de la especificación RPM. No hay CI general, workflow release ni firma automática de RPM. El workflow/config no pueden ejecutarse hasta subir esta carpeta a GitHub y activar Renovate para ese repo.

`codeql.yml` es un workflow de configuración avanzada de CodeQL. Después de subirlo, no actives también la configuración predeterminada de CodeQL para los mismos lenguajes salvo que quites el workflow avanzado; ejecutar ambos crea configuraciones de análisis duplicadas.

## 9. Configuración y datos persistentes

Retención, cantidad máxima, privacidad, plazo de privacidad y plazo de autocompletado son ajustes de sesión en memoria. La aplicación escribe una entrada XDG de inicio automático por usuario solo si se activa **Abrir Forclip al iniciar sesión**. No persiste deliberadamente el historial ni los búferes de autocompletado. El sistema operativo, GTK, GNOME Shell, AT-SPI, el cargador glycin y otros procesos del escritorio quedan fuera del control completo de la app.

## 10. Guía de contribución

| Cambio | Archivos principales | Mantener alineado |
| --- | --- | --- |
| Validación/límites de portapapeles o imagen | `native/src/main.c`, `native/src/util.c` | `native/tests/test-core.c`, guías de usuario/seguridad y límite de extensión si aplica |
| Propiedad/borrado de búferes | `native/src/secure.c`, `native/src/history.c` | Pruebas y guía de seguridad; revisar cada salida temprana/error |
| Temporizador de privacidad | `native/src/main.c`, `native/shell/.../extension.js` | Guía de usuario, informe de seguridad y pruebas de caducidad |
| Acciones/autorización de bandeja | `native/src/tray.c` | Regresión D-Bus e informe enfocado |
| Atajos/AT-SPI de Shell | `native/shell/.../extension.js`, `native/src/autocomplete.c`, `native/src/main.c` | Plazo de autocompletado, errores y sintaxis de extensión |
| Dependencia o runtime RPM | `native/packaging/forclip.spec`, `native/scripts/build-rpm.sh` | Requisitos de compilación, contenido del paquete e instalación |
| Comportamiento visible | `native/src/main.c`, `native/README.md` | Ambas guías de usuario e información AppStream cuando corresponda |

Prefiere cambios acotados con un caso de regresión específico. Conserva claro el comportamiento de sesión/UI, mantiene privilegios mínimos y documenta aparte los controles de mejor esfuerzo y los resultados verificados.

## 11. Invariantes de seguridad

1. No recurras silenciosamente a memoria heap ordinaria para datos del portapapeles si no se pudo bloquear el búfer.
2. Aplica límites antes de reservas/decode sin límite; vuelve a validar en el límite nativo aunque Shell ya haya comprobado el dato.
3. Rechaza texto UTF-8 inválido o con NUL.
4. Limpia cada búfer propio al quitar, vencer, reemplazar, cerrar la app o recibir eventos de sesión pertinentes.
5. Mantén separadas la pausa/caducidad del modo privacidad y la caducidad propia del autocompletado.
6. Autoriza cada solicitud D-Bus de bandeja/portapapeles/autocompletado en el método; prueba tanto remitentes rechazados como el anfitrión esperado.
7. Explica los límites del vaciado del portapapeles: otros procesos pueden haber copiado el contenido.
8. No afirmes ausencia de red, persistencia o ejecución de shell sin revisar código y empaquetado.

## 12. Brechas y solución de problemas

- El workflow CodeQL y la config Renovate están preparados en la raíz publicable, pero no habrá ejecuciones remotas ni PR de Renovate hasta alojar el proyecto y activar el bot para ese repo. El escaneo de secretos GitHub, alertas Dependabot, reportes privados de vulnerabilidades y notificaciones también requieren un repositorio remoto y opciones/plan compatibles.
- La auditoría existente tiene alcance enfocado, no es una revisión general. Indica que se validó sintaxis de la extensión y se simuló su flujo D-Bus, pero no se probó dentro de un laboratorio GNOME Shell real.
- El informe dice que el cambio interactivo de plazo se revisó en código, pero no se probó específicamente de extremo a extremo.
- La implementación actual declara GNOME Shell 51+ en metadatos/extensión y RPM; no afirmes compatibilidad más amplia que la verificada.
- Los iconos no tienen un registro separado de procedencia/crédito en los archivos del proyecto. Resuelve sus derechos antes de publicar.

Si falla el RPM, revisa Podman, acceso a repositorios Fedora y la lista de paquetes de desarrollo del script/spec. Si no aparece la extensión, valida su UUID y reinicia la sesión GNOME. Si fallan pruebas D-Bus, revisa quién posee `org.gnome.Shell` en la sesión de prueba en vez de relajar las comprobaciones del remitente.
