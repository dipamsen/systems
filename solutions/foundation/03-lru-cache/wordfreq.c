#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <string.h>
#include <ctype.h>

#define BASE_MALLOC_SIZE 32
#define DEFAULT_BUCKETS 8

struct entry {
    char *word;
    size_t count;
    struct entry *next;
};

struct table {
    struct entry **buckets; // all nodes on heap
    size_t num_buckets;
    size_t len;
};

uint64_t hash(const char *key) {
    uint64_t h = 5381;
    size_t len = strlen(key);
    for (size_t i = 0; i < len; i++) {
        h = h * 33 + (unsigned char) key[i];
    }
    return h;
}

struct entry *create_entry(char *key, size_t count) {
    struct entry *ptr = malloc(sizeof(struct entry));
    ptr->word = key;
    ptr->count = count;
    ptr->next = NULL;
    return ptr;
}

struct table create_table(void) {
    struct table t;
    t.buckets = calloc(DEFAULT_BUCKETS, sizeof(struct entry *));
    t.num_buckets = DEFAULT_BUCKETS;
    t.len = 0;
    return t;
}

void rehash(struct table *t) {
    size_t new_cap = 2 * t->num_buckets;
    struct entry **new_buckets = calloc(new_cap, sizeof(struct entry *));

    for (size_t i = 0; i < t->num_buckets; i++) {
        struct entry *curr = t->buckets[i];
        while (curr != NULL) {
            struct entry *next = curr->next;
            size_t h = hash(curr->word) % new_cap;
            curr->next = new_buckets[h];
            new_buckets[h] = curr;
            curr = next;
        }
    }

    free(t->buckets);
    t->buckets = new_buckets;
    t->num_buckets = new_cap;
}

void increment_count(const char *key, struct table *t) {
    size_t h = hash(key) % t->num_buckets;
    struct entry *prev = NULL;
    struct entry *curr = t->buckets[h];
    while (curr != NULL) {
        if (!strcmp(curr->word, key)) break;
        prev = curr;
        curr = curr->next;
    }

    if (curr == NULL) {
        struct entry *new_entry = create_entry(strdup(key), 1);
        if (prev == NULL) t->buckets[h] = new_entry;
        else prev->next = new_entry;
        t->len++;

        if (t->len * 4 > t->num_buckets * 3) {
            rehash(t);
        }
    } else {
        curr->count++;
    }
}

void foreach(const struct table *t, void (*handler)(const char *word, size_t count, void *ctx), void *ctx) {
    for (size_t i = 0; i < t->num_buckets; i++) {
        struct entry *curr = t->buckets[i];
        while (curr != NULL) {
            handler(curr->word, curr->count, ctx);
            curr = curr->next;
        }
    }
}

void destroy_table(struct table *t) {
    for (size_t i = 0; i < t->num_buckets; i++) {
        struct entry *curr = t->buckets[i];
        while (curr != NULL) {
            struct entry *next = curr->next;
            free(curr->word);
            free(curr);
            curr = next;
        }
    }

    free(t->buckets);
}

void print_word_count(const char *word, size_t count, void *ctx) {
    (void)ctx;
    printf("%s %zu\n", word, count);
}

void count_distinct(const char *word, size_t count, void *ctx) {
    (void)word;
    (void)count;
    size_t *distinct = (size_t *) ctx;
    (*distinct)++;
}

int main(void) {
    struct table ht = create_table();

    int ch;
    char *buf = malloc(BASE_MALLOC_SIZE);
    int len = 0;
    int cap = BASE_MALLOC_SIZE;
    while ((ch = getchar()) != EOF) {
        if (isspace(ch)) {
            if (len > 0) {
                buf[len] = '\0';
                increment_count(buf, &ht);
                len = 0;
            }
        } else {
            if (len + 1 >= cap) {
                buf = realloc(buf, 2 * cap);
                cap *= 2;
            }
            buf[len] = ch;
            len++;
        }
    }
    if (len > 0) {
        buf[len] = '\0';
        increment_count(buf, &ht);
        len = 0;
    }

    size_t distinct_count = 0;
    foreach(&ht, print_word_count, NULL);
    foreach(&ht, count_distinct, &distinct_count);

    printf("Distinct: %zu\n", distinct_count);

    free(buf);
    destroy_table(&ht);
}