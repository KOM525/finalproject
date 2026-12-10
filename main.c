#include "store.h"

int main(void) {
    StoreSystem sys;
    init_system(&sys);

    char line[256];
    while (fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strlen(line) == 0) continue;

        char cmd[32] = {0};
        if (sscanf(line, "%31s", cmd) != 1) continue;

        if (strcmp(cmd, "IMPORT") == 0) {
            char filename[128] = {0};
            if (sscanf(line, "%*s %127s", filename) == 1) {
                cmd_import(&sys, filename);
            }
        } else if (strcmp(cmd, "PRICE") == 0) {
            char pid[16] = {0};
            int price = 0;
            if (sscanf(line, "%*s %15s %d", pid, &price) == 2) {
                cmd_price(&sys, pid, price);
            }
        } else if (strcmp(cmd, "PROMO") == 0) {
            char A[16] = {0}, B[16] = {0};
            int N = 0, P = 0;
            if (sscanf(line, "%*s %15s %d %15s %d", A, &N, B, &P) == 4) {
                cmd_promo(&sys, A, N, B, P);
            }
        } else if (strcmp(cmd, "CART") == 0) {
            char cid[16] = {0};
            if (sscanf(line, "%*s %15s", cid) == 1) {
                cmd_cart(&sys, cid);
            }
        } else if (strcmp(cmd, "ADD") == 0) {
            char cid[16] = {0}, pid[16] = {0};
            int qty = 0;
            if (sscanf(line, "%*s %15s %15s %d", cid, pid, &qty) == 3) {
                cmd_add(&sys, cid, pid, qty);
            }
        } else if (strcmp(cmd, "CHECKOUT") == 0) {
            char cid[16] = {0};
            if (sscanf(line, "%*s %15s", cid) == 1) {
                cmd_checkout(&sys, cid);
            }
        } else if (strcmp(cmd, "QUERY") == 0) {
            char pid[16] = {0};
            if (sscanf(line, "%*s %15s", pid) == 1) {
                cmd_query(&sys, pid);
            }
        } else if (strcmp(cmd, "REPORT") == 0) {
            cmd_report(&sys);
        } else if (strcmp(cmd, "SAVE") == 0) {
            char filename[128] = {0};
            if (sscanf(line, "%*s %127s", filename) == 1) {
                cmd_save(&sys, filename);
            }
        } else if (strcmp(cmd, "LOAD") == 0) {
            char filename[128] = {0};
            if (sscanf(line, "%*s %127s", filename) == 1) {
                cmd_load(&sys, filename);
            }
        } else if (strcmp(cmd, "QUIT") == 0) {
            printf("BYE\n");
            break;
        }
    }

    free_system(&sys);
    return 0;
}