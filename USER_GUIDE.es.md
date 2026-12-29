# Forclip — Guía de usuario

[English](USER_GUIDE.md) · [Guía de desarrollo](DEVELOPER_GUIDE.es.md) · [Política de seguridad](SECURITY.es.md)

Esta guía explica qué conserva Forclip, cómo se usan sus controles y hasta dónde llegan las funciones de privacidad. Forclip 1.1.0 es un historial del portapapeles de GNOME para texto e imágenes. La aplicación mantenida es nativa, hecha con GTK 4/libadwaita; una extensión de GNOME Shell agrega integración en segundo plano y autocompletado de texto de un solo uso.

## Contenido

1. [Qué hace Forclip](#1-qué-hace-forclip)
2. [Antes de instalar](#2-antes-de-instalar)
3. [Instalar e iniciar](#3-instalar-e-iniciar)
4. [Primera sesión](#4-primera-sesión)
5. [Ventana principal y bandeja](#5-ventana-principal-y-bandeja)
6. [Ajustes](#6-ajustes)
7. [Autocompletado de un solo uso](#7-autocompletado-de-un-solo-uso)
8. [Modelo y límites de privacidad](#8-modelo-y-límites-de-privacidad)
9. [Solución de problemas](#9-solución-de-problemas)
10. [Preguntas frecuentes](#10-preguntas-frecuentes)

## 1. Qué hace Forclip

Forclip mantiene una lista temporal y ordenada del texto e imágenes del portapapeles para poder restaurar algo que copiaste antes. Puedes buscar en la lista, definir cuánto dura cada entrada, limitar su cantidad y pausar temporalmente la captura con el modo privacidad.

Con la extensión de GNOME Shell activa, Forclip puede detectar cambios del portapapeles aunque su ventana esté cerrada, mostrar entradas recientes en la bandeja, borrar o restaurar el portapapeles en segundo plano y ofrecer atajos de autocompletado de un solo uso. La extensión viene en el RPM, pero se puede activar por separado en Extensiones de GNOME.

Forclip no es un gestor de contraseñas y no decide si un texto parece secreto. Reconoce una marca MIME de gestor de contraseñas solo cuando la aplicación propietaria del portapapeles la publica.

## 2. Antes de instalar

### Requisitos

- Fedora con GNOME Shell 51 o posterior.
- GTK 4, libadwaita, GdkPixbuf, GLib, AT-SPI, cargadores glycin y bubblewrap. El RPM declara las dependencias de ejecución.
- La extensión de GNOME AppIndicator/KStatusNotifierItem para el icono de bandeja.
- Podman para compilar un RPM desde el código fuente. El script usa un contenedor Fedora 45.

### Dos modos de funcionamiento

| Modo | Funciones disponibles | Diferencias |
| --- | --- | --- |
| Aplicación nativa y extensión activa | Captura en segundo plano, bandeja, restauración/borrado en segundo plano y atajos de autocompletado. | La extensión de Shell participa en el manejo del portapapeles mediante el bus de sesión. |
| Aplicación nativa sin extensión | Captura con la ventana activa, **Capturar ahora**, historial, restauración cuando la app puede acceder al portapapeles y ajustes. | En Wayland, una app nativa en segundo plano no recibe todos los avisos de cambio. No hay bandeja ni atajos de Shell. |

## 3. Instalar e iniciar

La carpeta de publicación incluye el RPM sin firma para Fedora 45 en `dist/`. Verifícalo e instálalo:

```bash
cd dist
sha256sum -c SHA256SUMS
sudo dnf install ./forclip-1.1.0-1.fc45.x86_64.rpm
```

Para compilar el RPM desde la raíz del proyecto:

```bash
./native/scripts/build-rpm.sh
```

Abre **Forclip** desde el menú de aplicaciones. Si no aparece la bandeja o no hay captura en segundo plano, activa **Forclip — Privacidad del portapapeles** y **AppIndicator and KStatusNotifierItem Support** en Extensiones de GNOME. Cierra sesión y vuelve a entrar después de instalar/actualizar una extensión si Shell todavía carga el código anterior.

Consulta [`native/README.md`](native/README.md) para requisitos de compilación manual y detalles RPM. El script descarga paquetes dentro de Podman y no firma el RPM. Una suma de verificación no demuestra quién publicó el paquete si tanto este como la suma provienen de la misma fuente no confiable.

## 4. Primera sesión

1. Abre Forclip desde el menú de aplicaciones.
2. Copia texto breve y no sensible desde otra aplicación. Con la extensión activa, debe aparecer en el historial mientras Forclip queda en la bandeja. Sin la extensión, trae la ventana al frente o pulsa **Capturar ahora**.
3. Pulsa **Restaurar** en una entrada para colocarla otra vez en el portapapeles del sistema y pegarla en una aplicación compatible.
4. Abre **Ajustes** para elegir una retención y una cantidad máxima adecuadas para tu sesión.
5. Si quieres conocer el temporizador, prueba el modo privacidad con texto sintético. Borra el historial existente y detiene la captura hasta que lo desactives.

El historial pertenece a la sesión. Al salir de Forclip se limpian los búferes propios; las entradas no vuelven a aparecer al abrirlo otra vez.

## 5. Ventana principal y bandeja

### Ventana principal

- **Capturar ahora** lee el portapapeles en ese momento. Se desactiva durante el modo privacidad.
- Las entradas aparecen de la más nueva a la más antigua, con vista previa de texto o miniatura, tipo, tamaño y antigüedad.
- **Restaurar** establece la entrada como contenido actual del portapapeles. Otras aplicaciones pueden leerla mientras esté disponible.
- **Quitar** elimina una entrada y limpia el búfer que Forclip conserva para ella.
- **Borrar historial** elimina todas las entradas y pide al propietario del portapapeles reemplazar el contenido actual por contenido vacío.
- El control de privacidad limpia el historial y pausa la captura. El área de estado indica cuándo está activo.
- Al cerrar la ventana, queda oculta si la integración de bandeja está activa. Usa **Salir** en la bandeja para cerrar Forclip.

### Menú de bandeja

El menú muestra modo privacidad, hasta ocho entradas recientes, **Borrar historial**, **Ajustes** y **Salir**. Las imágenes aparecen como miniaturas. La implementación acepta llamadas D-BusMenu del anfitrión GNOME Shell actual y rechaza las de otros procesos de la sesión.

## 6. Ajustes

| Ajuste | Rango / valor inicial | Función |
| --- | --- | --- |
| Retención | 1–1440 minutos o 1–86400 segundos; 5 minutos por defecto | Define cuándo vence cada entrada. Al cambiar el valor, se eliminan las entradas que ya superan el plazo. |
| Máximo de entradas | 1–500; 50 por defecto | Limita la cantidad. También existe un límite lógico total de 64 MiB. |
| Modo privacidad | Desactivado por defecto | Borra el historial, pausa la captura y vacía el portapapeles actual al vencer el plazo. |
| Plazo de privacidad | 1–60 segundos; 5 segundos por defecto | Tiempo que puede permanecer cada copia mientras privacidad está activa. Si cambia, la caducidad se recalcula desde la hora original de copia. |
| Borrar al bloquear o cerrar sesión | Activado por defecto | Limpia historial/portapapeles cuando la app recibe la señal compatible de bloqueo de sesión o cierre de GNOME. |
| Abrir Forclip al iniciar sesión | Desactivado salvo que se active | Crea o quita una entrada XDG de inicio automático por usuario. |
| Plazo de autocompletado | 1–60 segundos; 5 segundos por defecto | Tiempo de vida del búfer de autocompletado, independiente del modo privacidad. |

Forclip guarda estos ajustes por usuario en `~/.config/forclip/settings.ini` (modo 0600) y los restaura al reiniciar la app o encender el equipo. El contenido del historial del portapapeles nunca se escribe en disco; solo se persisten las preferencias.

## 7. Autocompletado de un solo uso

Con Forclip en ejecución y la extensión de GNOME Shell activa:

1. Enfoca un campo de texto y selecciona texto.
2. Pulsa **Ctrl+Alt+C**. La extensión pide a Forclip leer la selección accesible en un búfer protegido de un solo uso.
3. Enfoca otro campo editable y pulsa **Ctrl+Alt+V** para insertar el texto.

El búfer admite hasta 64 KiB y vence según el plazo de autocompletado. Una copia nueva reemplaza la anterior. También se elimina al usarla, al vencer, al bloquear/cerrar la sesión o cuando Forclip termina. Puede funcionar durante el modo privacidad porque usa su propio temporizador. Si no hay una aplicación enfocada elegible (por ejemplo, la vista general de GNOME), el atajo informa del problema y conserva la copia hasta que venza.

La lectura e inserción dependen de que las aplicaciones expongan selección y texto editable mediante AT-SPI. Algunas no exponen esos controles o pueden publicar el texto seleccionado en la selección primaria. Los atajos pueden coincidir con otros de GNOME.

## 8. Modelo y límites de privacidad

Forclip mantiene el historial y el autocompletado propios en búferes anónimos de memoria mapeada e intenta bloquearlos en RAM. Solicita restricciones para volcados del proceso y limpia sus búferes antes de liberarlos. Limita el texto a 1 MiB, imágenes a 4 MiB, cada lado de una imagen a 32.768 píxeles y el total a 16 megapíxeles; el historial lógico se limita a 64 MiB. El cupo de memoria bloqueada del kernel puede ser menor; si un búfer no puede bloquearse, se puede rechazar la captura o quitar entradas anteriores.

Estos controles cubren los búferes que Forclip posee. No garantizan el borrado forense de copias de GTK, el compositor, memoria de otras aplicaciones, cachés del portapapeles, swap fuera de los búferes bloqueados ni datos copiados por aplicaciones de origen/destino. Al restaurar una entrada, el portapapeles debe poder leerse desde otras aplicaciones para que pegar funcione. La aplicación emisora debe publicar `x-kde-passwordManagerHint` para que Forclip lo respete.

La revisión enfocada y el alcance de los escaneos actuales están en [`SECURITY.es.md`](SECURITY.es.md). No se encontró código de red/telemetría del proyecto en el código revisado; las bibliotecas y componentes GNOME siguen dentro de la base de confianza de ejecución.

## 9. Solución de problemas

### No aparece historial en vivo al cerrar la ventana

Activa **Forclip — Privacidad del portapapeles** en Extensiones de GNOME y, si hace falta, reinicia la sesión de GNOME. Wayland no entrega avisos de cambios en segundo plano a una aplicación nativa inactiva sin la extensión.

### Falta el icono de bandeja

Activa AppIndicator/KStatusNotifierItem en GNOME. Comprueba que Forclip siga en ejecución y que la extensión de Shell se haya cargado.

### Se rechaza una copia o desaparece

Puede superar los límites por entrada o de memoria bloqueada, usar una imagen no compatible o haber vencido por retención. Revisa el mensaje de estado y prueba con un dato sintético más pequeño.

### El autocompletado no lee ni inserta

Confirma que la extensión esté activa, que la app de destino exponga texto editable accesible, que el texto no supere 64 KiB y que GNOME no tenga el atajo asignado a otra acción. La copia puede haber vencido o ya haberse consumido.

### Los ajustes no se restauran al reiniciar

Comprueba que tu usuario pueda escribir en `~/.config/forclip/settings.ini` y que `XDG_CONFIG_HOME` apunte al directorio esperado. El archivo guarda solo preferencias, nunca el contenido del portapapeles.

### DNF rechaza la instalación

Si hay una versión más nueva instalada, DNF puede considerar el RPM como una degradación. Quita primero el paquete nuevo o usa la opción explícita de downgrade después de revisar la versión.

## 10. Preguntas frecuentes

**¿Forclip guarda el historial en disco?** No. La app nativa conserva el historial en memoria de sesión. Solo se persisten las preferencias del usuario (ajustes y si Forclip abre al iniciar sesión) en el directorio XDG de configuración.

**¿El modo privacidad impide que todas las aplicaciones lean el portapapeles?** No. Pausa la captura de Forclip y vacía el portapapeles actual tras el plazo elegido. Otra aplicación puede leer los datos antes del borrado y componentes del escritorio pueden mantener copias.

**¿El modo privacidad desactiva el autocompletado?** No. El autocompletado usa un búfer y plazo separados. Por ello, una selección capturada con Ctrl+Alt+C permanece hasta usarla o hasta su propio vencimiento, aunque privacidad esté activa.

**¿Forclip detecta contraseñas automáticamente?** No. Respeta una marca MIME de gestor de contraseñas que publique la app de origen; no busca patrones de contraseña en el texto.

**¿Para qué necesito la extensión de Shell?** Da avisos de cambios en segundo plano y atajos/integración GNOME que una app nativa de Wayland no obtiene de forma confiable cuando está inactiva.

**¿Dónde pido ayuda?** Usa [GitHub Issues](https://github.com/abismalmx/Forclip/issues) para soporte general. Nunca adjuntes el portapapeles ni credenciales. Para problemas de seguridad, usa el canal privado indicado en `SECURITY.es.md`.
