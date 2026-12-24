# Bonek Root User (boru) <!-- ratio -->

Boru is a minimalist tool to run commands with elevated privileges. A simple alternative to [Sudo](https://www.sudo.ws/sudo/) and [OpenDoas](https://github.com/Duncaen/OpenDoas).
<!-- minimalist?! really? -->

<!--## Installation

If you are on Arch Linux, you can download the package from the AUR. // Didn't upload the pkgbuild to AUR yet.. //
You can install Boru on other distributions but you have to clone and build the package yourself.
-->
### Manual Installation

You need a C compiler, `make` and the PAM development files (`pam` on Arch Linux, `libpam0g-dev` on Debian and Ubuntu, `pam-devel` on Fedora).

```
$ git clone https://github.com/zKBTuran/boru
$ cd boru
$ make
# make install
```
After that, you are basically done. This also installs `/etc/boru.conf` and `/etc/pam.d/boru`, unless they already exist. **If it doesn't work, you might have to set the group variable in `/etc/boru.conf` to the admin group you are in. If you don't know which group is it, you can check out `/etc/group`.**

You can run the tests with `make test`.

### Upgrading from 1.1.4 or older

* `nopass` was replaced by `require_password`, and is ignored now. Boru asks for a password unless you set `require_password=0`.
* Boru refuses to run if `/etc/boru.conf` is not owned by root or if others can write to it. Older versions could create it like that. To fix it, run `chown root:root /etc/boru.conf` and `chmod 644 /etc/boru.conf` as root.
* Keep a root shell open while upgrading, so that you can't lock yourself out.

### Manual Uninstallation

```# make uninstall```

## Usage

```$ boru [command]```

Commands get a clean environment with a fixed `PATH`. Only the `TERM`, `COLORTERM`, `LS_COLORS`, `LANG`, `LANGUAGE`, `LC_*`, `DISPLAY` and `XAUTHORITY` variables are kept. You can pass others with `env`, for example `boru env EDITOR=vim crontab -e`.

Every command and failed attempt is logged to syslog (`authpriv`).

## Configuration

This is the default configuration for boru:

```
group=wheel
wrong_pw_sleep=1000
session_ttl=5
require_password=1
```
Here is the meaning of these variables:

**group**: The group of users that is allowed to execute boru.

**wrong_pw_sleep**: The amount of milliseconds to sleep at a wrong password attempt. Must be a positive integer. Set to 0 to disable.

**session_ttl**: The amount of minutes a session lasts. Must be a positive integer. Set to 0 to disable.

**require_password**: Sets whether boru will ask for a password. Set to 0 to never ask. ⚠️❗ ***Warning! Setting this to 0 lets every program you run become root. This is not recommended. Please do not do it if you have important data on your device.*** ❗⚠️
