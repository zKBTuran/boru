# Bonek Root User (boru) <!-- ratio -->

Boru is a minimalist tool to run commands with elevated privileges. A simple alternative to [Sudo](https://www.sudo.ws/sudo/) and [OpenDoas](https://github.com/Duncaen/OpenDoas).
<!-- minimalist?! really? -->

## Installation

You need a C compiler, `make` and the PAM headers (`pam`, `libpam0g-dev` or `pam-devel`, depending on your distribution).

```
$ git clone https://github.com/zKBTuran/boru
$ cd boru
$ make
# make install
```

Keep a root shell open while upgrading, so that you can't lock yourself out. To uninstall, run `make uninstall` as root.

## Usage

```$ boru [command]```

Commands keep your environment, but `HOME` is `/root` and system directories come first in `PATH`. Wayland, sound and D-Bus use your session (log in again after installing for D-Bus). `LD_*` variables are only kept with `nopass=0`.

Commands are logged to syslog.

## Configuration

`/etc/boru.conf` must be owned by root and writable only by root. These are the defaults:

```
group=wheel
wrong_pw_sleep=1000
session_ttl=5
nopass=1
```

- **group**: The group that is allowed to use boru.
- **wrong_pw_sleep**: Milliseconds to wait after a wrong password.
- **session_ttl**: Minutes until boru asks for the password again. Set to 0 to always ask.
- **nopass**: Set to 0 to never ask for a password. ⚠️ ***This lets every program you run become root.***
