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

* Boru refuses to run if `/etc/boru.conf` is not owned by root or if others can write to it. Older versions could create it like that. To fix it, run `chown root:root /etc/boru.conf` and `chmod 644 /etc/boru.conf` as root.
* Keep a root shell open while upgrading, so that you can't lock yourself out.

### Manual Uninstallation

```# make uninstall```

## Usage

```$ boru [command]```

Commands get your environment variables, with a few changes: `HOME` is `/root`, `USER` and `LOGNAME` are `root`, `XDG_RUNTIME_DIR` is `/run/user/0`, and the directories in your `PATH` are searched after the system ones. Graphical programs, sound and D-Bus use your session. For D-Bus, `make install` adds a policy that lets root connect to session buses. You have to log in again for it to take effect.

The C library removes variables like `LD_PRELOAD` and `LD_LIBRARY_PATH` from every SUID program. Boru only restores them with `nopass=0`. Otherwise, use `boru env LD_LIBRARY_PATH=/some/path command`.

Commands and failed attempts are logged to syslog (`authpriv`).

## Configuration

This is the default configuration for boru:

```
group=wheel
wrong_pw_sleep=1000
session_ttl=5
nopass=1
```
Here is the meaning of these variables:

**group**: The group of users that is allowed to execute boru.

**wrong_pw_sleep**: The amount of milliseconds to sleep at a wrong password attempt. Must be a positive integer. Set to 0 to disable.

**session_ttl**: The amount of minutes a session lasts. Must be a positive integer. Set to 0 to disable.

**nopass**: Sets whether boru will ask for a password. Set to 0 to never ask, any other value asks. ⚠️❗ ***Warning! Setting this to 0 lets every program you run become root. This is not recommended. Please do not use it if you have important data on your device.*** ❗⚠️
