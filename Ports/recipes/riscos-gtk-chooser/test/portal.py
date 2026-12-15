#!/usr/bin/env python3
# A stand-in for the WaylandServer's file chooser portal (c.portal), for
# the host test: owns org.freedesktop.portal.Desktop, logs each call's
# method, title and current_name, and answers with the file in $ANSWER
# (or Cancel when it is empty).
import os, sys
from gi.repository import Gio, GLib

XML = '''<node><interface name="org.freedesktop.portal.FileChooser">
<method name="OpenFile"><arg type="s" direction="in"/><arg type="s" direction="in"/>
<arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
<method name="SaveFile"><arg type="s" direction="in"/><arg type="s" direction="in"/>
<arg type="a{sv}" direction="in"/><arg type="o" direction="out"/></method>
<property name="version" type="u" access="read"/></interface></node>'''
log = open(sys.argv[1], 'w', buffering=1)
answer = os.environ.get('ANSWER', '')

def call(conn, sender, path, iface, method, params, inv):
    parent, title, opts = params.unpack()
    name = opts.get('current_name', '')
    cur = bytes(opts.get('current_file', b'')).rstrip(b'\0').decode()
    log.write('%s title=%s current_name=%s current_file=%s\n' % (method, title, name, cur))
    token = opts.get('handle_token', 't')
    req = '/org/freedesktop/portal/desktop/request/%s/%s' % (
        sender[1:].replace('.', '_'), token)
    inv.return_value(GLib.Variant('(o)', (req,)))
    if answer:
        res = (0, {'uris': GLib.Variant('as', ['file://' + answer])})
    else:
        res = (1, {'uris': GLib.Variant('as', [])})  # as c.portal: GTK 3 needs uris
    GLib.timeout_add(100, lambda: conn.emit_signal(sender, req,
        'org.freedesktop.portal.Request', 'Response',
        GLib.Variant('(ua{sv})', res)) and False)

def prop(conn, sender, path, iface, name):
    return GLib.Variant('u', 3)

def acquired(conn, name):
    node = Gio.DBusNodeInfo.new_for_xml(XML)
    conn.register_object('/org/freedesktop/portal/desktop', node.interfaces[0], call, prop, None)

def named(conn, name):
    log.write('ready\n')

Gio.bus_own_name(Gio.BusType.SESSION, 'org.freedesktop.portal.Desktop',
                 Gio.BusNameOwnerFlags.NONE, acquired, named, None)
GLib.MainLoop().run()
