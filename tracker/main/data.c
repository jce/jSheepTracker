#include <stdio.h>
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "freertos/event_groups.h"
#include "esp_timer.h"
#include "data.h"

static meas_data_s data[DATA_LEN] = {0};
static int32_t data_write = 0, data_read = 0;

// Add data to the back of the buffer. 
// Returns: Data fits in buffer.
bool data_add(const meas_data_s *d)
{
    uint32_t read = __atomic_load_n(&data_read, __ATOMIC_RELAXED);
    uint32_t write = __atomic_load_n(&data_write, __ATOMIC_RELAXED);

    uint32_t next = write + 1;
    if (next >= DATA_LEN)
        next = 0;

    if (next == read)
        return false;

    data[write] = *d;
    __atomic_store_n(&data_write, next, __ATOMIC_RELEASE);
    return true;
}

// Look at data in the buffer without removing.
// Returns: Data exists in buffer.
bool data_peek(meas_data_s *d,  uint32_t offset)
{
    uint32_t read  = __atomic_load_n(&data_read,  __ATOMIC_RELAXED);
    uint32_t write = __atomic_load_n(&data_write, __ATOMIC_ACQUIRE);

    if (read <= write)
        if (read + offset >= write)
            return false;
    if (read > write)
        if (read + offset >= write + DATA_LEN)
            return false;

    uint32_t data_nr = read + offset;
    while (data_nr >= DATA_LEN)
        data_nr -= DATA_LEN;
    *d = data[data_nr];

    return true;
}            

// Removes datapoints from the front of the buffer.
// Only performs as requested or none at all.
// (If less data points are present in the buffer)
// Returns success.
bool data_pop_front(uint32_t num)
{
    uint32_t read  = __atomic_load_n(&data_read,  __ATOMIC_RELAXED);
    uint32_t write = __atomic_load_n(&data_write, __ATOMIC_RELAXED);

    if (read <= write)
        if (read + num > write)
            return false;
    if (read > write)
        if (read + num > write + DATA_LEN)
            return false;

    read += num;
    while (read >= DATA_LEN)
        read -= DATA_LEN;
   __atomic_store_n(&data_read, read, __ATOMIC_RELEASE);

    return true;
}

size_t data_size()
{
    uint32_t write = __atomic_load_n(&data_write, __ATOMIC_ACQUIRE);
    uint32_t read  = __atomic_load_n(&data_read,  __ATOMIC_RELAXED);
    if (read > write)
        return DATA_LEN + write - read;
    return write - read;
}                     


