#include "sys.h"
#include "plist.h"
#include "debug.h"
#include "xalloc.h"

node_t *plist_new(void) {
  node_t *list;
  list = xcalloc(1, sizeof(node_t));
  return list;
}

node_t *plist_add(node_t *list, void *element) {
  node_t *node = xcalloc(1, sizeof(node_t));
  if (node == NULL) {
    return NULL;
  }

  node->element = element;
  node->next = list->next;
  node->prev = list;

  if (node->next) {
    node->next->prev = node;
  }
  list->next = node;

  return node;
}

void plist_append(node_t *list, void *element) {
  node_t *node, *prev;

  for (node = plist_next(list), prev = NULL; node; prev = node, node = plist_next(node));

  if (prev) {
    plist_add(prev, element);
  } else {
    plist_add(list, element);
  }
}

node_t *plist_remove(node_t *list, node_t *node) {
  node_t *r = NULL;

  if (list && node) {
    if (node->next) {
      node->next->prev = node->prev;
    }
    if (node->prev) {
      node->prev->next = node->next;
    }
    r = node->next;
    xfree(node);
  }

  return r;
}

node_t *plist_next(node_t *list) {
  return list->next;
}

void *plist_element(node_t *list) {
  return list->element;
}

void **plist_array(node_t *list) {
  node_t *node;
  void **array;
  int n;

  for (n = 0, node = plist_next(list); node; node = plist_next(node), n++);
  if (n == 0) return NULL;

  if ((array = xcalloc(n+1, sizeof(void *))) == NULL) {
    return NULL;
  }

  for (n = 0, node = plist_next(list); node; node = plist_next(node), n++) {
    array[n] = plist_element(node);
  }

  return array;
}

int plist_empty(node_t *list) {
  return list->next == NULL;
}
