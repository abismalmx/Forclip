<div align="center">

<img src="native/data/icons/256x256/apps/io.github.abismalmx.Forclip.png" alt="Logotipo de Forclip" width="160" />

<h1>Forclip — Historial del portapapeles para GNOME</h1>

[![Versión](https://img.shields.io/badge/Versi%C3%B3n-1.1.0-7353ba)](dist/forclip-1.1.0-1.fc45.x86_64.rpm)
[![Fedora](https://img.shields.io/badge/Fedora-45-51a2da?logo=fedora&logoColor=white)](native/packaging/forclip.spec)
[![GNOME Shell](https://img.shields.io/badge/GNOME%20Shell-51%2B-4a86cf?logo=gnome&logoColor=white)](native/shell/forclip@abismalmx.github/metadata.json)
[![Licencia](https://img.shields.io/badge/Licencia-PolyForm%20Noncommercial%201.0.0-2b6cb0)](LICENSE)
[![Revisión de seguridad](https://img.shields.io/badge/Seguridad-Revisi%C3%B3n%20enfocada-7656a8?logo=shieldsdotio&logoColor=white)](SECURITY.es.md)

**Busca y restaura copias de texto e imágenes de tu sesión actual de GNOME.**<br />
*Pausa la captura con el modo privacidad y activa la extensión de Shell para captura en segundo plano y autocompletado de un solo uso.*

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

Forclip es un historial del portapapeles de GNOME que dura solo durante la sesión. Conserva texto e imágenes en memoria para buscar copias anteriores, ver una vista previa y restaurar lo que necesites. Puedes elegir cuánto tiempo conservar las entradas y cuántas guardar. Al salir de Forclip se borra su historial; solo se guarda la preferencia opcional de abrir al iniciar sesión.

El proyecto tiene dos partes con funciones distintas:

| Parte | Función |
| --- | --- |
| Aplicación nativa GTK 4/libadwaita | Muestra y busca el historial, previsualiza entradas, restaura o quita copias y ofrece ajustes. Puede capturar mientras su ventana está activa. |
| Extensión de GNOME Shell | Agrega captura en vivo en segundo plano en Wayland, menú de bandeja, restauración/borrado en segundo plano y autocompletado de texto de un solo uso mediante AT-SPI. Viene en el RPM y se puede activar en Extensiones de GNOME. |

En Wayland, una app nativa inactiva no recibe todos los avisos de cambios del portapapeles. Si la extensión está desactivada, trae Forclip al frente o pulsa **Capturar ahora**. Si está activa, la extensión puede mantener el historial al día mientras la app permanece en la bandeja.

## Historial y controles de privacidad

- **Retención del historial:** 5 minutos por defecto; configurable de 1 a 1440 minutos o de 1 a 86.400 segundos.
- **Máximo de entradas:** 50 por defecto, configurable de 1 a 500; también se aplica un límite lógico independiente de 64 MiB.
- **Modo privacidad:** borra el historial actual de Forclip y pausa la captura. Su plazo predeterminado de 5 segundos (de 1 a 60 segundos) controla cuándo se vacía la copia actual del portapapeles del sistema. No impide que otra app la lea antes de que venza el plazo.
- **Borrar al bloquear o cerrar sesión:** activado por defecto cuando Forclip recibe una señal compatible de la sesión GNOME.
- **Autocompletado de texto de un solo uso:** con la extensión activa, **Ctrl+Alt+C** captura texto seleccionado accesible y **Ctrl+Alt+V** lo inserta en otro campo de texto accesible. El búfer independiente admite hasta 64 KiB y vence en 5 segundos por defecto (de 1 a 60 segundos). Sigue disponible durante el modo privacidad hasta que se use o venza.

Forclip no es un gestor de contraseñas y no analiza el texto para adivinar si es sensible. Respeta una marca MIME de gestor de contraseñas solo cuando la publica la aplicación de origen. Consulta la [guía de usuario](USER_GUIDE.es.md) para ver los pasos completos y resolver problemas, y [`SECURITY.es.md`](SECURITY.es.md) para conocer el modelo de privacidad y sus límites.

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
