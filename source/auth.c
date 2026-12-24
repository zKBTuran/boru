#include "common.h"
#include <security/pam_appl.h>

static int converse(int count, const struct pam_message **msg, struct pam_response **resp, void *prompted) {
    char buf[PAM_MAX_RESP_SIZE];

    if (!(*resp = calloc(count, sizeof(**resp))))
        return PAM_BUF_ERR;

    for (int i = 0; i < count; i++) {
        const char *text = msg[i]->msg;
        int echo = msg[i]->msg_style == PAM_PROMPT_ECHO_ON;

        if (!echo && msg[i]->msg_style != PAM_PROMPT_ECHO_OFF) {
            fprintf(stderr, "%s\n", text);
            continue;
        }

        *(int *)prompted = 1;
        if (strncmp(text, "Password:", 9) == 0)
            text = "(boru) Password: ";
        if (!readpassphrase(text, buf, sizeof(buf), echo) || !((*resp)[i].resp = strdup(buf)))
            errx(1, "Could not read the password.");
        explicit_bzero(buf, sizeof(buf));
    }
    return PAM_SUCCESS;
}

/* Overrides PAM's own delay, wrong_pw_sleep is used instead. */
static void no_delay(int ret, unsigned int usec, void *data) {
    (void)ret, (void)usec, (void)data;
}

/* Only returns if the user may continue. Locked and expired accounts are
 * refused even when no password is needed. */
void authenticate(const char *user, int need_password, int sleep_ms) {
    int ret, prompted;
    struct pam_conv conv = {converse, &prompted};
    pam_handle_t *pamh;

    if (pam_start("boru", user, &conv, &pamh) != PAM_SUCCESS ||
        pam_set_item(pamh, PAM_FAIL_DELAY, (const void *)no_delay) != PAM_SUCCESS)
        errx(1, "Could not start PAM");

    for (int tries = 0; need_password; tries++) {
        if (tries == 3)
            errx(1, "Too many wrong password attempts.");

        prompted = 0;
        if ((ret = pam_authenticate(pamh, 0)) == PAM_SUCCESS)
            break;
        if (!prompted)
            errx(1, "Authentication failed: %s", pam_strerror(pamh, ret));

        usleep(sleep_ms * 1000);
        fprintf(stderr, "Wrong password.\n");
    }

    if ((ret = pam_acct_mgmt(pamh, 0)) != PAM_SUCCESS)
        errx(1, "Account check failed: %s", pam_strerror(pamh, ret));
    pam_end(pamh, ret);
}
