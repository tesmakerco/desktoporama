#!/usr/bin/env python3
"""Stands in for the desktop portal's Screenshot: one picture of all screens, in a file."""
import os, signal, subprocess, time, dbus, dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib
DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
class Request(dbus.service.Object):
    @dbus.service.signal("org.freedesktop.portal.Request", signature="ua{sv}")
    def Response(self, code, results): pass
class Portal(dbus.service.Object):
    @dbus.service.method("org.freedesktop.portal.Screenshot", in_signature="sa{sv}", out_signature="o", sender_keyword="sender")
    def Screenshot(self, parent, options, sender=None):
        path = "/org/freedesktop/portal/desktop/request/%s/%s" % (sender[1:].replace(".", "_"), options["handle_token"])
        request, file = Request(bus, path), os.environ["HOME"] + "/Screenshot from portal.png"
        old = os.environ.get("PORTAL_OLD")   # a file that was there before, or a link to one: written to just now, not made now
        if old: file = old
        subprocess.run(["/usr/bin/grim", "-s", "1", file], check=True)
        open(os.environ["NEST_OUT"] + "/portal-asked", "w").write(str(bool(options["interactive"])))
        GLib.idle_add(lambda: request.Response(0, {"uri": "file://" + file.replace(" ", "%20")}) and False)
        return dbus.ObjectPath(path)
if bus.name_has_owner("org.freedesktop.portal.Desktop"):   # the real one, on this bus of our own, with no screen to show
    os.kill(int(bus.get_object("org.freedesktop.DBus", "/").GetConnectionUnixProcessID("org.freedesktop.portal.Desktop")), signal.SIGTERM)
    time.sleep(0.5)
name = dbus.service.BusName("org.freedesktop.portal.Desktop", bus, replace_existing=True, do_not_queue=False)
Portal(bus, "/org/freedesktop/portal/desktop")
GLib.MainLoop().run()
