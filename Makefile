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
ifneq ($(wildcard $(PAMDIR)/system-auth),)
PAM_AUTH = system-auth
PAM_ACCOUNT = system-auth
else ifneq ($(wildcard $(PAMDIR)/common-auth),)
PAM_AUTH = common-auth
PAM_ACCOUNT = common-account
else ifneq ($(wildcard $(PAMDIR)/base-auth),)
PAM_AUTH = base-auth
PAM_ACCOUNT = base-account
endif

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
	./$(TESTS)

# Existing configuration files are kept.
install: $(BINARY)
	@test -n "$(PAM_AUTH)" || test -e $(DESTDIR)$(PAMDIR)/boru || \
		{ echo "Unknown PAM setup, create $(PAMDIR)/boru yourself first."; exit 1; }
	test -e $(DESTDIR)/etc/boru.conf || install -D -m 644 boru.conf $(DESTDIR)/etc/boru.conf
	sed -e 's/@AUTH@/$(PAM_AUTH)/' -e 's/@ACCOUNT@/$(PAM_ACCOUNT)/' pam/boru.in > $(BUILDDIR)/boru.pam
	test -e $(DESTDIR)$(PAMDIR)/boru || install -D -m 644 $(BUILDDIR)/boru.pam $(DESTDIR)$(PAMDIR)/boru
	install -D -m 4755 $(BINARY) $(DESTDIR)/usr/bin/$(TARGET)

uninstall:
	rm -f $(DESTDIR)/usr/bin/$(TARGET)
	rm -f $(DESTDIR)/etc/boru.conf
	rm -f $(DESTDIR)$(PAMDIR)/boru

clean:
	rm -rf $(BUILDDIR)

.PHONY: all debug release test install uninstall clean
