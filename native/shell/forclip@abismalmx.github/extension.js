// SPDX-FileCopyrightText: 2026 Anthony Rios Licea (abismalmx)
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0

import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import Meta from 'gi://Meta';
import Shell from 'gi://Shell';
import St from 'gi://St';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';

const APP_ID = 'io.github.abismalmx.Forclip';
const BUS_NAME = `${APP_ID}.Privacy`;
const OBJECT_PATH = '/io/github/abismalmx/Forclip/Privacy';
const CLIPBOARD_INGEST_PATH = '/io/github/abismalmx/Forclip/Clipboard';
const CLIPBOARD_INGEST_IFACE = `${APP_ID}.Clipboard`;
const CLIPBOARD = Meta.SelectionType.SELECTION_CLIPBOARD;
const MIN_PRIVACY_SECONDS = 1;
const MAX_PRIVACY_SECONDS = 60;
const MAX_TEXT_BYTES = 1024 * 1024;
const MAX_IMAGE_BYTES = 4 * 1024 * 1024;
const CAPTURE_DELAY_MS = 60;
const INTERFACE = `
<node>
  <interface name="${BUS_NAME}">
    <method name="SetPrivacy">
      <arg name="enabled" type="b" direction="in"/>
      <arg name="seconds" type="u" direction="in"/>
    </method>
    <method name="MarkOwnClipboard"/>
    <method name="ClearClipboard"/>
    <method name="SetClipboard">
      <arg name="mimetype" type="s" direction="in"/>
      <arg name="data" type="ay" direction="in"/>
    </method>
    <signal name="AutocompleteRequested">
      <arg name="paste" type="b"/>
      <arg name="pid" type="u"/>
      <arg name="requested_at" type="x"/>
    </signal>
  </interface>
</node>`;

export default class ForclipPrivacyExtension extends Extension {
    enable() {
        this._selection = global.display.get_selection();
        this._clipboard = St.Clipboard.get_default();
        // Replacing the owner also discards Mutter's saved selection. Unsetting
        // it would let Mutter restore the last copy from its clipboard cache.
        this._empty = Meta.SelectionSourceMemory.new(
            'application/x-forclip-empty', new GLib.Bytes(new Uint8Array(0)));
        this._shellClipboardOwner = null;
        this._ownClipboardPending = false;
        this._ownClipboardUntil = 0;
        this._clipboardGeneration = 0;
        this._captureTimer = 0;
        this._timer = 0;
        this._ownerDisappeared = false;
        this._client = null;
        this._clientWatch = 0;
        this._ownerChanged = this._selection.connect('owner-changed',
            (_selection, type, owner) => {
                if (type !== CLIPBOARD)
                    return;
                this._onClipboardOwnerChanged(owner);
            });

        this._dbus = Gio.DBusExportedObject.wrapJSObject(INTERFACE, this);
        this._dbus.export(Gio.DBus.session, OBJECT_PATH);
        this._busOwner = Gio.bus_own_name_on_connection(
            Gio.DBus.session, BUS_NAME, Gio.BusNameOwnerFlags.NONE, null, null);
        this._shortcuts = new Map();
        this._appOwner = null;
        this._shellPid = this._getShellPid();
        this._acceleratorSignal = global.display.connect('accelerator-activated',
            (_display, action) => this._onAutocompleteShortcut(action));
        this._shortcutWatch = Gio.bus_watch_name_on_connection(
            Gio.DBus.session, APP_ID, Gio.BusNameWatcherFlags.NONE,
            (_connection, _name, owner) => {
                this._ungrabAutocompleteShortcuts();
                this._appOwner = owner;
                this._grabAutocompleteShortcut('<Control><Alt>c', false, 'Ctrl+Alt+C');
                this._grabAutocompleteShortcut('<Control><Alt>v', true, 'Ctrl+Alt+V');
            },
            () => this._ungrabAutocompleteShortcuts());
    }

    disable() {
        this._cancelClipboardCapture();
        Gio.bus_unwatch_name(this._shortcutWatch);
        this._ungrabAutocompleteShortcuts();
        global.display.disconnect(this._acceleratorSignal);
        this._leavePrivacy();
        Gio.bus_unown_name(this._busOwner);
        this._dbus.unexport();
        this._selection.disconnect(this._ownerChanged);
        this._dbus = null;
        this._selection = null;
        this._empty = null;
        this._clipboard = null;
        this._shellClipboardOwner = null;
    }

    _onClipboardOwnerChanged(owner) {
        if (this._client) {
            this._handlePrivacyOwnerChanged(owner);
            return;
        }

        const now = GLib.get_monotonic_time();
        if (this._ownClipboardPending) {
            this._ownClipboardPending = false;
            if (now < this._ownClipboardUntil) {
                this._cancelClipboardCapture();
                return;
            }
        }
        if (!owner || owner === this._empty)
            return;
        if (owner === this._shellClipboardOwner)
            return;
        this._shellClipboardOwner = null;
        if (!this._appOwner || Main.sessionMode?.isLocked)
            return;

        this._callAppMethod('NoteExternalClipboard', new GLib.Variant('()', []));
        this._scheduleClipboardCapture();
    }

    _handlePrivacyOwnerChanged(owner) {
        // Mutter can take over the same copy when its client exits.
        // Keep its existing deadline until a new external owner arrives.
        if (owner === this._empty) {
            this._cancelTimer();
        } else if (this._timer && !owner) {
            this._ownerDisappeared = true;
        } else if (this._timer && this._ownerDisappeared &&
                   owner instanceof Meta.SelectionSourceMemory) {
            this._ownerDisappeared = false;
        } else {
            this._scheduleClear();
        }
    }

    _cancelClipboardCapture() {
        this._clipboardGeneration++;
        if (this._captureTimer) {
            GLib.Source.remove(this._captureTimer);
            this._captureTimer = 0;
        }
    }

    _scheduleClipboardCapture() {
        this._cancelClipboardCapture();
        const generation = this._clipboardGeneration;
        this._captureTimer = GLib.timeout_add(GLib.PRIORITY_DEFAULT,
            CAPTURE_DELAY_MS, () => {
                this._captureTimer = 0;
                if (generation !== this._clipboardGeneration || this._client ||
                    !this._appOwner || Main.sessionMode?.isLocked)
                    return GLib.SOURCE_REMOVE;
                this._readClipboard(generation);
                return GLib.SOURCE_REMOVE;
            });
    }

    _getClipboardMimetypes() {
        try {
            const mimes = this._clipboard.get_mimetypes(St.ClipboardType.CLIPBOARD);
            if (!mimes)
                return [];
            if (Array.isArray(mimes))
                return mimes;
            if (typeof mimes[Symbol.iterator] === 'function')
                return Array.from(mimes);
            return [];
        } catch (error) {
            return [];
        }
    }

    _pickClipboardMime(mimes) {
        let textMime = null;
        let textScore = 0;
        let imageMime = null;
        let imageScore = 0;
        for (const raw of mimes) {
            if (typeof raw !== 'string' || raw.length === 0)
                continue;
            const lower = raw.toLowerCase();
            const base = lower.split(';')[0].trim();
            if (base === 'x-kde-passwordmanagerhint' || base === 'application/x-forclip-empty')
                return null;
            if (base === 'text/plain' || base === 'utf8_string') {
                let score = 1;
                if (base === 'text/plain') {
                    score = lower.includes('utf-8') ? 3 : 2;
                }
                if (score > textScore) {
                    textScore = score;
                    textMime = raw;
                }
            } else if (base === 'image/png' || base === 'image/jpeg' || base === 'image/jpg') {
                const score = base === 'image/png' ? 3 : base === 'image/jpeg' ? 2 : 1;
                if (score > imageScore) {
                    imageScore = score;
                    imageMime = raw;
                }
            }
        }
        if (textMime !== null)
            return {mime: textMime, image: false};
        if (imageMime !== null)
            return {mime: imageMime, image: true};
        return null;
    }

    _readClipboard(generation) {
        const picked = this._pickClipboardMime(this._getClipboardMimetypes());
        if (picked === null)
            return;
        const {mime, image} = picked;
        try {
            this._clipboard.get_content(St.ClipboardType.CLIPBOARD, mime,
                (_clipboard, bytes) => {
                    if (generation !== this._clipboardGeneration || this._client ||
                        !this._appOwner || !bytes)
                        return;
                    const size = bytes.get_size();
                    const limit = image ? MAX_IMAGE_BYTES : MAX_TEXT_BYTES;
                    if (size <= 0 || size > limit)
                        return;
                    this._sendClipboardToApp(mime, bytes);
                });
        } catch (error) {
            // Clipboard content can disappear while it is being transferred.
        }
    }

    _sendClipboardToApp(mime, bytes) {
        try {
            const data = GLib.Variant.new_from_bytes(
                new GLib.VariantType('ay'), bytes, true);
            const params = GLib.Variant.new_tuple([
                GLib.Variant.new_string(mime), data,
            ]);
            this._callAppMethod('IngestClipboard', params);
        } catch (error) {
            // Ignore malformed clipboard data.
        }
    }

    _callAppMethod(method, params) {
        if (!this._appOwner)
            return;
        Gio.DBus.session.call(APP_ID, CLIPBOARD_INGEST_PATH,
            CLIPBOARD_INGEST_IFACE, method, params, null,
            Gio.DBusCallFlags.NONE, 3000, null, (conn, result) => {
                try {
                    conn.call_finish(result);
                } catch (error) {
                    // Forclip may have exited while the call was in flight.
                }
            });
    }

    _getShellPid() {
        try {
            const reply = Gio.DBus.session.call_sync(
                'org.freedesktop.DBus', '/org/freedesktop/DBus',
                'org.freedesktop.DBus', 'GetConnectionUnixProcessID',
                new GLib.Variant('(s)', ['org.gnome.Shell']),
                new GLib.VariantType('(u)'), Gio.DBusCallFlags.NONE, 500, null);
            return reply.deepUnpack()[0];
        } catch (error) {
            return 0;
        }
    }

    _checkForclipSender(invocation) {
        const sender = invocation.get_sender();
        if (!sender)
            return false;
        try {
            const reply = Gio.DBus.session.call_sync(
                'org.freedesktop.DBus', '/org/freedesktop/DBus',
                'org.freedesktop.DBus', 'GetNameOwner',
                new GLib.Variant('(s)', [APP_ID]), new GLib.VariantType('(s)'),
                Gio.DBusCallFlags.NONE, 500, null);
            return reply.deepUnpack()[0] === sender;
        } catch (error) {
            return false;
        }
    }

    _rejectSender(invocation) {
        invocation.return_dbus_error(
            'org.freedesktop.DBus.Error.AccessDenied', 'Forclip is required.');
    }

    _grabAutocompleteShortcut(accelerator, paste, label) {
        const action = global.display.grab_accelerator(
            accelerator, Meta.KeyBindingFlags.IGNORE_AUTOREPEAT);
        if (action === Meta.KeyBindingAction.NONE) {
            Main.notify('Autocompletado de Forclip', `El atajo ${label} no está disponible.`);
            return;
        }
        const name = Meta.external_binding_name_for_action(action);
        Main.wm.allowKeybinding(name, Shell.ActionMode.NORMAL);
        this._shortcuts.set(action, paste);
    }

    _ungrabAutocompleteShortcuts() {
        this._appOwner = null;
        for (const action of this._shortcuts.keys()) {
            const name = Meta.external_binding_name_for_action(action);
            Main.wm.allowKeybinding(name, Shell.ActionMode.NONE);
            global.display.ungrab_accelerator(action);
        }
        this._shortcuts.clear();
    }

    _onAutocompleteShortcut(action) {
        if (!this._appOwner || !this._shortcuts.has(action) ||
            !(Main.actionMode & Shell.ActionMode.NORMAL) ||
            Main.sessionMode?.isLocked)
            return;
        let pid = 0;
        if (!Main.overview?.visible) {
            const focusPid = global.display.get_focus_window()?.get_pid() ?? 0;
            if (focusPid > 0 && focusPid !== this._shellPid)
                pid = focusPid;
        }
        Gio.DBus.session.emit_signal(this._appOwner, OBJECT_PATH, BUS_NAME,
            'AutocompleteRequested', new GLib.Variant('(bux)', [
                this._shortcuts.get(action), pid, GLib.get_monotonic_time(),
            ]));
    }

    MarkOwnClipboardAsync(_params, invocation) {
        if (!this._checkForclipSender(invocation)) {
            this._rejectSender(invocation);
            return;
        }
        this._ownClipboardPending = true;
        this._ownClipboardUntil = GLib.get_monotonic_time() + 1_000_000;
        invocation.return_value(new GLib.Variant('()', []));
    }

    ClearClipboardAsync(_params, invocation) {
        if (!this._checkForclipSender(invocation)) {
            this._rejectSender(invocation);
            return;
        }
        this._cancelClipboardCapture();
        this._ownClipboardPending = false;
        this._shellClipboardOwner = null;
        this._selection.set_owner(CLIPBOARD, this._empty);
        invocation.return_value(new GLib.Variant('()', []));
    }

    SetClipboardAsync(params, invocation) {
        if (!this._checkForclipSender(invocation)) {
            this._rejectSender(invocation);
            return;
        }
        const [mimetype, data] = params;
        if (!mimetype || typeof mimetype !== 'string') {
            invocation.return_dbus_error('org.freedesktop.DBus.Error.InvalidArgs',
                'A clipboard mimetype is required.');
            return;
        }
        try {
            const bytes = data instanceof GLib.Bytes ? data : new GLib.Bytes(data);
            const source = Meta.SelectionSourceMemory.new(mimetype, bytes);
            if (!source)
                throw new Error('No se pudo preparar el portapapeles.');
            this._cancelClipboardCapture();
            this._ownClipboardPending = false;
            this._shellClipboardOwner = source;
            this._selection.set_owner(CLIPBOARD, source);
            invocation.return_value(new GLib.Variant('()', []));
        } catch (error) {
            invocation.return_dbus_error(
                'org.freedesktop.DBus.Error.Failed', error.message);
        }
    }

    SetPrivacyAsync([enabled, seconds], invocation) {
        if (seconds < MIN_PRIVACY_SECONDS || seconds > MAX_PRIVACY_SECONDS) {
            invocation.return_dbus_error('org.freedesktop.DBus.Error.InvalidArgs',
                'The clipboard timeout must be between 1 and 60 seconds.');
            return;
        }

        const sender = invocation.get_sender();
        try {
            const reply = Gio.DBus.session.call_sync(
                'org.freedesktop.DBus', '/org/freedesktop/DBus',
                'org.freedesktop.DBus', 'GetNameOwner',
                new GLib.Variant('(s)', [APP_ID]), new GLib.VariantType('(s)'),
                Gio.DBusCallFlags.NONE, 500, null);
            if (reply.deepUnpack()[0] !== sender) {
                invocation.return_dbus_error(
                    'org.freedesktop.DBus.Error.AccessDenied', 'Forclip is required.');
                return;
            }

            if (enabled && this._client !== sender) {
                this._leavePrivacy();
                this._cancelClipboardCapture();
                this._ownClipboardPending = false;
                this._client = sender;
                this._privacySeconds = seconds;
                this._clientWatch = Gio.bus_watch_name_on_connection(
                    Gio.DBus.session, sender, Gio.BusNameWatcherFlags.NONE, null,
                    () => this._leavePrivacy());
                this._scheduleClear();
            } else if (!enabled) {
                // Always establish an empty selection before capture resumes,
                // including after a reload of the extension.
                this._cancelClipboardCapture();
                this._leavePrivacy(true);
            } else if (this._privacySeconds !== seconds) {
                this._privacySeconds = seconds;
                if (this._timer)
                    this._scheduleClear(this._copiedAt);
            }
            invocation.return_value(new GLib.Variant('()', []));
        } catch (error) {
            invocation.return_dbus_error(
                'org.freedesktop.DBus.Error.Failed', error.message);
        }
    }

    _leavePrivacy(forceClear = false) {
        const wasPrivate = this._client !== null;
        this._client = null;
        if (this._clientWatch) {
            Gio.bus_unwatch_name(this._clientWatch);
            this._clientWatch = 0;
        }
        this._cancelTimer();
        if (wasPrivate || forceClear)
            this._selection.set_owner(CLIPBOARD, this._empty);
    }

    _cancelTimer() {
        this._ownerDisappeared = false;
        if (this._timer) {
            GLib.Source.remove(this._timer);
            this._timer = 0;
        }
    }

    _scheduleClear(copiedAt = GLib.get_monotonic_time()) {
        this._cancelTimer();
        this._copiedAt = copiedAt;
        const remaining = copiedAt + this._privacySeconds * 1_000_000
            - GLib.get_monotonic_time();
        if (remaining <= 0) {
            this._selection.set_owner(CLIPBOARD, this._empty);
            return;
        }
        this._timer = GLib.timeout_add(GLib.PRIORITY_DEFAULT, Math.ceil(remaining / 1000), () => {
            this._timer = 0;
            this._selection.set_owner(CLIPBOARD, this._empty);
            return GLib.SOURCE_REMOVE;
        });
    }
}
