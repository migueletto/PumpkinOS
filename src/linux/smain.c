#include "sys.h"
#include "script.h"
#include "main.h"
#include "disk.h"
#include "vfs.h"
#include "vfslocal.h"
#include "debug.h"

static void callback(int pe, void *data);
extern void malloc_init(void);
extern int libos_app_init(int pe);
extern int libos_start(int pe);
extern int liblsdl2_init(int pe, script_ref_t obj);
extern int liblsdl2_load(void);
extern int liblsdl2_unload(void);

int main(void) {
  int r;
  char *argv[5];

  argv[0] = "pit";
  argv[1] = "-s";
  argv[2] = "none";
  argv[3] = "dummy";
  argv[4] = NULL;

  debug_setsyslevel(NULL, 1);
  malloc_init();
  disk_init();

  r = pit_main(4, argv, callback, NULL);
  liblsdl2_unload();

  return r;
}

static void callback(int pe, void *data) {
  liblsdl2_load();
  liblsdl2_init(0, 0);
  vfs_local_mount("./vfs/", "/");
  libos_app_init(0);
  libos_start(0);
}
