#ifndef HAVE_DATA_H
#define HAVE_DATA_H

#include <sys/time.h>
#include <stdint.h>

typedef struct 
{
    uint64_t tv;
    int16_t mag_x, mag_y, mag_z;
    int16_t acc_x, acc_y, acc_z;
    int16_t rot_x, rot_y, rot_z;
    uint16_t ubat;    
} meas_data_s;

void add_data(const meas_data_s *);     // Deposits some measurement data.
bool get_data(meas_data_s*);            // Liberates some measurement data. (read and erase from buffer). Returns true if data was available.
size_t data_size();                     // Gets the data size in buffer.





#endif // HAVE_DATA_H