# Forclip 1.1.1 — aplicación nativa GTK 4 con libadwaita

**Creada por Anthony Rios Licea (abismalmx).** Aplicación nativa para Fedora Workstation 45 (GNOME 51 / Wayland) que mantiene un historial temporal en memoria de texto e imágenes del portapapeles, con búsqueda de borrado seguro en sus propios búferes, bandeja StatusNotifierItem, ventana de ajustes y empaquetado como RPM firmado.

## Instalación

El RPM 1.1.1 se distribuye sin firma. Desde el directorio `dist/`:

```bash
sha256sum -c SHA256SUMS
sudo dnf install ./forclip-1.1.1-1.fc45.x86_64.rpm
```

Si tienes instalada una versión superior (2.1.0-3), RPM considera 1.1.1 como una versión anterior; usa `sudo dnf install --allow-downgrade ./forclip-1.1.1-1.fc45.x86_64.rpm` o desinstala antes con `sudo dnf remove forclip`. Después de instalar, cierra sesión y vuelve a entrar para que GNOME Shell cargue la extensión corregida, ya que GNOME 51 no recarga el código de una extensión ya cargada.

También se pueden verificar los resúmenes del RPM antes de instalar:

```bash
rpm --checksig --nosignature forclip-1.1.1-1.fc45.x86_64.rpm
```

Dependencias de ejecución: `gtk4`, `libadwaita`, `gdk-pixbuf2`, `glib2`, `at-spi2-core`, `glycin-loaders`, `bubblewrap`, `gnome-shell` (51 o posterior), `gnome-shell-extension-appindicator` y bibliotecas base del sistema. La extensión de GNOME Shell «AppIndicator and KStatusNotifierItem Support» es una dependencia obligatoria que `dnf` instala automáticamente; si no queda habilitada, actívala o cierra sesión y vuelve a entrar. El paquete no incluye scriptlets RPM ni privilegios elevados.

## Uso

- Abre **Forclip** desde el menú de aplicaciones. La ventana muestra el logotipo, el resumen con chips de elementos y retención, las acciones principales, la lista de entradas y la cita «Creado por Anthony Rios Licea (abismalmx)» al pie.
- Pulsa **Capturar ahora** para volver a leer el portapapeles en cualquier momento.
- Cada entrada se muestra de más reciente a más antigua con vista previa de texto o miniatura de imagen, su tipo, tamaño y antigüedad.
- **Restaurar** coloca la entrada de nuevo en el portapapeles. Con la extensión activa funciona incluso en segundo plano; si cierras la ventana, Forclip se oculta y continúa en la bandeja.
- **Quitar** elimina una entrada y sobrescribe con ceros su búfer.
- **Borrar historial** vacía el historial y reemplaza el portapapeles real por contenido vacío; con la extensión activa funciona también desde la bandeja sin abrir la ventana.
- **Modo privacidad** borra el historial al activarse, pausa la captura y deja cada copia disponible durante el plazo elegido (de 1 a 60 segundos, 5 por defecto). Si ya había contenido al activar el modo, la cuenta de esa selección comienza al activarlo. Cambiar el plazo recalcula el vencimiento de la copia actual sin reiniciar su cuenta. Al salir del modo, se vacía el portapapeles antes de reanudar la captura.
- El **icono de la barra superior** (`io.github.abismalmx.Forclip`, el logotipo original) permanece mientras Forclip está en ejecución. Su menú mantiene el logotipo en la cabecera (que abre la ventana), muestra las entradas recientes con vista previa de texto o miniatura PNG de imagen justo debajo de **Modo privacidad** y, debajo del historial, las acciones **Borrar historial**, **Ajustes…** y **Salir** en ese orden. El menú se actualiza en tiempo real. El menú de bandeja no incluye la cita ni opciones redundantes de abrir o capturar. La interfaz sigue automáticamente el esquema claro u oscuro del sistema (por ejemplo, `prefer-dark` o `prefer-light` de GNOME) y reacciona a sus cambios en vivo.
- **Ajustes…** abre una ventana independiente desde la ventana principal o desde la bandeja, incluso si la ventana principal está oculta. Incluye:
  - Retención con valor y unidad en **Minutos** (1 a 1440) o **Segundos** (1 a 86400), con conversión automática al cambiar de unidad; 5 min por defecto.
  - **Entradas máximas** de 1 a 500; 50 por defecto.
  - **Modo privacidad** y **Borrar al bloquear o cerrar sesión** (activado por defecto, usa las señales D-Bus de bloqueo de pantalla y cierre de sesión de GNOME).
  - **Borrar historial ahora** y **Salir de Forclip**.
  - **Inicio automático → Abrir Forclip al iniciar sesión** abre la ventana principal al entrar al escritorio. Guarda la preferencia por usuario en el directorio XDG de inicio automático.
  - El resto de ajustes (retención, unidad, entradas máximas, modo privacidad, plazos y borrado al bloquear) se guardan por usuario en `~/.config/forclip/settings.ini` y se restauran al reiniciar la aplicación o encender el equipo. El contenido del historial nunca se guarda en disco.

En GNOME Wayland, el RPM instala **Forclip — Privacidad del portapapeles** con el UUID `forclip@abismalmx.github` (sustituye al anterior `forclip-privacy@abismalmx.local`). Forclip intenta activarla automáticamente al iniciar; también puedes activarla en Extensiones de GNOME o con `gnome-extensions enable forclip@abismalmx.github`. Si todavía no aparece, cierra sesión y vuelve a entrar. La extensión lee el portapapeles cuando cambia su propietario para enviarlo a Forclip por D-Bus (solo si Forclip está en ejecución), reemplaza el propietario del portapapeles al vaciarlo o vencer el plazo del modo privacidad y permite restaurar entradas en segundo plano. Respeta la marca sensible `x-kde-passwordmanagerhint` y no escribe en disco.

### Autocompletado de un solo uso

Con Forclip en ejecución y su extensión de GNOME activa, **Ctrl+Alt+C** guarda el texto seleccionado en el elemento enfocado y **Ctrl+Alt+V** lo inserta en la posición del cursor del campo de destino. La captura y la inserción requieren que las aplicaciones expongan la selección y el campo editable mediante AT-SPI. La extensión ignora las ventanas de GNOME Shell, la vista general y el estado bloqueado; en esos casos avisa sin descartar la copia (Ctrl+Alt+V conserva la copia hasta su vencimiento para que puedas enfocar una aplicación). Si falla la inserción en una aplicación enfocada, Forclip descarta la copia para evitar un reintento accidental. Si un atajo ya está ocupado, GNOME muestra un aviso.

Forclip reserva un búfer bloqueado en RAM para una sola selección de hasta 64 KiB de texto UTF-8. En **Ajustes → Autocompletado** se puede ajustar su plazo de 1 a 60 segundos, con 5 segundos por defecto e independiente del modo privacidad: el autocompletado sigue disponible con el modo privacidad activo y se borra según ese plazo. Una copia nueva borra la anterior e inicia su propia cuenta. El búfer también se descarta al intentar usarlo, al vencer su plazo, al bloquear o cerrar la sesión o al salir de Forclip. Los atajos no usan el historial ni el portapapeles. AT-SPI y las aplicaciones pueden crear copias temporales propias, y algunas aplicaciones publican el texto en la selección primaria al resaltarlo.

Con la extensión activa, Forclip recibe en tiempo real el contenido externo del portapapeles en segundo plano, tanto texto como imágenes, y actualiza la bandeja sin abrir la ventana. Sin la extensión activa, una aplicación nativa no recibe notificaciones automáticas en Wayland cuando está en segundo plano; en ese caso Forclip captura al activarse la ventana, al pulsar **Capturar ahora** o cuando el portapapeles cambia mientras la ventana está activa.

## Seguridad y límites

- El contenido del historial vive en búferes anónimos propios creados con `mmap`, bloqueados con `mlock`, excluidos de volcados con `MADV_DONTDUMP`, borrados en bifurcaciones con `MADV_WIPEONFORK` y sobrescritos con ceros volátiles antes de liberarlos.
- Al iniciar se fijan `RLIMIT_CORE=0`, `PR_SET_DUMPABLE=0`, `PR_SET_NO_NEW_PRIVS` y `umask(077)`.
- No hay código de red, telemetría, registro a disco, shell, carga dinámica de código, `setuid` ni capacidades. Solo se guardan en disco las preferencias del usuario (`~/.config/forclip/settings.ini` con modo 0600 y la entrada de inicio automático); el contenido del portapapeles nunca se guarda en disco. La decodificación de imágenes usa GdkPixbuf con el cargador aislado glycin, que inicia un proceso auxiliar fijo y confinado con bubblewrap; no se ejecutan comandos del usuario.
- Límites: texto 1 MiB, imagen 4 MiB, 16 megapíxeles de imagen, 32768 píxeles por lado, historial lógico 64 MiB. El límite real de memoria bloqueada depende de `RLIMIT_MEMLOCK` del sistema (habitualmente 8 MiB); si no hay cuota, se descartan entradas antiguas o se rechaza la captura con un aviso.
- El texto se valida como UTF-8 estricto y se rechaza si contiene NUL. Las imágenes se validan leyendo sus dimensiones PNG/JPEG antes de decodificarlas y se convierten directamente a miniatura limitada con GdkPixbuf/glycin.
- Si el portapapeles anuncia la marca MIME `x-kde-passwordManagerHint`, Forclip no lee ni guarda el contenido. La detección depende de que la aplicación emisora marque el contenido; no se hacen heurísticas sobre el texto.
- El menú de bandeja y sus acciones D-Bus (`com.canonical.dbusmenu` y `org.kde.StatusNotifierItem`) solo aceptan llamadas del proceso de GNOME Shell, que es el anfitrión de la bandeja; cualquier otro proceso recibe `AccessDenied`. Así no puede leer previsualizaciones del historial, apagar el modo privacidad ni restaurar entradas ajenas. La extensión y Forclip también comprueban que el contenido del portapapeles solo viaje entre conexiones del proceso de GNOME Shell y de Forclip.
- **Límite de borrado:** Forclip borra de forma segura sus propios búferes de historial y temporales, pero no puede garantizar un borrado forense absoluto de todas las copias. GTK mantiene cadenas y píxeles temporales para etiquetas, miniaturas y el proveedor del portapapeles; el compositor, la aplicación de origen, la aplicación de destino y el sistema operativo pueden conservar copias. Mientras una entrada está restaurada, el portapapeles debe ser legible por otras aplicaciones para poder pegar. Los búferes del historial están bloqueados con `mlock` para evitar swap, pero las copias internas de bibliotecas no están bajo control de Forclip.

## Compilación y empaquetado

Requisitos de compilación en Fedora:

```bash
sudo dnf install gcc gtk4-devel libadwaita-devel gdk-pixbuf2-devel glib2-devel at-spi2-core-devel \
  pkgconf-pkg-config rpm-build rpm-sign gnupg2
```

La especificación está en `packaging/forclip.spec`. El paquete se compila con `rpmbuild` y se firma con `rpmsign`; el binario se enlaza con PIE, RELRO, BIND_NOW y pila no ejecutable. Las pruebas unitarias de memoria segura, UTF-8, historial, retención y ajustes están en `tests/test-core.c` (4209 comprobaciones) y se ejecutan durante `%check`.

## Licencia

PolyForm-Noncommercial-1.0.0. Consulta `LICENSE` y [`COMMERCIAL-LICENSING.es.md`](COMMERCIAL-LICENSING.es.md). Las copias anteriores distribuidas bajo GPL-2.0-or-later conservan los derechos de esa licencia.
