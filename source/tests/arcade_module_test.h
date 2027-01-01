/* arcade_module_test.h -- the time and memory of tests/arcade_module_test.c for the modules it takes in. GPL-3.0-or-later. */
#include <stdlib.h>
#include <unistd.h>
int t_usleep(unsigned us); void *t_calloc(size_t n, size_t s); void t_free(void *p);
void *t_calloc2(size_t n, size_t s); void t_free2(void *p);      /* the game's own */
struct arc_game; extern const struct arc_game arc_toy, arc_toy_song;
