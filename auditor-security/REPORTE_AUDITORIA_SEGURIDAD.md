# Reporte de auditoría de seguridad — Forclip

**Fecha:** 28 de diciembre de 2026  
**Ámbito:** robo de datos del portapapeles (contraseñas, correos y datos sensibles) en el **modo privacidad** y en el **copiado/pegado de autocompletado**.  
**Proyecto:** Forclip 1.1.0 — aplicación nativa en `native/` y extensión de GNOME Shell `forclip@abismalmx.github`.  
**Resultado:** 2 vulnerabilidades corregidas y verificadas (menú D-Bus de bandeja sin autorización y suplantación de la extensión); el autocompletado fue ajustado para seguir disponible en modo privacidad y caducar según el plazo de sus ajustes.

---

## 1. Alcance y límites

Se revisó únicamente el riesgo de que un proceso local sin privilegios obtenga datos del portapapeles o de los búferes de Forclip, con foco en:

- Modo privacidad y temporizador de borrado del portapapeles.
- Atajos Ctrl+Alt+C / Ctrl+Alt+V y búfer de autocompletado.
- Interfaces D-Bus expuestas por Forclip y por la extensión de GNOME Shell.
- Menú de bandeja StatusNotifierItem / D-BusMenu.
- Límites de lectura del portapapeles y marcas sensibles MIME.

No fue una auditoría general de toda la aplicación ni de GNOME/AT-SPI. Las pruebas activas se hicieron solo contra instancias aisladas dentro de Podman con datos sintéticos; no se accedió al portapapeles real ni a secretos de la sesión del usuario.

---

## 2. Metodología y contención

- **Podman rootless** 6.2.1 con imagen Fedora 45 desechable y paquetes oficiales de Fedora instalados sin red dentro del contenedor.
- Contenedores de prueba ejecutados con:
  `--network=none --read-only --cap-drop=all --security-opt=no-new-privileges --memory=1g --pids-limit=256 --cpus=1`.
- Montaje del repositorio en solo lectura (`/src:ro`) y un directorio temporal propio para artefactos.
- Sesión D-Bus privada con `dbus-run-session`, pantalla virtual `Xvfb` + `openbox`, portapapeles sintético con `xclip` y AT-SPI real con una app GTK de prueba.
- Datos canario sintéticos, por ejemplo `S3cr3t-Canary-FORCLIP-AUDIT-0123456789 user@example.test`.
- Compilación con `gcc` y las dependencias del proyecto; pruebas unitarias nativas existentes: **4180 comprobaciones aprobadas** en el binario final.
- Verificación de sintaxis JavaScript con `gjs 1.90.2` (con control negativo).
- Todos los recursos Podman temporales, imágenes y archivos de trabajo fueron eliminados al terminar; solo permanece la imagen base preexistente `fedora:45`.

---

## 3. Hallazgos

### H-01 — Alta — Menú y acciones de bandeja D-Bus sin autorización

**Estado:** corregido y verificado.

**Ubicación:**
- [`native/src/tray.c:606`](../native/src/tray.c#L606) — nuevo `tray_sender_is_host`.
- [`native/src/tray.c:636`](../native/src/tray.c#L636) — control en `menu_method_call`.
- [`native/src/tray.c:782`](../native/src/tray.c#L782) — control en `sni_method_call`.

**Precondiciones:** cualquier proceso local del mismo usuario conectado al bus de sesión.

**Impacto confirmado:** el menú `com.canonical.dbusmenu` y las acciones `org.kde.StatusNotifierItem` aceptaban llamadas de cualquier proceso. Un atacante podía:

1. Leer previsualizaciones de hasta 44 caracteres de todas las entradas de texto y miniaturas PNG de imágenes mediante `GetLayout`.
2. Invocar `Event` sobre el ítem `Modo privacidad` (ID 3) para **apagar o encender el modo privacidad** sin interacción del usuario.
3. Tras apagar privacidad, esperar una copia sensible y leer su vista previa, o invocar `Event` sobre una entrada (ID 100+) para **restaurar el contenido completo al portapapeles**.
4. Invocar acciones de borrado, cierre de Forclip, apertura de ventana/ajustes o activación del icono.

**Evidencia mínima (entorno aislado con datos sintéticos):**

```text
GetLayout sin autorización -> "... label: 'S3cr3t-Canary-FORCLIP-AUDIT-0123456789 user…' ..."
Event(3, clicked) -> modo privacidad activado
Event(3, clicked) -> modo privacidad desactivado por el atacante
Nueva copia capturada y visible en GetLayout
Event(100, clicked) + xclip -> texto completo restaurado en el portapapeles
```

**Causa raíz:** los métodos D-Bus del menú de bandeja no comprobaban el remitente. D-BusMenu está pensado para el anfitrión de la bandeja (en GNOME, la extensión AppIndicator dentro de GNOME Shell), no para clientes arbitrarios.

**Parche:** todas las llamadas a `com.canonical.dbusmenu` y las acciones de `org.kde.StatusNotifierItem` se aceptan solo si el remitente es el propietario actual del nombre `org.gnome.Shell`; en caso contrario se devuelve `org.freedesktop.DBus.Error.AccessDenied`.

**Verificación después del parche:**
- Atacante local con `GetLayout`: `AccessDenied`.
- Atacante local con `Event(3, clicked)`: `AccessDenied`; el modo privacidad no cambia.
- Anfitrión legítimo simulado como `org.gnome.Shell`: `GetLayout` y `Event` funcionan, la vista previa se muestra y el modo privacidad se activa.
- Con privacidad activa, `GetLayout` del anfitrión legítimo no muestra entradas del historial.

---

### H-02 — Media/Baja — Suplantación de la extensión mediante el nombre D-Bus `io.github.abismalmx.Forclip.Privacy`

**Estado:** corregido y verificado.

**Ubicación:**
- [`native/src/main.c:2471`](../native/src/main.c#L2471) — `session_name_owned_by`.
- [`native/src/main.c:2488`](../native/src/main.c#L2488) — `clipboard_sender_is_extension`.

**Precondiciones:** el nombre `io.github.abismalmx.Forclip.Privacy` está libre (por ejemplo, extensión no activa o entorno sin la extensión cargada).

**Impacto confirmado:** un proceso local podía reclamar `io.github.abismalmx.Forclip.Privacy` y llamar a `IngestClipboard` en Forclip. Forclip lo aceptaba como si fuera la extensión legítima e incorporaba el contenido al historial. En la prueba aislada, el proceso falso inyectó `FakeExt-INJECTED-Canary-9999` y apareció en la bandeja. En una sesión GNOME normal el nombre lo posee GNOME Shell, por lo que la explotación depende de que la extensión no esté activa; se corrigió como endurecimiento de defensa en profundidad.

**Parche:** Forclip exige ahora que el remitente sea propietario tanto de `io.github.abismalmx.Forclip.Privacy` como de `org.gnome.Shell`. La extensión legítima de Forclip se ejecuta dentro de GNOME Shell, por lo que su conexión cumple ambas condiciones.

**Verificación:**
- Proceso falso con solo `PRIVACY_BUS`: `AccessDenied` al llamar `IngestClipboard`.
- Patrón legítimo (misma conexión con `PRIVACY_BUS` + `org.gnome.Shell`): `IngestClipboard -> OK` y la entrada se muestra en la bandeja.

---

### Comportamiento del autocompletado en modo privacidad (requisito de producto)

**Estado:** ajustado según el requisito del usuario y verificado.

**Decisión final:** el autocompletado **sí debe funcionar cuando el modo privacidad está activo**. No se bloquea por `privacy_mode` y su búfer se descarta según el plazo configurado en **Ajustes → Autocompletado** (1 a 60 segundos, 5 segundos por defecto), de forma independiente del temporizador de privacidad.

**Implementación vigente:**
- [`native/src/main.c:1053`](../native/src/main.c#L1053) — `apply_privacy` no descarta ni bloquea el autocompletado.
- [`native/src/main.c:2399`](../native/src/main.c#L2399) — `on_autocomplete_requested` no rechaza peticiones por estar en modo privacidad.
- [`native/src/main.c:938`](../native/src/main.c#L938) — `schedule_autocomplete_expiry` calcula el vencimiento con `app->autocomplete_seconds`.
- [`native/src/main.c:1863`](../native/src/main.c#L1863) — `on_autocomplete_seconds_changed` actualiza el plazo y reprograma una copia pendiente.
- [`native/shell/forclip@abismalmx.github/extension.js:323`](../native/shell/forclip@abismalmx.github/extension.js#L323) — `_onAutocompleteShortcut` no bloquea los atajos por modo privacidad.

**Pruebas dinámicas con el binario final (modo privacidad activado antes de pegar):**

| Escenario | Resultado |
|---|---|
| Ctrl+Alt+C, activar privacidad, Ctrl+Alt+V dentro del plazo (5 s por defecto) | **Inserta** el texto; el autocompletado funciona en privacidad |
| Ctrl+Alt+C, activar privacidad, esperar 6 s (> 5 s) y Ctrl+Alt+V | **No inserta**; el búfer caducó según el plazo configurado |
| Sin modo privacidad | **Inserta** normalmente |

**Riesgo residual asumido:** mientras el modo privacidad está activo, el texto seleccionado con Ctrl+Alt+C permanece en un búfer bloqueado en RAM hasta que se usa, vence el plazo de autocompletado, se bloquea la sesión o se sale de Forclip. No se encontró un canal para que otro proceso local lea ese búfer durante este análisis; sí puede ser insertado en la aplicación que tenga el foco cuando el usuario pulsa Ctrl+Alt+V.

---

## 4. Comprobaciones descartadas o sin explotación

- **Secuestro del nombre `io.github.abismalmx.Forclip`:** se probó `RequestName` con `REPLACE_EXISTING` (flags 6 y 7). El bus respondió `3 (EXISTS)`; el propietario siguió siendo Forclip. GApplication no permite reemplazo mientras está en ejecución.
- **Lectura del portapapeles durante la ventana de privacidad:** cualquier aplicación con acceso al portapapeles puede leer el contenido mientras está disponible antes del borrado (1–60 s). Es una limitación inherente al portapapeles; en XWayland además puede no depender del foco.
- **AT-SPI:** otras aplicaciones locales con accesibilidad pueden leer selecciones o textos accesibles de otras apps; Forclip no puede impedirlo. No se auditó en profundidad la exposición de la ventana oculta de Forclip a AT-SPI.
- **Marca sensible MIME:** Forclip respeta `x-kde-passwordmanagerhint`, pero depende de que la aplicación emisora la publique.

---

## 5. Archivos modificados

| Archivo | Cambio |
|---|---|
| [`native/src/tray.c`](../native/src/tray.c) | Autorización del remitente en métodos D-Bus del menú y del icono de bandeja contra el propietario de `org.gnome.Shell`. |
| [`native/src/main.c`](../native/src/main.c) | Verificación de que la extensión pertenece a `PRIVACY_BUS` y a `org.gnome.Shell`; el autocompletado se mantiene operativo en privacidad y caduca por su plazo configurado. |
| [`native/shell/forclip@abismalmx.github/extension.js`](../native/shell/forclip@abismalmx.github/extension.js) | Revertido el bloqueo de atajos de autocompletado en modo privacidad; queda disponible. |
| [`native/README.md`](../native/README.md) | Documentado el comportamiento del autocompletado en privacidad y la autorización D-Bus de la bandeja. |
| [`README.md`](../README.md) | Misma actualización en la documentación raíz. |

Para la entrega 1.1.0 se actualizaron además la versión en `native/src/main.c`, `native/shell/forclip@abismalmx.github/metadata.json`, `native/packaging/forclip.spec`, `native/data/io.github.abismalmx.Forclip.metainfo.xml`, `README.md` y `native/README.md`, y se añadió el script `native/scripts/build-rpm.sh`.

---

## 6. Verificación ejecutada

- Compilación exitosa del binario final con `-Wall -Wextra -Wformat=2 -Werror=format-security`, PIE, RELRO, BIND_NOW y pila no ejecutable.
- `test-core`: `ok - 4180 comprobaciones nativas pasaron`.
- RPM 1.1.0 compilado en Podman Fedora 45: `%check` ejecutó `test-core` (4180 comprobaciones), el binario del RPM informa `Forclip 1.1.0`, la extensión y su metadato son idénticos a la fuente y `sha256sum -c dist/SHA256SUMS` coincide.
- PoC de bandeja D-Bus: ataque denegado antes/después; anfitrión legítimo funcional.
- PoC de extensión falsa: denegada; patrón de extensión legítima aceptado.
- PoC de autocompletado: funcional en privacidad dentro de 5 s, caducado tras 6 s, funcional sin privacidad.
- Sintaxis de la extensión: `JS_SYNTAX_OK` y control negativo correcto con `gjs 1.90.2`.

---

## 7. Limitaciones y tareas pendientes

- La extensión se probó con sintaxis validada y señales D-Bus simuladas desde un proceso que posee `org.gnome.Shell`; no se ejecutó dentro de una instancia real de GNOME Shell en laboratorio.
- No se validó específicamente el cambio interactivo del plazo de autocompletado en la ventana de Ajustes; se revisó la ruta de código que lo aplica y se probó el vencimiento con el valor por defecto de 5 s.
- El RPM 1.1.0 con estos parches está compilado en `dist/forclip-1.1.0-1.fc45.x86_64.rpm` (sin firmar), con tarball fuente en `native/build/forclip-1.1.0.tar.gz` y sumas actualizadas en `dist/SHA256SUMS`. No se instaló en el sistema: el binario instalado en `/usr/bin/forclip` y la extensión instalada en `/usr/share/gnome-shell/extensions/forclip@abismalmx.github` siguen siendo la versión 1.0.9 sin estos parches.
- Para aplicar los cambios: instalar el RPM 1.1.0 (`sudo dnf install ./dist/forclip-1.1.0-1.fc45.x86_64.rpm`) o compilar según `native/README.md`, y reiniciar la sesión de GNOME para recargar la extensión.
- No se cubrió la ventana oculta de Forclip frente a AT-SPI ni un análisis general de GNOME Shell/Mutter fuera de los flujos solicitados.
