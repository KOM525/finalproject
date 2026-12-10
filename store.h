#ifndef STORE_H
#define STORE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 庫存批次節點 (FIFO 鏈結串列) */
typedef struct Batch {
    int batch_id;
    int qty;
    int unit_cost;
    struct Batch *next;
} Batch;

/* 商品節點 */
typedef struct Product {
    char pid[16];
    char name[32];
    int price;              /* 未定價時為 -1 */
    Batch *batches_head;
    Batch *batches_tail;
    struct Product *next;
} Product;

/* 購物車內商品項目 */
typedef struct CartItem {
    char pid[16];
    int qty;
    struct CartItem *next;
} CartItem;

/* 購物車節點 */
typedef struct Cart {
    char cid[16];
    CartItem *items_head;
    struct Cart *next;
} Cart;

/* 促銷活動狀態 */
typedef struct Promo {
    int active;
    char A[16];
    int N;
    char B[16];
    int P;
} Promo;

/* 系統全域狀態 */
typedef struct StoreSystem {
    int next_batch_id;
    int revenue;
    int cogs;
    int gift_cost;
    Product *products_head;
    Cart *carts_head;
    Promo promo;
} StoreSystem;

/* 函式宣告 */
void init_system(StoreSystem *sys);
void free_system(StoreSystem *sys);

int cmd_import(StoreSystem *sys, const char *filename);
int cmd_price(StoreSystem *sys, const char *pid, int price);
int cmd_promo(StoreSystem *sys, const char *A, int N, const char *B, int P);
int cmd_cart(StoreSystem *sys, const char *cid);
int cmd_add(StoreSystem *sys, const char *cid, const char *pid, int qty);
void cmd_checkout(StoreSystem *sys, const char *cid);
void cmd_query(StoreSystem *sys, const char *pid);
void cmd_report(StoreSystem *sys);
int cmd_save(StoreSystem *sys, const char *filename);
int cmd_load(StoreSystem *sys, const char *filename);

#endif