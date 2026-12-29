<div align="center">

<img src="native/data/icons/256x256/apps/io.github.abismalmx.Forclip.png" alt="Logotipo de Forclip" width="160" />

<h1>Forclip — Historial del portapapeles para GNOME</h1>

[![Versión](https://img.shields.io/badge/Versi%C3%B3n-1.1.0-7353ba)](dist/forclip-1.1.0-1.fc45.x86_64.rpm)
[![Fedora](https://img.shields.io/badge/Fedora-45-51a2da?logo=fedora&logoColor=white)](native/packaging/forclip.spec)
[![GNOME Shell](https://img.shields.io/badge/GNOME%20Shell-51%2B-4a86cf?logo=gnome&logoColor=white)](native/shell/forclip@abismalmx.github/metadata.json)
[![Licencia](https://img.shields.io/badge/Licencia-PolyForm%20Noncommercial%201.0.0-2b6cb0)](LICENSE)
[![Revisión de seguridad](https://img.shields.io/badge/Seguridad-Revisi%C3%B3n%20enfocada-7656a8?logo=shieldsdotio&logoColor=white)](SECURITY.es.md)

**Historial del portapapeles con controles de privacidad para GNOME.**  
*Conserva temporalmente texto e imágenes de la sesión y restaura lo que necesites.*

**Creado por Anthony Rios Licea (abismalmx).**

<a href="README.md">English</a> | <strong>Español</strong>

<p>
  📖 <strong>Guía de usuario:</strong> <a href="USER_GUIDE.md">English</a> &bull; <a href="USER_GUIDE.es.md">Español</a>
  &nbsp;&bull;&nbsp;
  💻 <strong>Guía de desarrollo:</strong> <a href="DEVELOPER_GUIDE.md">English</a> &bull; <a href="DEVELOPER_GUIDE.es.md">Español</a>
  <br />
  🛡️ <strong>Seguridad:</strong> <a href="SECURITY.md">English</a> &bull; <a href="SECURITY.es.md">Español</a>
</p>

</div>

---

## Qué hace Forclip

Forclip mantiene un historial temporal del portapapeles durante la sesión para encontrar y restaurar una copia anterior. Puede conservar texto e imágenes, aplicar límites de antigüedad y cantidad, y pausar la captura con el modo privacidad. El historial no se recupera después de cerrar Forclip.

La aplicación nativa GTK 4/libadwaita funciona con su ventana activa. La extensión de GNOME Shell incluida en el paquete agrega captura en segundo plano en Wayland, integración de bandeja, restauración/borrado en segundo plano y autocompletado de texto de un solo uso mediante AT-SPI. Si no se activó automáticamente, activa **Forclip — Privacidad del portapapeles** en Extensiones de GNOME.

## Funciones

- Buscar y restaurar entradas recientes con vista previa de texto o miniaturas.
- Configurar retención del historial y cantidad máxima de entradas.
- Pausar la captura y vaciar las copias del portapapeles tras un plazo configurable.
- Borrar el historial al recibir señales compatibles de bloqueo de pantalla o fin de sesión GNOME.
- Usar **Ctrl+Alt+C** y **Ctrl+Alt+V** para copiar/insertar texto accesible de un solo uso si la extensión está activa.
- Mantener Forclip en la bandeja al cerrar la ventana.

## Requisitos

- Fedora con GNOME Shell 51 o posterior.
- Bibliotecas y servicios de ejecución declarados en [`native/packaging/forclip.spec`](native/packaging/forclip.spec), entre ellos GTK 4, libadwaita, cargadores glycin, bubblewrap y AT-SPI.
- Soporte GNOME AppIndicator/KStatusNotifierItem para la bandeja.
- Podman para usar el script de compilación incluido.

Sin la extensión de Shell, Wayland no avisa de todos los cambios del portapapeles a una aplicación nativa en segundo plano. En ese caso se captura mientras Forclip está activa o cuando pulsas **Capturar ahora**.

## Compilar e instalar

La carpeta de publicación incluye el RPM sin firma para Fedora 45 en `dist/`. Verifica su suma e instálalo:

```bash
cd dist
sha256sum -c SHA256SUMS
sudo dnf install ./forclip-1.1.0-1.fc45.x86_64.rpm
```

Para compilar el RPM desde el código fuente, ejecuta desde la raíz en Fedora con Podman:

```bash
./native/scripts/build-rpm.sh
```

El comando de compilación crea el RPM en un contenedor Fedora 45 y ejecuta las pruebas nativas `test-core`. El paquete no está firmado; el script descarga dependencias desde repositorios Fedora. Consulta [`native/README.md`](native/README.md) para requisitos manuales y detalles del paquete.

## Cómo funciona la privacidad del portapapeles

Forclip conserva el historial y el autocompletado propios en memoria, limita entradas, solicita memoria bloqueada para búferes sensibles y limpia los búferes que controla al quitarlos. El modo privacidad pausa la captura y vacía los datos actuales del portapapeles tras el plazo configurado. Para pegar, una entrada restaurada debe estar disponible a otras aplicaciones.

Forclip no controla copias retenidas por GTK, GNOME Shell, el compositor, aplicaciones de origen/destino o el sistema operativo. Respeta la marca MIME de gestor de contraseñas cuando la app emisora la expone; no analiza el texto para adivinar si es una contraseña. Consulta [`SECURITY.es.md`](SECURITY.es.md) para el modelo, la evidencia de auditoría, el alcance de escaneo y los límites conocidos.

## Desarrollo

La aplicación activa en C está en [`native/src/`](native/src/); la extensión activa de Shell está en [`native/shell/forclip@abismalmx.github/`](native/shell/forclip@abismalmx.github/). La compilación y las reglas RPM están en `native/scripts/` y `native/packaging/`. [`native/tests/test-core.c`](native/tests/test-core.c) se ejecuta durante la compilación RPM. Los archivos JavaScript de la raíz y `tests/` pertenecen a la extensión retirada y no forman parte del RPM activo.

El repositorio de GitHub incluye un workflow CodeQL para C/C++ y JavaScript y una configuración Renovate adaptada de MySecret. Ambos trabajos CodeQL terminaron correctamente; el repositorio no muestra alertas de análisis de código. Las alertas de Dependabot y el análisis de secretos están habilitados y no muestran alertas actuales. La configuración Renovate está lista, pero todavía no ha abierto una PR de incorporación o actualización para Forclip; la instalación existente de Renovate debe incluir este repositorio. Renovate puede actualizar las GitHub Actions fijadas, pero no hay manifests ni lockfiles y no actualiza los requisitos Fedora de la especificación RPM. La auditoría manual existente se enfoca en flujos del portapapeles y D-Bus; no es una auditoría general de GNOME.

## Ayuda

Usa [GitHub Issues](https://github.com/abismalmx/Forclip/issues) para soporte general. Indica versiones de Fedora/GNOME y pasos seguros para reproducir. Nunca adjuntes el portapapeles, contraseñas, tokens ni datos privados. Para problemas de seguridad, sigue el canal privado de [`SECURITY.es.md`](SECURITY.es.md).

## Licencia y atribución

El código, la documentación y el arte original de Forclip en la versión actual se distribuyen bajo [PolyForm Noncommercial 1.0.0](LICENSE). El uso comercial requiere permiso explícito y por escrito de Anthony Rios Licea (abismalmx); solicítalo en [abismalmx.splurge748@8shield.net](mailto:abismalmx.splurge748@8shield.net). Enviar la solicitud no concede permiso. Las copias anteriores publicadas bajo GPL-2.0-or-later conservan los derechos otorgados por esa licencia. Esto incluye el RPM 1.1.0 que está en `dist/`, distribuido bajo GPL-2.0-or-later. Este cambio aplica a la versión actual del código fuente y a las versiones futuras que se distribuyan bajo estos términos. PolyForm Noncommercial permite usos no comerciales, pero es una licencia de código fuente disponible, no una licencia Open Source aprobada por OSI. Consulta [`COMMERCIAL-LICENSING.es.md`](COMMERCIAL-LICENSING.es.md).
