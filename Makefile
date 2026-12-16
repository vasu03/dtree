CC = cc
CPPFLAGS ?=
CFLAGS ?= -O2
LDFLAGS ?=
LDLIBS ?=
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DESTDIR ?=

.PHONY: all install uninstall clean

all: dtree

dtree: main.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 -Wall -Wextra -Wpedantic $(LDFLAGS) -o $@ main.c $(LDLIBS)

install: dtree
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 755 dtree "$(DESTDIR)$(BINDIR)/dtree"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/dtree"

clean:
	rm -f dtree
