%global debug_package %{nil}
%global common_cflags -std=gnu11 -O2 -g -Wall -Wextra -Wformat=2 -Werror=format-security -D_FORTIFY_SOURCE=3 -fstack-protector-strong -fstack-clash-protection -fcf-protection=full -fPIE
%global common_ldflags -pie -Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack -Wl,--as-needed

Name:           forclip
Version:        1.1.2
Release:        1%{?dist}
Summary:        Historial temporal de portapapeles con memoria segura
License:        PolyForm-Noncommercial-1.0.0
Packager:       Anthony Rios Licea (abismalmx) <abismalmx.splurge748@8shield.net>
URL:            https://github.com/abismalmx/Forclip
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc
BuildRequires:  pkgconf-pkg-config
BuildRequires:  gtk4-devel
BuildRequires:  libadwaita-devel
BuildRequires:  gdk-pixbuf2-devel
BuildRequires:  glib2-devel
BuildRequires:  at-spi2-core-devel

Requires:       gtk4%{?_isa}
Requires:       libadwaita%{?_isa}
Requires:       gdk-pixbuf2%{?_isa}
Requires:       glib2%{?_isa}
Requires:       at-spi2-core%{?_isa}
Requires:       glycin-loaders
Requires:       bubblewrap
Requires:       gnome-shell >= 51
Requires:       gnome-shell-extension-appindicator

%description
Forclip es una aplicación nativa GTK 4 con libadwaita que mantiene un historial
temporal en memoria de texto e imágenes del portapapeles. Incluye ajustes de
retención y cantidad, ventana de preferencias, icono en la barra superior con
menú de bandeja, inicio automático configurable y borrado al bloquear la sesión.
Incluye una extensión de GNOME Shell para la captura, el borrado y la restauración
del portapapeles en segundo plano en GNOME Wayland, las miniaturas de imágenes en
el menú de bandeja y los atajos de autocompletado de un solo uso. Sus búferes se
bloquean con mlock, se excluyen de volcados y se sobrescriben con ceros al
liberarse. No usa red, telemetría ni almacenamiento persistente del contenido.

%prep
%autosetup -n forclip-%{version}

%build
%{__cc} %{common_cflags} -Inative/src -o forclip \
  native/src/main.c native/src/secure.c native/src/util.c native/src/history.c \
  native/src/settings.c native/src/tray.c native/src/autocomplete.c \
  $(pkg-config --cflags --libs gtk4 libadwaita-1 gdk-pixbuf-2.0 glib-2.0 gio-unix-2.0 atspi-2) \
  %{common_ldflags}
%{__cc} %{common_cflags} -Inative/src -o test-core \
  native/tests/test-core.c native/src/secure.c native/src/util.c \
  native/src/history.c native/src/settings.c \
  $(pkg-config --cflags --libs glib-2.0) %{common_ldflags}

%install
install -d %{buildroot}%{_bindir}
install -m 0755 forclip %{buildroot}%{_bindir}/forclip
install -d %{buildroot}%{_datadir}/applications
install -m 0644 native/data/io.github.abismalmx.Forclip.desktop \
  %{buildroot}%{_datadir}/applications/
install -d %{buildroot}%{_datadir}/gnome-shell/extensions/forclip@abismalmx.github
install -m 0644 native/shell/forclip@abismalmx.github/{extension.js,metadata.json} \
  %{buildroot}%{_datadir}/gnome-shell/extensions/forclip@abismalmx.github/
install -d %{buildroot}%{_datadir}/metainfo
install -m 0644 native/data/io.github.abismalmx.Forclip.metainfo.xml \
  %{buildroot}%{_datadir}/metainfo/
for size in 16 32 48 64 128 256; do
  install -d %{buildroot}%{_datadir}/icons/hicolor/${size}x${size}/apps
  install -m 0644 \
    native/data/icons/${size}x${size}/apps/io.github.abismalmx.Forclip.png \
    %{buildroot}%{_datadir}/icons/hicolor/${size}x${size}/apps/
done
install -d %{buildroot}%{_datadir}/icons/hicolor/scalable/apps
install -m 0644 \
  native/data/icons/scalable/apps/io.github.abismalmx.Forclip-symbolic.svg \
  %{buildroot}%{_datadir}/icons/hicolor/scalable/apps/
install -d %{buildroot}%{_datadir}/doc/forclip
install -m 0644 native/README.md %{buildroot}%{_datadir}/doc/forclip/README.md
install -d %{buildroot}%{_datadir}/licenses/forclip
install -m 0644 LICENSE %{buildroot}%{_datadir}/licenses/forclip/LICENSE
install -m 0644 COMMERCIAL-LICENSING.md %{buildroot}%{_datadir}/licenses/forclip/COMMERCIAL-LICENSING.md
install -m 0644 COMMERCIAL-LICENSING.es.md %{buildroot}%{_datadir}/licenses/forclip/COMMERCIAL-LICENSING.es.md

%check
./test-core

%files
%{_bindir}/forclip
%{_datadir}/applications/io.github.abismalmx.Forclip.desktop
%{_datadir}/gnome-shell/extensions/forclip@abismalmx.github/
%{_datadir}/metainfo/io.github.abismalmx.Forclip.metainfo.xml
%{_datadir}/icons/hicolor/16x16/apps/io.github.abismalmx.Forclip.png
%{_datadir}/icons/hicolor/32x32/apps/io.github.abismalmx.Forclip.png
%{_datadir}/icons/hicolor/48x48/apps/io.github.abismalmx.Forclip.png
%{_datadir}/icons/hicolor/64x64/apps/io.github.abismalmx.Forclip.png
%{_datadir}/icons/hicolor/128x128/apps/io.github.abismalmx.Forclip.png
%{_datadir}/icons/hicolor/256x256/apps/io.github.abismalmx.Forclip.png
%{_datadir}/icons/hicolor/scalable/apps/io.github.abismalmx.Forclip-symbolic.svg
%doc %{_datadir}/doc/forclip/README.md
%license %{_datadir}/licenses/forclip/LICENSE
%license %{_datadir}/licenses/forclip/COMMERCIAL-LICENSING.md
%license %{_datadir}/licenses/forclip/COMMERCIAL-LICENSING.es.md

%changelog
* Tue Dec 29 2026 Anthony Rios Licea <abismalmx.splurge748@8shield.net> - 1.1.2-1
- Publica la versión 1.1.2 con la atribución visible simplificada a abismalmx.

* Tue Dec 29 2026 Anthony Rios Licea <abismalmx.splurge748@8shield.net> - 1.1.1-1
- Guarda los ajustes del usuario en ~/.config/forclip/settings.ini y los
  restaura al reiniciar o encender el equipo; el historial sigue solo en memoria.
- Simplifica la atribución visible en la interfaz a abismalmx.

* Mon Dec 28 2026 Anthony Rios Licea <abismalmx.splurge748@8shield.net> - 1.1.0-2
- Cambia la licencia de las versiones futuras a PolyForm Noncommercial 1.0.0.
- Añade atribución visible de autor y los avisos de licenciamiento comercial.

* Mon Dec 28 2026 abismalmx - 1.1.0-1
- Endurece la seguridad de la bandeja D-Bus: el menú y sus acciones solo
  aceptan llamadas del proceso de GNOME Shell.
- Verifica que el contenido del portapapeles enviado a Forclip provenga de
  la extensión en GNOME Shell y del propietario del nombre D-Bus de Forclip.
- El autocompletado sigue disponible con el modo privacidad activo y caduca
  según el plazo configurado en Ajustes → Autocompletado.
* Mon Dec 28 2026 abismalmx - 1.0.9-1
- Cambia el UUID de la extensión de GNOME Shell a forclip@abismalmx.github
  para que la extensión se instale y se active con ese identificador.
* Mon Dec 28 2026 abismalmx - 1.0.8-1
- Corrige la captura en tiempo real del portapapeles en la extensión de GNOME
  Shell (el tipo GVariant inválido silenciaba el envío a Forclip).
- Autocompletado: ignora ventanas del propio GNOME Shell y la vista general,
  conserva la copia si Ctrl+Alt+V se pulsa sin ventana enfocada y muestra
  mensajes claros cuando no hay aplicación o selección accesible.
- Amplía la búsqueda AT-SPI a 48 niveles, 1024 nodos y 600 ms.
* Mon Dec 28 2026 abismalmx - 1.0.7-1
- Captura en tiempo real del historial en segundo plano mediante la extensión de
  GNOME Shell, sin abrir la ventana principal.
- Borrar historial desde la bandeja vacía también el portapapeles real en Wayland.
- Restaurar entradas en segundo plano mediante la extensión de GNOME Shell.
- Miniaturas PNG de las imágenes en el menú de la bandeja.
- Activación automática de la extensión de GNOME Shell al iniciar Forclip, que
  corrige el modo privacidad y los atajos Ctrl+Alt+C y Ctrl+Alt+V.
* Fri Dec 25 2026 abismalmx - 1.0.6-1
- Extensión de GNOME Shell para caducidad del portapapeles en modo privacidad.
- Autocompletado de un solo uso con Ctrl+Alt+C y Ctrl+Alt+V mediante AT-SPI.
- Plazos independientes de 1 a 60 segundos e inicio automático por usuario.
* Fri Dec 25 2026 abismalmx - 1.0.5-1
- Dependencia obligatoria de gnome-shell-extension-appindicator para la bandeja.
- Versión renumerada a 1.0.5.
* Fri Dec 25 2026 abismalmx - 2.1.0-3
- Menú de bandeja simplificado: Borrar historial, Ajustes y Salir, sin cita
  ni opciones redundantes; icono de la barra con el logotipo original.
* Fri Dec 25 2026 abismalmx - 2.1.0-2
- Menú de bandeja reordenado: entrada más reciente bajo Modo privacidad,
  acciones debajo del historial y cita «Creado por abismalmx» al final.
- Tema claro/oscuro automático según el esquema de color del sistema.
* Fri Dec 25 2026 abismalmx - 2.1.0-1
- Rediseño visual con libadwaita y logotipo de Forclip.
- Bandeja StatusNotifierItem con icono en la barra superior y menú de control.
- Ventana de ajustes con retención en minutos o segundos, máximo de entradas,
  modo privacidad, borrado al bloquear la sesión y créditos.
- Cita «Creado por abismalmx» en la interfaz y en el menú de bandeja.
* Fri Dec 25 2026 abismalmx - 2.0.0-1
- Paquete RPM inicial de la aplicación nativa GTK 4.
