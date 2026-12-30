#include <stdio.h>
#include <string.h>
#include <stdlib.h>

struct link {
    struct link *prev, *next;
};

struct list {
    struct link *head;
    struct link *tail;
};

struct track {
    struct link link;
    char name[48];
};

struct list init(void) {
    struct list lst;
    lst.head = NULL;
    lst.tail = NULL;
    return lst;
}

void push_front(struct list *lst, struct link *link) {
    link->prev = NULL;
    link->next = lst->head;
    if (lst->head != NULL) lst->head->prev = link;
    lst->head = link;
    if (lst->tail == NULL) lst->tail = link;
}

void remove_node(struct list *lst, struct link *link) {
    struct link *prev = link->prev;
    struct link *next = link->next;
    if (prev != NULL) prev->next = next;
    if (next != NULL) next->prev = prev;

    if (lst->head == link) lst->head = next;
    if (lst->tail == link) lst->tail = prev;

    link->prev = link->next = NULL;
}

void move_to_front(struct list *lst, struct link *link) {
    if (lst->head == link) return;
    remove_node(lst, link);
    push_front(lst, link);
}

struct track *create_track(const char *name) {
    struct track *ptr = malloc(sizeof(struct track));
    strncpy(ptr->name, name, 48);
    ptr->link.next = ptr->link.prev = NULL;
    return ptr;
}

void destroy(struct list *lst) {
    struct track *curr = (struct track *) lst->head;
    while (curr != NULL) {
        struct link *next = curr->link.next;
        free(curr);
        curr = (struct track *) next;
    }
}

int main(void) {

    struct track *a = create_track("A");
    struct track *b = create_track("B");
    struct track *c = create_track("C");


    struct list lst = init();
    push_front(&lst, (struct link *) c);
    push_front(&lst, (struct link *) b);
    push_front(&lst, (struct link *) a);

    struct track *curr = (struct track *) lst.head;
    while (curr != NULL) {
        printf("%s ", curr->name);
        curr = (struct track *) curr->link.next;
    }
    printf("\n");

    move_to_front(&lst, (struct link *) c);

    curr = (struct track *) lst.head;
    while (curr != NULL) {
        printf("%s ", curr->name);
        curr = (struct track *) curr->link.next;
    }
    printf("\n");

    remove_node(&lst, (struct link *) a);

    curr = (struct track *) lst.head;
    while (curr != NULL) {
        printf("%s ", curr->name);
        curr = (struct track *) curr->link.next;
    }
    printf("\n");

    free(a);
    destroy(&lst);

}