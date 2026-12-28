#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""CONF
[barra:principale]
posizione=basso
fine=appunti,orologio
"""
from base import *      # testi enormi sostituiti a meta trasferimento
import random
wm=S.Popen(["xfwm4"]); dormi(1); er=open(O+"/l","w"); p=S.Popen([P],stderr=er,stdout=er); attendi(lambda: finestre("^vetro-pannello$"),6); dormi(1)
cod="""import gi,sys,random; gi.require_version("Gtk","3.0"); from gi.repository import Gtk,Gdk,GLib
c=Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD); R=random.Random(int(sys.argv[1]))
def f():
    c.set_text(R.choice(["z"*3000000,"q"*900000,"", "ok", "é"*400000]),-1); GLib.timeout_add(R.choice([1,5,15,40,120,300]),f); return False
f(); GLib.timeout_add(45000,Gtk.main_quit); Gtk.main()"""
q=[S.Popen(["python3","-c",cod,str(i)]) for i in range(2)]; dormi(46); [i.wait() for i in q]
S.run("printf finale | xclip -selection clipboard 2>/dev/null || true",shell=True); er.flush(); esito("nessuna caduta",0,open(O+"/l").read().count("caduto")); az("appunti"); esito("risponde",1,len(fogli())); fine(p,wm)
