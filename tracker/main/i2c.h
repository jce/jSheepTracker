#ifndef HAVE_I2C_H
#define HAVE_I2C_H

#include "data.h"

void i2c_init_peripherals(void);
void i2c_deinit(void);
void i2c_read(meas_data_s*);


#endif // HAVE_I2C_H