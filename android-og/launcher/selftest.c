/* Host self-test of the real upload path against production IDUNA (writes one harmless diag event). */
#include "report.h"
#include <stdio.h>
int main(void) {
    const char *ca[] = {"/etc/ssl/certs", NULL};
    int rc = og_report_upload("iam.okemily.com", "shankpit_og_selftest", "host", "diag", "linux host",
                              "reporter self-test \"quotes\"\nnewline\ttab", ca);
    printf("upload rc=%d\n", rc);
    return rc != 0;
}
