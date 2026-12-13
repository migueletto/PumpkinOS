#include "sys.h"

#if defined(BUILTIN_ALLOC)

#include "custom_malloc.h"

#define HEAP_SIZE 256 * 1024 * 1024
//#define HEAP_SIZE 1024 * 1024
static uint8_t heap_buffer[HEAP_SIZE];
static HEAP_INFO_t heap;

void malloc_init(void) {
  sys_memset(&heap, 0, sizeof(HEAP_INFO_t));
  heap.pHeap = heap_buffer;
  heap.heapSize = HEAP_SIZE;
  heap.align = 4;
  CustomMallocInit(&heap);
}

void *sys_malloc(sys_size_t size) {
  return CustomMalloc(&heap, (uint32_t)size);
}

void sys_free(void *ptr) {
  CustomFree(&heap, ptr);
}

void *sys_calloc(sys_size_t nmemb, sys_size_t size) {
  void *p = sys_malloc(nmemb * size);
  sys_memset(p, 0, nmemb * size);
  return p;
}

void *sys_realloc(void *ptr, sys_size_t size) {
  uint32_t oldSize;
  void *p = NULL;

  if (ptr) {
    p = CustomMalloc(&heap, size);
    if (p) {
      oldSize = CustomBlockSize(&heap, ptr);
      sys_memcpy(p, ptr, size < oldSize ? size : oldSize);
    }
    CustomFree(&heap, ptr);
  }

  return p;
}

#else

#include <stdlib.h>

void *sys_malloc(sys_size_t size) {
  void *p = malloc(size);
  if (p) sys_memset(p, 0, size);
  return p;
}

void sys_free(void *ptr) {
  free(ptr);
}

void *sys_calloc(sys_size_t nmemb, sys_size_t size) {
  return calloc(nmemb, size);
}

void *sys_realloc(void *ptr, sys_size_t size) {
  return realloc(ptr, size);
}
#endif
