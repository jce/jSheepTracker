#ifndef HAVE_VBAT_H
#define HAVE_VBAT_H

#include <stdint.h>

void vbat_init();
void vbat_deinit();
uint32_t get_vbat_mv();

#endif // HAVE_VBAT_H