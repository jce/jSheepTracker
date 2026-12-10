#ifndef HAVE_VBAT_H
#define HAVE_VBAT_H

#include <stdint.h>
#include "data.h"

void vbat_init();
void vbat_deinit();
void get_vbat_mv(meas_data_s *);

#endif // HAVE_VBAT_H