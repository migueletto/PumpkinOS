#ifndef PIT_LIST_H
#define PIT_LIST_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct node {
  void *element;
  struct node *next;
  struct node *prev;
} node_t;

node_t *plist_new(void);

node_t *plist_add(node_t *list, void *element);

void plist_append(node_t *list, void *element);

node_t *plist_remove(node_t *list, node_t *node);

node_t *plist_next(node_t *list);

void *lpist_element(node_t *list);

void **plist_array(node_t *list);

int plist_empty(node_t *list);

#ifdef __cplusplus
}
#endif

#endif
