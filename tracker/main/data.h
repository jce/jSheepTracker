#ifndef HAVE_DATA_H
#define HAVE_DATA_H

#include <sys/time.h>
#include <stdint.h>

#define DATA_LEN (2 * 60 * 60) // Data length is 2 hours

typedef struct 
{
    uint64_t tv;
    int16_t mag_x, mag_y, mag_z;
    int16_t acc_x, acc_y, acc_z;
    int16_t rot_x, rot_y, rot_z;
    uint16_t ubat, adc_bat;
    int16_t temp;   
} meas_data_s;

bool data_add(const meas_data_s*);
bool data_peek(meas_data_s*,  uint32_t);
bool data_pop_front(uint32_t);
size_t data_size(void);



#endif // HAVE_DATA_H