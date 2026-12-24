TARGET = boru
SRCDIR = source
INCDIR = include
BUILDDIR = build

SOURCES = $(wildcard $(SRCDIR)/*.c)
OBJECTS = $(patsubst $(SRCDIR)/%.c,$(BUILDDIR)/%.o,$(SOURCES))
BINARY = $(BUILDDIR)/$(TARGET)
TESTS = $(BUILDDIR)/tests

CC = gcc
LIBS = -lpam
CFLAGS_COMMON = -Wall -Wextra -Werror -Wl,-z,now
CFLAGS_RELEASE = $(CFLAGS_COMMON) -O2 -s -D_FORTIFY_SOURCE=2
CFLAGS_DEBUG = $(CFLAGS_COMMON) -O0 -g -fsanitize=undefined
CFLAGS = $(CFLAGS_RELEASE)

# Distributions name their shared PAM configuration differently.
PAMDIR = /etc/pam.d
PAM_AUTH = $(notdir $(firstword $(wildcard $(addprefix $(PAMDIR)/,system-auth common-auth base-auth))))
PAM_ACCOUNT = $(patsubst %-auth,%-account,$(filter-out system-auth,$(PAM_AUTH)))$(filter system-auth,$(PAM_AUTH))
DBUSDIR = /usr/share/dbus-1/session.d

all: release

release: $(BINARY)

debug: CFLAGS = $(CFLAGS_DEBUG)
debug: $(BINARY)

$(BUILDDIR):
	mkdir -p $(BUILDDIR)

$(BUILDDIR)/%.o: $(SRCDIR)/%.c $(INCDIR)/common.h | $(BUILDDIR)
	$(CC) $(CFLAGS) -I$(INCDIR) -c $< -o $@

$(BINARY): $(OBJECTS)
	$(CC) $(CFLAGS) $(OBJECTS) -o $@ $(LIBS)

$(TESTS): tests/test.c $(SRCDIR)/utils.c $(INCDIR)/common.h | $(BUILDDIR)
	$(CC) $(CFLAGS_DEBUG) -I$(INCDIR) tests/test.c $(SRCDIR)/utils.c -o $@

test: $(TESTS)
	$(TESTS)

# Existing configuration files are kept.
install: $(BINARY)
	test -e $(DESTDIR)/etc/boru.conf || install -D -m 644 boru.conf $(DESTDIR)/etc/boru.conf
	test -n "$(PAM_AUTH)" && printf 'auth include %s\naccount include %s\n' $(PAM_AUTH) $(PAM_ACCOUNT) > $(BUILDDIR)/pam
	test -e $(DESTDIR)$(PAMDIR)/boru || install -D -m 644 $(BUILDDIR)/pam $(DESTDIR)$(PAMDIR)/boru
	install -D -m 644 dbus.conf $(DESTDIR)$(DBUSDIR)/boru.conf
	install -D -m 4755 $(BINARY) $(DESTDIR)/usr/bin/$(TARGET)

uninstall:
	rm -f $(DESTDIR)/usr/bin/$(TARGET) $(DESTDIR)/etc/boru.conf $(DESTDIR)$(PAMDIR)/boru $(DESTDIR)$(DBUSDIR)/boru.conf

clean:
	rm -rf $(BUILDDIR)

.PHONY: all debug release test install uninstall clean
