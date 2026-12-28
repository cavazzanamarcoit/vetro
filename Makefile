# Vetro: componenti leggeri per XFCE. "make" compila, "./install.sh" installa.
CC      ?= gcc
CFLAGS  ?= -O2
CFLAGS  += -std=gnu11 -Wall -Wextra -Wno-deprecated-declarations -Wno-misleading-indentation -Werror=implicit-function-declaration -Isrc
LDFLAGS += -Wl,-O1,--as-needed
B       := build
pc       = $(shell pkg-config --$(1) $(2))

PLUGIN  := $(patsubst src/plugin/%.c,$(B)/plugin/%.so,$(wildcard src/plugin/*.c))
PROG    := $(addprefix $(B)/,vetro-scorciatoie vetro-finestre vetro-sfondo vetro-pannello vetro-cattura)
# gli eventi del calendario: solo se c'e evolution-data-server (le librerie bastano, senza i -dev)
trova    = $(firstword $(wildcard /usr/lib/*/$(1) /usr/lib64/$(1) /usr/lib/$(1)))
ECAL    := $(call trova,libecal-2.0.so.3) $(call trova,libedataserver-1.2.so.27) $(call trova,libical-glib.so.3)
ifeq ($(words $(ECAL)),3)
PROG    += $(B)/vetro-eventi
endif

all: $(PROG) $(PLUGIN)

$(B) $(B)/plugin:
	mkdir -p $@

$(B)/vetro-scorciatoie: src/vetro-scorciatoie.c src/vetro-lingua.h | $(B)
	$(CC) $(CFLAGS) $(call pc,cflags,gio-unix-2.0) $< -o $@ $(LDFLAGS) $(call pc,libs,gio-unix-2.0)

$(B)/vetro-finestre: src/vetro-finestre.c src/vetro-vive.h src/vetro-contorno.h src/vetro-lingua.h | $(B)
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS) $(call pc,libs,x11 xrandr xext xi) -lm

$(B)/vetro-sfondo: src/vetro-sfondo.c src/vetro-scene.h src/vetro-scene2.h src/vetro-lingua.h | $(B)
	$(CC) $(CFLAGS) -O3 -ffast-math -Wno-misleading-indentation $< -o $@ $(LDFLAGS) $(call pc,libs,x11 xext xrandr) -lm

GTK := gtk+-3.0 gmodule-export-2.0 libwnck-3.0 gio-unix-2.0
$(B)/vetro-pannello: src/vetro-pannello.c src/vetro-preferenze.c src/vetro-colori.c src/vetro-modi.c src/vetro-interno.h src/vetro-sole.h src/vetro-plugin.h src/vetro-azioni.h src/vetro-lingua.h | $(B)
	$(CC) $(CFLAGS) -DWNCK_I_KNOW_THIS_IS_UNSTABLE $(call pc,cflags,$(GTK)) src/vetro-pannello.c src/vetro-preferenze.c src/vetro-colori.c src/vetro-modi.c -o $@ $(LDFLAGS) $(call pc,libs,$(GTK)) -lX11 -lXext -ldl -lm

$(B)/vetro-cattura: src/vetro-cattura.c src/vetro-lingua.h | $(B)
	$(CC) $(CFLAGS) $(call pc,cflags,gtk+-3.0) $< -o $@ $(LDFLAGS) $(call pc,libs,gtk+-3.0) -lX11 -lm

$(B)/vetro-eventi: src/vetro-eventi.c src/vetro-lingua.h | $(B)
	-$(CC) $(CFLAGS) $(call pc,cflags,gio-2.0) $< -o $@ $(LDFLAGS) $(call pc,libs,gio-2.0) $(ECAL)

$(B)/plugin/%.so: src/plugin/%.c src/vetro-plugin.h src/vetro-azioni.h src/vetro-utili.h src/vetro-miniature.h src/vetro-calcolo.h src/vetro-sole.h src/emoji-it.h src/vetro-lingua.h | $(B)/plugin
	$(CC) $(CFLAGS) -fPIC -shared -DWNCK_I_KNOW_THIS_IS_UNSTABLE $(call pc,cflags,$(GTK)) $< -o $@ $(LDFLAGS) $(call pc,libs,$(GTK)) -lX11 -lXi -lXrandr -lXcomposite -lXrender -ldl -lm

# schermata di accesso: a parte, perche si installa con accesso/install.sh (serve sudo)
accesso: $(B)/vetro-accesso
$(B)/vetro-accesso: src/vetro-accesso.c src/vetro-sfondo.c src/vetro-scene.h src/vetro-scene2.h src/vetro-lingua.h | $(B)
	$(CC) $(CFLAGS) -O3 -ffast-math -Wno-misleading-indentation $(call pc,cflags,gtk+-3.0) $< -o $@ $(LDFLAGS) $(call pc,libs,gtk+-3.0 x11 xext xrandr) -l:liblightdm-gobject-1.so.0 -lm

prova: $(B)/vetro-scorciatoie
	bash prove/scorciatoie.sh $(B)/vetro-scorciatoie

# rifa il pacchetto delle icone (serve papirus-icon-theme)
icone:
	rm -rf $(B)/icone && mkdir -p $(B)/icone && python3 icone/genera.py $(B)/icone/Vetro && python3 prove/icone.py $(B)/icone/Vetro
	tar cJf icone/Vetro.tar.xz --owner=0 --group=0 --sort=name -C $(B)/icone Vetro

# il pacchetto gia compilato (build/pacchetto): va fatto sulla distribuzione piu vecchia fra quelle previste, Debian 11.
# Senza vetro-eventi, che dipende dalla versione di evolution-data-server
VERSIONE := $(shell cat VERSION)
NOME     := vetro-$(VERSIONE)
D        := $(B)/pacchetto/$(NOME)
pacchetto: all accesso
	mkdir -p $(D)/pronto/plugin
	cp -r accesso conf docs icone src tema prove install.sh uninstall.sh tasti.sh Makefile VERSION LICENSE README.md LEGGIMI.md $(D)/
	install -s -m755 $(filter-out %/vetro-eventi,$(PROG)) $(B)/vetro-accesso $(D)/pronto/
	install -s -m755 $(PLUGIN) $(D)/pronto/plugin/
	uname -m >$(D)/pronto/arch
	tar cJf $(B)/pacchetto/$(NOME)-$$(uname -m).tar.xz --owner=0 --group=0 --sort=name --exclude=__pycache__ -C $(B)/pacchetto $(NOME)

clean:
	rm -rf $(B)

.PHONY: all accesso prova icone pacchetto clean
