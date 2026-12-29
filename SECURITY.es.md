# Forclip — Arquitectura de seguridad y política de reportes

[English](SECURITY.md) · [Guía de usuario](USER_GUIDE.es.md) · [Guía de desarrollo](DEVELOPER_GUIDE.es.md)

Este documento describe el comportamiento de seguridad encontrado en el código Forclip 1.1.0, el alcance de la auditoría enfocada disponible y los límites conocidos. No afirma que la app, GNOME o todas las dependencias hayan recibido una auditoría de seguridad completa.

## Contenido

1. [Objetivos y supuestos de amenaza](#1-objetivos-y-supuestos-de-amenaza)
2. [Flujo y almacenamiento de datos](#2-flujo-y-almacenamiento-de-datos)
3. [Protecciones implementadas](#3-protecciones-implementadas)
4. [Evidencia de auditoría](#4-evidencia-de-auditoría)
5. [Límites y riesgos residuales](#5-límites-y-riesgos-residuales)
6. [Alcance de auditoría para publicación](#6-alcance-de-auditoría-para-publicación)
7. [Reportar una vulnerabilidad](#7-reportar-una-vulnerabilidad)
8. [Proceso de respuesta](#8-proceso-de-respuesta)

## 1. Objetivos y supuestos de amenaza

Forclip intenta reducir la exposición accidental del historial del portapapeles y del texto de autocompletado de un solo uso durante la sesión de escritorio. Limita entradas, protege los búferes propios, los limpia en eventos pertinentes del ciclo de vida y restringe determinadas acciones D-Bus al anfitrión GNOME Shell.

El diseño supone una sesión local de escritorio confiable y el modelo usual de procesos GNOME/Wayland/X11. No protege frente a kernel comprometido, root o proceso del mismo usuario con derechos de depuración/accesibilidad suficientes, GNOME Shell o compositor malicioso, aplicación de origen/destino comprometida ni datos que otro proceso ya haya copiado. Forclip no es una bóveda criptográfica: no cifra el portapapeles en reposo porque no lo persiste deliberadamente.

## 2. Flujo y almacenamiento de datos

### Historial del portapapeles

Una aplicación ofrece contenido MIME mediante GDK o GNOME Shell. Con la extensión activa, Shell puede leer contenido compatible cuando Forclip está en segundo plano y enviarlo por el bus de sesión. La app nativa valida el remitente, MIME, tamaño de texto/imagen, codificación y dimensiones antes de agregarlo al historial. La app crea vistas previas GTK y puede enviar entradas recientes al anfitrión de bandeja.

El historial vive en memoria de sesión. La aplicación nativa no escribe deliberadamente historial, miniaturas ni registros del portapapeles en disco. La única preferencia persistente encontrada es la entrada XDG de inicio automático por usuario cuando se activa esa función.

### Autocompletado de un solo uso

La extensión observa el atajo y solicita lectura de selección o inserción AT-SPI mediante el bus de sesión. La app mantiene una sola selección limitada en memoria durante el plazo configurado. Es independiente del historial y sigue disponible durante el modo privacidad hasta que se usa o vence.

### Red y componentes externos

No se encontró implementación de red ni telemetría del proyecto en el código revisado de la app nativa y la extensión. La ejecución depende de servicios y bibliotecas del sistema, entre ellos GNOME Shell, GTK, GDK, GLib/GIO, AT-SPI, GdkPixbuf/glycin y bubblewrap. El script RPM descarga paquetes desde repositorios Fedora configurados durante la compilación.

## 3. Protecciones implementadas

| Área | Implementación observada | Límite práctico |
| --- | --- | --- |
| Búferes propios | Regiones anónimas `mmap`; `mlock()` debe funcionar; solicita `MADV_DONTDUMP` y, si existe, `MADV_WIPEONFORK`; sobrescritura volátil antes de desbloquear/desmontar. | Solo búferes bajo control de Forclip. GTK, GDK, compositor y otras apps pueden hacer copias. La cuota de memoria bloqueada puede impedir capturar. |
| Inicio del proceso | Solicita `RLIMIT_CORE=0`, `PR_SET_DUMPABLE=0`, `PR_SET_NO_NEW_PRIVS` y `umask(077)`. | Algunas llamadas son de mejor esfuerzo; la app no puede garantizar que el kernel aceptó cada ajuste. |
| Límites de entrada | Texto 1 MiB; imagen 4 MiB; 16 megapíxeles y 32.768 píxeles por lado; historial lógico 64 MiB; cantidad 1–500. | Reduce exposición a recursos, pero no prueba que todos los analizadores de bibliotecas estén libres de defectos. |
| Validación de texto/imagen | UTF-8 estricto, rechaza NUL; dimensiones PNG/JPEG validadas antes de decodificar; ruta de miniatura limitada con GdkPixbuf/glycin. | Depende de MIME compatibles y del comportamiento del decodificador. Otros formatos pueden rechazarse. |
| Marca de gestor de contraseñas | Respeta `x-kde-passwordManagerHint` cuando la app emisora la expone. | El emisor debe publicar la marca; no se analiza el texto con heurísticas. |
| Bandeja D-Bus | Métodos de menú y StatusNotifierItem requieren al dueño actual de `org.gnome.Shell`. | GNOME Shell y el anfitrión de bandeja permanecen dentro de la base de confianza. |
| Ingesta D-Bus | El remitente debe poseer el nombre privado de Forclip y `org.gnome.Shell`. | Es autorización de la sesión local, no protección frente a un Shell comprometido. |
| Solicitudes de autocompletado | Comprueba identidad y fecha de solicitud; búfer de un solo uso acotado con caducidad. | AT-SPI expone datos según el escritorio y las apps, que pueden crear copias externas. |
| Aislamiento de imágenes | Usa la ruta de cargador glycin y bubblewrap como dependencia declarada. | El confinamiento depende de paquetes/configuración de la plataforma instalada. |

La app no usa primitivas criptográficas para el contenido del portapapeles: emplea controles de memoria/proceso, no cifrado. `mlock()` protege la región propia del intercambio ordinario mientras siga bloqueada; no cifra la RAM ni otras copias.

## 4. Evidencia de auditoría

El informe detallado está en [`auditor-security/REPORTE_AUDITORIA_SEGURIDAD.md`](auditor-security/REPORTE_AUDITORIA_SEGURIDAD.md). Cubre una amenaza local específica: robo del portapapeles y abuso de flujos de privacidad/autocompletado mediante D-Bus y la bandeja.

| Evidencia | Resultado informado | Límite del alcance |
| --- | --- | --- |
| Autorización D-Bus de bandeja | Se corrigió un problema previo de acciones/menú sin autorización; se rechazaron llamadas de un cliente local falso y se aceptó un Shell simulado. | Métodos D-Bus específicos y datos sintéticos. |
| Identidad de extensión | Se corrigió una suplantación previa exigiendo propiedad de ambos nombres de bus pertinentes. | Prueba aislada del bus; no es revisión general de GNOME Shell. |
| Privacidad/autocompletado | Autocompletado sigue disponible durante privacidad y tiene plazo propio; se informó una prueba con el plazo inicial. | Cambios interactivos del plazo se revisaron en código, pero no se probaron específicamente de extremo a extremo. |
| Pruebas nativas | El informe registra 4.180 aserciones aprobadas en `test-core`. | No cubre todas las rutas UI, bibliotecas, D-Bus, Shell o sistema operativo. |
| Validación de extensión | Se revisó sintaxis JavaScript; se simularon flujos D-Bus seleccionados. | No se ejecutó la extensión dentro de un laboratorio GNOME Shell real. |
| Aislamiento de pruebas | Datos canario sintéticos en contenedor temporal Fedora 45/Podman sin red, fuente montada en solo lectura y restricciones de contenedor. | La evidencia aplica a esas ejecuciones e entradas informadas. |

El informe aclara que no es una auditoría general de toda la app ni GNOME/AT-SPI. Que un hallazgo figure como corregido refleja el resultado observado allí; no demuestra que no existan otros problemas.

## 5. Límites y riesgos residuales

- Toda aplicación que pueda leer el portapapeles puede obtener el contenido antes de que el modo privacidad lo vacíe. Para pegar, las entradas restauradas deben estar disponibles a las aplicaciones.
- GTK, GDK, GNOME Shell, el compositor, servicios de accesibilidad, apps de origen/destino y el sistema pueden retener copias temporales que Forclip no puede borrar.
- AT-SPI puede exponer selección o texto editable según las interfaces de accesibilidad de las apps. El informe no auditó a fondo la exposición AT-SPI de la ventana oculta de Forclip.
- La protección del gestor de contraseñas depende de que la app emisora publique la marca MIME. X11/GDK puede filtrarla; el informe observó en ese caso una ruta de “formato no compatible”.
- La memoria bloqueada está limitada por políticas del sistema operativo. La reserva puede fallar o la app puede quitar entradas anteriores para liberar espacio.
- El informe enfocado no documenta validación de la extensión dentro de un GNOME Shell real de laboratorio.
- La app inspeccionada apunta a GNOME Shell 51 o posterior; esta evidencia no establece comportamiento en otros shells o versiones.

## 6. Alcance de auditoría para publicación

El repositorio público es [abismalmx/Forclip](https://github.com/abismalmx/Forclip). Esta sección registra las verificaciones del historial publicado y los ajustes de GitHub realizadas el 2026-12-28 (America/Mexico_City):

- Gitleaks 8.30.1 analizó el historial Git publicable (un commit) y no reportó filtraciones.
- TruffleHog 3.101.0 analizó el historial Git publicable (un commit) y reportó cero secretos verificados y cero no verificados.
- El análisis de secretos de GitHub y la protección contra su publicación están habilitados. Al revisar, el repositorio tenía cero alertas de secretos.
- Las alertas de Dependabot y los reportes privados de vulnerabilidades están habilitados. Al revisar, había cero alertas de Dependabot. Esto no garantiza que GitHub represente todos los paquetes del sistema en su grafo de dependencias.
- El workflow CodeQL terminó correctamente para C/C++ y JavaScript/TypeScript. Al revisar, el repositorio tenía cero alertas de análisis de código: [ejecución del workflow](https://github.com/abismalmx/Forclip/actions/runs/52428911112).
- La configuración Renovate está presente y adaptada de MySecret. Al revisar, Forclip todavía no tenía una PR de incorporación o actualización de Renovate, por lo que aún no se confirma que las actualizaciones automáticas estén activas. La instalación existente de la GitHub App Renovate debe incluir este repositorio. Renovate puede actualizar GitHub Actions fijadas; no hay manifests ni lockfiles, y los requisitos del sistema Fedora de la especificación RPM quedan fuera de esta configuración.
- OSV-Scanner 2.8.1 no encontró fuentes de paquetes reconocidas en el árbol publicable. No había manifest ni lockfile de la aplicación para evaluar un grafo de dependencias de OSV.

Estos resultados describen las herramientas y el estado del repositorio en el momento de la revisión. Cero alertas o hallazgos no demuestra que no existan vulnerabilidades y no cubre dependencias que no estén representadas en manifests o workflows compatibles.

## 7. Reportar una vulnerabilidad

Cuando Forclip esté alojado en GitHub y tenga habilitados los reportes privados, usa **Report a vulnerability** del repositorio. Hasta entonces, envía un reporte privado por un canal del mantenedor que ya conozcas. No publiques primero detalles de explotación ni adjuntes contenido real del portapapeles.

Incluye:

- Versión de Forclip y versiones de Fedora/GNOME.
- Componente afectado e impacto probable.
- Pasos seguros de reproducción con datos sintéticos de portapapeles.
- Si se reproduce con la extensión de GNOME Shell activa.

Nunca envíes contraseñas, tokens, archivos privados ni contenido real del portapapeles. Si dudas si un dato es sensible, omítelo.

## 8. Proceso de respuesta

El mantenedor debería confirmar en privado el reporte, reproducirlo con datos sintéticos, identificar versiones/alcance afectados y preparar una corrección con cobertura de regresión. Quien reporta y el mantenedor deberían coordinar el momento de divulgación. Cuando exista una corrección o mitigación, publicar un aviso con versiones afectadas, impacto e instrucciones de actualización. Mantén detalles de explotación y datos de usuarios fuera de issues públicos hasta coordinar la divulgación.
