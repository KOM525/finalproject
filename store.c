#include "store.h"

void init_system(StoreSystem *sys) {
    sys->next_batch_id = 1;
    sys->revenue = 0;
    sys->cogs = 0;
    sys->gift_cost = 0;
    sys->products_head = NULL;
    sys->carts_head = NULL;
    sys->promo.active = 0;
}

static void free_product_list(Product *head) {
    Product *p = head;
    while (p) {
        Product *next_p = p->next;
        Batch *b = p->batches_head;
        while (b) {
            Batch *next_b = b->next;
            free(b);
            b = next_b;
        }
        free(p);
        p = next_p;
    }
}

void free_system(StoreSystem *sys) {
    free_product_list(sys->products_head);
    sys->products_head = NULL;

    Cart *c = sys->carts_head;
    while (c) {
        Cart *next_c = c->next;
        CartItem *item = c->items_head;
        while (item) {
            CartItem *next_item = item->next;
            free(item);
            item = next_item;
        }
        free(c);
        c = next_c;
    }
    sys->carts_head = NULL;
}

static Product* find_product(StoreSystem *sys, const char *pid) {
    Product *curr = sys->products_head;
    while (curr) {
        if (strcmp(curr->pid, pid) == 0) return curr;
        curr = curr->next;
    }
    return NULL;
}

int cmd_import(StoreSystem *sys, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        printf("ERR FILE_OPEN\n");
        return 0;
    }

    char line[256];
    int imported_batches = 0;

    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strlen(line) == 0) continue;

        char *p1 = strstr(line, "###");
        char *p2 = strstr(line, "@@@");
        char *p3 = strstr(line, "&&&");
        if (!p1 || !p2 || !p3) continue;

        *p1 = '\0';
        *p2 = '\0';
        *p3 = '\0';

        char *pid = line;
        char *name = p1 + 3;
        int qty = atoi(p2 + 3);
        int unit_cost = atoi(p3 + 3);

        Product *p = find_product(sys, pid);
        if (!p) {
            p = (Product*)calloc(1, sizeof(Product));
            strcpy(p->pid, pid);
            strcpy(p->name, name);
            p->price = -1; /* 未定價 */

            /* 依 ASCII 順序插入 Product 串列 */
            Product **pp = &sys->products_head;
            while (*pp && strcmp((*pp)->pid, pid) < 0) {
                pp = &(*pp)->next;
            }
            p->next = *pp;
            *pp = p;
        }

        /* 建立 Batch 節點並加入尾端 (FIFO) */
        Batch *b = (Batch*)calloc(1, sizeof(Batch));
        b->batch_id = sys->next_batch_id++;
        b->qty = qty;
        b->unit_cost = unit_cost;

        if (!p->batches_tail) {
            p->batches_head = p->batches_tail = b;
        } else {
            p->batches_tail->next = b;
            p->batches_tail = b;
        }
        imported_batches++;
    }

    fclose(fp);
    printf("OK IMPORT %d\n", imported_batches);
    return 1;
}

int cmd_price(StoreSystem *sys, const char *pid, int price) {
    Product *p = find_product(sys, pid);
    if (!p) {
        printf("ERR NO_PRODUCT\n");
        return 0;
    }
    p->price = price;
    printf("OK PRICE %s %d\n", pid, price);
    return 1;
}

int cmd_promo(StoreSystem *sys, const char *A, int N, const char *B, int P) {
    sys->promo.active = 1;
    strcpy(sys->promo.A, A);
    sys->promo.N = N;
    strcpy(sys->promo.B, B);
    sys->promo.P = P;
    printf("OK PROMO\n");
    return 1;
}

int cmd_cart(StoreSystem *sys, const char *cid) {
    Cart *c = (Cart*)calloc(1, sizeof(Cart));
    strcpy(c->cid, cid);
    c->next = sys->carts_head;
    sys->carts_head = c;
    printf("OK CART %s\n", cid);
    return 1;
}

int cmd_add(StoreSystem *sys, const char *cid, const char *pid, int qty) {
    /* 1. 檢查購物車是否存在 */
    Cart *c = sys->carts_head;
    while (c && strcmp(c->cid, cid) != 0) c = c->next;
    if (!c) {
        printf("ERR NO_CART\n");
        return 0;
    }

    /* 2. 檢查商品是否存在 */
    Product *p = find_product(sys, pid);
    if (!p) {
        printf("ERR NO_PRODUCT\n");
        return 0;
    }

    /* 3. 加入購物車項目 (累加數量) */
    CartItem *item = c->items_head;
    while (item && strcmp(item->pid, pid) != 0) item = item->next;
    if (item) {
        item->qty += qty;
        printf("OK ADD %s %s %d\n", cid, pid, item->qty);
    } else {
        item = (CartItem*)calloc(1, sizeof(CartItem));
        strcpy(item->pid, pid);
        item->qty = qty;
        item->next = c->items_head;
        c->items_head = item;
        printf("OK ADD %s %s %d\n", cid, pid, qty);
    }
    return 1;
}
static void free_cart(Cart *c) {
    if (!c) return;
    CartItem *it = c->items_head;
    while (it) {
        CartItem *next_it = it->next;
        free(it);
        it = next_it;
    }
    free(c);
}

void cmd_checkout(StoreSystem *sys, const char *cid) {
    /* 1. 尋找與移除購物車 (無論成功失敗，該購物車皆需關閉) */
    Cart **ppc = &sys->carts_head;
    while (*ppc && strcmp((*ppc)->cid, cid) != 0) {
        ppc = &(*ppc)->next;
    }
    if (!*ppc) {
        printf("ERR NO_CART\n");
        return;
    }
    Cart *c = *ppc;
    *ppc = c->next; /* 移除購物車 */

    /* 收集購物車內的所有項目 */
    int item_cnt = 0;
    for (CartItem *it = c->items_head; it; it = it->next) {
        item_cnt++;
    }

        CartItem **items = NULL;
    if (item_cnt > 0) {
        items = (CartItem **)malloc((size_t)item_cnt * sizeof(CartItem *));
        if (!items) exit(1);
        int idx = 0;
        for (CartItem *it = c->items_head; it; it = it->next) {
            items[idx++] = it;
        }
    }

    /* 依商品 pid 排序 (ASCII 順序) */
    for (int i = 0; i < item_cnt - 1; i++) {
        for (int j = i + 1; j < item_cnt; j++) {
            if (strcmp(items[i]->pid, items[j]->pid) > 0) {
                CartItem *tmp = items[i];
                items[i] = items[j];
                items[j] = tmp;
            }
        }
    }

    /* Step 1: 檢查價格與庫存 */
    for (int i = 0; i < item_cnt; i++) {
        Product *p = find_product(sys, items[i]->pid);
        if (!p || p->price == -1) {
            printf("ERR NO_PRICE\n");
            free(items);
            free_cart(c);
            return;
        }

        int stock = 0;
        for (Batch *b = p->batches_head; b; b = b->next) {
            stock += b->qty;
        }
        if (stock < items[i]->qty) {
            printf("ERR INSUFFICIENT %s\n", p->pid);
            free(items);
            free_cart(c);
            return;
        }
    }

    /* Step 2: 計算金額與折扣 */
    int promo_applies = 0;
    if (sys->promo.active) {
        for (int i = 0; i < item_cnt; i++) {
            if (strcmp(items[i]->pid, sys->promo.A) == 0 && items[i]->qty >= sys->promo.N) {
                promo_applies = 1;
                break;
            }
        }
    }

    int TOTAL = 0;
    int buf_len = item_cnt > 0 ? item_cnt : 1;
    int subtotals[buf_len], prices[buf_len], p_pcts[buf_len], is_discounted[buf_len];
    
    for (int i = 0; i < item_cnt; i++) {
        Product *p = find_product(sys, items[i]->pid);
        prices[i] = p->price;
        p_pcts[i] = 100;
        is_discounted[i] = 0;

        if (promo_applies && strcmp(items[i]->pid, sys->promo.B) == 0) {
            p_pcts[i] = sys->promo.P;
            is_discounted[i] = 1;
        }

        subtotals[i] = (prices[i] * items[i]->qty * p_pcts[i] + 50) / 100;
        TOTAL += subtotals[i];
    }

    /* Step 3: FIFO 庫存扣減與成本計算 */
    int COST = 0;
    for (int i = 0; i < item_cnt; i++) {
        Product *p = find_product(sys, items[i]->pid);
        int needed = items[i]->qty;
        Batch *b = p->batches_head;

        while (needed > 0 && b) {
            int take = (b->qty <= needed) ? b->qty : needed;
            b->qty -= take;
            needed -= take;
            COST += take * b->unit_cost;

            if (b->qty == 0) {
                p->batches_head = b->next;
                if (!p->batches_head) p->batches_tail = NULL;
                Batch *to_free = b;
                b = b->next;
                free(to_free);
            }
        }
    }

    /* Step 4: 滿額贈品發放 */
    int gifts_earned = TOTAL / 1000;
    int gifts_given = 0;
    int gifts_short = 0;
    int total_gift_cost = 0;

    typedef struct {
        char pid[16];
        int unit_cost;
    }GiftRecord;
    GiftRecord *given_gifts = NULL;
    int gift_cap = 0;

    for (int g = 0; g < gifts_earned; g++) {
        Product *best_p = NULL;
        int best_metric = 0;

        for (Product *p = sys->products_head; p; p = p->next) {
            if (p->price != -1 && p->batches_head != NULL) {
                Batch *b = p->batches_head;
                int metric = p->price - b->unit_cost;

                if (!best_p) {
                    best_p = p;
                    best_metric = metric;
                } else if (metric < best_metric) {
                    best_p = p;
                    best_metric = metric;
                } else if (metric == best_metric) {
                    if (strcmp(p->pid, best_p->pid) < 0) {
                        best_p = p;
                        best_metric = metric;
                    }
                }
            }
        }

        if (best_p) {
            Batch *b = best_p->batches_head;
            b->qty -= 1;
            if (gifts_given == gift_cap) {
                int new_cap = (gift_cap == 0) ? 16 : gift_cap * 2;
                GiftRecord *tmp = (GiftRecord *)realloc(given_gifts, (size_t)new_cap * sizeof(GiftRecord));
                if (!tmp) exit(1);
                given_gifts = tmp;
                gift_cap = new_cap;
            }
            strcpy(given_gifts[gifts_given].pid, best_p->pid);
            given_gifts[gifts_given].unit_cost = b->unit_cost;
            total_gift_cost += b->unit_cost;
            gifts_given++;

            if (b->qty == 0) {
                best_p->batches_head = b->next;
                if (!best_p->batches_head) best_p->batches_tail = NULL;
                free(b);
            }
        } else {
            gifts_short = gifts_earned - gifts_given;
            break;
        }
    }

    /* Step 5: 更新全域財務總計與輸出收據 */
    int PROFIT = TOTAL - COST - total_gift_cost;
    sys->revenue += TOTAL;
    sys->cogs += COST;
    sys->gift_cost += total_gift_cost;

    printf("RECEIPT %s\n", cid);
    for (int i = 0; i < item_cnt; i++) {
        if (is_discounted[i]) {
            printf("  %s x%d @%d *%d%% = %d\n", items[i]->pid, items[i]->qty, prices[i], p_pcts[i], subtotals[i]);
        } else {
            printf("  %s x%d @%d = %d\n", items[i]->pid, items[i]->qty, prices[i], subtotals[i]);
        }
    }
    printf("TOTAL %d\n", TOTAL);
    printf("COST %d\n", COST);

    if (gifts_given > 0) {
        for (int g = 0; g < gifts_given; g++) {
            printf("GIFT %s @%d\n", given_gifts[g].pid, given_gifts[g].unit_cost);
        }
        if (gifts_short > 0) {
            printf("GIFT_SHORT %d\n", gifts_short);
        }
    } else {
        printf("GIFT none\n");
        if (gifts_short > 0) {
            printf("GIFT_SHORT %d\n", gifts_short);
        }
    }
    printf("PROFIT %d\n", PROFIT);
    free(given_gifts);
    free(items);
    free_cart(c);
}

void cmd_query(StoreSystem *sys, const char *pid) {
    Product *p = find_product(sys, pid);
    if (!p) {
        printf("ERR NO_PRODUCT\n");
        return;
    }

    int stock = 0;
    for (Batch *b = p->batches_head; b; b = b->next) {
        stock += b->qty;
    }

    if (p->price == -1) {
        printf("QUERY %s %s price=none stock=%d\n", p->pid, p->name, stock);
    } else {
        printf("QUERY %s %s price=%d stock=%d\n", p->pid, p->name, p->price, stock);
    }

    for (Batch *b = p->batches_head; b; b = b->next) {
        if (b->qty > 0) {
            printf("  #%d qty=%d cost=%d\n", b->batch_id, b->qty, b->unit_cost);
        }
    }
}

void cmd_report(StoreSystem *sys) {
    printf("REPORT\n");
    for (Product *p = sys->products_head; p; p = p->next) {
        int stock = 0, val = 0;
        for (Batch *b = p->batches_head; b; b = b->next) {
            stock += b->qty;
            val += b->qty * b->unit_cost;
        }
        if (stock > 0) {
            printf("  %s stock=%d value=%d\n", p->pid, stock, val);
        }
    }
    int profit = sys->revenue - sys->cogs - sys->gift_cost;
    printf("REVENUE %d\nCOGS %d\nGIFTCOST %d\nPROFIT %d\n",
           sys->revenue, sys->cogs, sys->gift_cost, profit);
}

int cmd_save(StoreSystem *sys, const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        printf("ERR FILE_OPEN\n");
        return 0;
    }

    fprintf(fp, "NEXT_BATCH %d\n", sys->next_batch_id);

    int p_cnt = 0;
    for (Product *p = sys->products_head; p; p = p->next) p_cnt++;
    fprintf(fp, "PRODUCTS %d\n", p_cnt);
    for (Product *p = sys->products_head; p; p = p->next) {
        fprintf(fp, "%s %d\n%s\n", p->pid, p->price, p->name);
    }

    if (sys->promo.active) {
        fprintf(fp, "PROMO 1\n%s %d %s %d\n",
                sys->promo.A, sys->promo.N, sys->promo.B, sys->promo.P);
    } else {
        fprintf(fp, "PROMO 0\n");
    }

    fprintf(fp, "TOTALS %d %d %d\n", sys->revenue, sys->cogs, sys->gift_cost);

    int b_cnt = 0;
    for (Product *p = sys->products_head; p; p = p->next) {
        for (Batch *b = p->batches_head; b; b = b->next) {
            if (b->qty > 0) b_cnt++;
        }
    }
    fprintf(fp, "BATCHES %d\n", b_cnt);
    for (Product *p = sys->products_head; p; p = p->next) {
        for (Batch *b = p->batches_head; b; b = b->next) {
            if (b->qty > 0) {
                fprintf(fp, "%s %d %d %d\n", p->pid, b->batch_id, b->qty, b->unit_cost);
            }
        }
    }

    fclose(fp);
    printf("OK SAVE\n");
    return 1;
}

int cmd_load(StoreSystem *sys, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        printf("ERR FILE_OPEN\n");
        return 0;
    }

    char line[256];

    /* 1. NEXT_BATCH */
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); printf("ERR FILE_OPEN\n"); return 0; }
    int new_next_batch = 1;
    if (sscanf(line, "NEXT_BATCH %d", &new_next_batch) != 1) { fclose(fp); printf("ERR FILE_OPEN\n"); return 0; }

    /* 2. PRODUCTS */
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); printf("ERR FILE_OPEN\n"); return 0; }
    int p_cnt = 0;
    if (sscanf(line, "PRODUCTS %d", &p_cnt) != 1) { fclose(fp); printf("ERR FILE_OPEN\n"); return 0; }

    Product *temp_products_head = NULL;

    for (int i = 0; i < p_cnt; i++) {
        char pid[16] = {0};
        int price = -1;
        if (!fgets(line, sizeof(line), fp)) { fclose(fp); free_product_list(temp_products_head); printf("ERR FILE_OPEN\n"); return 0; }
        sscanf(line, "%15s %d", pid, &price);

        char name[32] = {0};
        if (!fgets(line, sizeof(line), fp)) { fclose(fp); free_product_list(temp_products_head); printf("ERR FILE_OPEN\n"); return 0; }
        line[strcspn(line, "\r\n")] = '\0';
        strcpy(name, line);

        Product *p = (Product*)calloc(1, sizeof(Product));
        strcpy(p->pid, pid);
        strcpy(p->name, name);
        p->price = price;

        /* 依 ASCII 順序插入 Product 串列 */
        Product **pp = &temp_products_head;
        while (*pp && strcmp((*pp)->pid, pid) < 0) {
            pp = &(*pp)->next;
        }
        p->next = *pp;
        *pp = p;
    }

    /* 3. PROMO */
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); free_product_list(temp_products_head); printf("ERR FILE_OPEN\n"); return 0; }
    int promo_cnt = 0;
    sscanf(line, "PROMO %d", &promo_cnt);
    Promo temp_promo;
    memset(&temp_promo, 0, sizeof(temp_promo));
    if (promo_cnt == 1) {
        if (!fgets(line, sizeof(line), fp)) { fclose(fp); free_product_list(temp_products_head); printf("ERR FILE_OPEN\n"); return 0; }
        temp_promo.active = 1;
        sscanf(line, "%15s %d %15s %d", temp_promo.A, &temp_promo.N, temp_promo.B, &temp_promo.P);
    }

    /* 4. TOTALS */
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); free_product_list(temp_products_head); printf("ERR FILE_OPEN\n"); return 0; }
    int new_rev = 0, new_cogs = 0, new_gift = 0;
    sscanf(line, "TOTALS %d %d %d", &new_rev, &new_cogs, &new_gift);

    /* 5. BATCHES */
    if (!fgets(line, sizeof(line), fp)) { fclose(fp); free_product_list(temp_products_head); printf("ERR FILE_OPEN\n"); return 0; }
    int b_cnt = 0;
    sscanf(line, "BATCHES %d", &b_cnt);

    for (int i = 0; i < b_cnt; i++) {
        if (!fgets(line, sizeof(line), fp)) { fclose(fp); free_product_list(temp_products_head); printf("ERR FILE_OPEN\n"); return 0; }
        char b_pid[16] = {0};
        int b_id = 0, b_qty = 0, b_cost = 0;
        sscanf(line, "%15s %d %d %d", b_pid, &b_id, &b_qty, &b_cost);

        /* 尋找對應 Product */
        Product *p = temp_products_head;
        while (p && strcmp(p->pid, b_pid) != 0) p = p->next;
        if (p) {
            Batch *b = (Batch*)calloc(1, sizeof(Batch));
            b->batch_id = b_id;
            b->qty = b_qty;
            b->unit_cost = b_cost;
            if (!p->batches_tail) {
                p->batches_head = p->batches_tail = b;
            } else {
                p->batches_tail->next = b;
                p->batches_tail = b;
            }
        }
    }

    fclose(fp);

    /* 成功載入，更新系統狀態並關閉所有購物車 */
    free_system(sys);
    init_system(sys);

    sys->next_batch_id = new_next_batch;
    sys->products_head = temp_products_head;
    sys->promo = temp_promo;
    sys->revenue = new_rev;
    sys->cogs = new_cogs;
    sys->gift_cost = new_gift;

    printf("OK LOAD\n");
    return 1;
}