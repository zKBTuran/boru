#include "common.h"

#include <sys/mman.h>

static int failures;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            failures++;                                                 \
        }                                                               \
    } while (0)

static struct config parse(const char *text) {
    struct config conf;
    FILE *fp = fmemopen((void *)text, strlen(text), "r");
    if (!fp)
        err(1, "fmemopen");
    parseconf(fp, &conf);
    fclose(fp);
    return conf;
}

static void test_config(void) {
    struct config conf = parse("group=wheel\nwrong_pw_sleep=1000\nsession_ttl=5\nrequire_password=1\n");
    CHECK(strcmp(conf.group, "wheel") == 0);
    CHECK(conf.wrong_pw_sleep == 1000);
    CHECK(conf.session_ttl == 5);
    CHECK(conf.require_password == 1);

#define BASE "group=wheel\nwrong_pw_sleep=0\nsession_ttl=0\n"
    CHECK(parse(BASE "require_password=0\n").require_password == 0);
    /* Everything but an explicit 0 has to ask for the password. */
    CHECK(parse(BASE).require_password == 1);
    CHECK(parse(BASE "require_password=\n").require_password == 1);
    CHECK(parse(BASE "require_password=no\n").require_password == 1);
    CHECK(parse(BASE "nopass=0\n").require_password == 1);
    CHECK(parse(BASE "nopass=1\n").require_password == 1);
}

/* The start time must match the kernel's boot-relative clock and must not
 * change when the process allocates memory. */
static void test_start_time(void) {
    unsigned long long before = 0, after = 0;
    struct timespec now;

    CHECK(getpstartts(getpid(), &before) == 0);
    clock_gettime(CLOCK_BOOTTIME, &now);
    long long age = now.tv_sec - (long long)(before / sysconf(_SC_CLK_TCK));
    CHECK(age >= 0 && age < 60);

    CHECK(mmap(NULL, 64 << 20, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) != MAP_FAILED);
    CHECK(getpstartts(getpid(), &after) == 0);
    CHECK(before == after);

    CHECK(getpstartts(INT_MAX, &after) == -1);
}

static void test_environment(void) {
    clearenv();
    setenv("PATH", "/tmp/evil", 1);
    setenv("PYTHONPATH", "/tmp/evil", 1);
    setenv("BASH_ENV", "/tmp/evil", 1);
    setenv("LANGFOO", "x", 1);
    setenv("LC_ALL", "../../tmp/evil", 1);
    setenv("LANG", "en_US.UTF-8", 1);
    setenv("TERM", "xterm", 1);
    setenv("XAUTHORITY", "/home/user/.Xauthority", 1);
    sanitizeenv();

    CHECK(strcmp(getenv("PATH"), SAFE_PATH) == 0);
    CHECK(!getenv("PYTHONPATH"));
    CHECK(!getenv("BASH_ENV"));
    CHECK(!getenv("LANGFOO"));
    CHECK(!getenv("LC_ALL"));
    CHECK(getenv("LANG") && strcmp(getenv("LANG"), "en_US.UTF-8") == 0);
    CHECK(getenv("TERM") && strcmp(getenv("TERM"), "xterm") == 0);
    CHECK(getenv("XAUTHORITY") != NULL);
    CHECK(getenv("HOME") != NULL);
    CHECK(getenv("USER") != NULL);
}

static void test_log_sanitizing(void) {
    char str[] = "ls\nfake : COMMAND=x\x1b[2J";
    sanitizestr(str);
    CHECK(strcmp(str, "ls?fake : COMMAND=x?[2J") == 0);
}

int main(void) {
    test_config();
    test_start_time();
    test_environment();
    test_log_sanitizing();

    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    puts("All tests passed.");
    return 0;
}
