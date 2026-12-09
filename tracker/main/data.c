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


#define DATA_LEN (2 * 60 * 60) // Data length is 1 hours
static meas_data_s data[DATA_LEN] = {0};
int32_t data_write = 0, data_read = 0;
static portMUX_TYPE buf_mux = portMUX_INITIALIZER_UNLOCKED;

void add_data(const meas_data_s *d)
{
    data[data_write] = *d;
    data_write++;
    if (data_write >= DATA_LEN)
        data_write = 0;
    // Increase the read pointer if applicable. This way the circular buffer contains always
    // the most recent data.
    if (data_write == data_read)
    {
        portENTER_CRITICAL(&buf_mux);
        data_read++;
        if (data_read >= DATA_LEN)
            data_read = 0;
        portEXIT_CRITICAL(&buf_mux);
    }
}

bool get_data(meas_data_s *d)
{
    // Liberates some measurement data. (read and erase from buffer).
    // Returns true if data was available.
    portENTER_CRITICAL(&buf_mux);
    if (data_read == data_write)
    {
        portEXIT_CRITICAL(&buf_mux);
        return false;
    }
    *d = data[data_read];
    data_read++;
    if (data_read >= DATA_LEN)
        data_read = 0;
    portEXIT_CRITICAL(&buf_mux);
    return true;
}            

size_t data_size()
{
    if (data_read > data_write)
        return DATA_LEN + data_write - data_read;
    return data_write - data_read;
}                     


