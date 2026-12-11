#include "driver/i2c_master.h"
#include "i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

#define SDA 6   // ← LP-I2C-pinnen!
#define SCL 7

#define ADDR_LSM6DSOX       0x6A
#define ADDR_LIS3MDL        0x1C
i2c_master_bus_handle_t     bus;
i2c_master_dev_handle_t     imu;   // LSM6DSOX  @ 0x6A
i2c_master_dev_handle_t     mag;   // LIS3MDL  @ 0x1C
#define IMU_WHO_AM_I_R      0x0F
#define IMU_WHO_AM_I_VAL    0x6C
#define MAG_WHO_AM_I_R      0x0F
#define MAG_WHO_AM_I_VAL    0x3D 
#define I2C_MASTER_TIMEOUT_MS   100

#define MAG_CTRL_REG1       0x20
#define MAG_CTRL_REG2       0x21
#define MAG_CTRL_REG3       0x22
#define MAG_CTRL_REG4       0x23
#define MAG_CTRL_REG5       0x24

#define MAG_OUT_X_L         0x28
#define MAG_OUT_X_H         0x29
#define MAG_OUT_Y_L         0x2A
#define MAG_OUT_Y_H         0x2B
#define MAG_OUT_Z_L         0x2C
#define MAG_OUT_Z_H         0x2D
#define MAG_OUT_TEMP_L      0x2E
#define MAG_OUT_TEMP_H      0x2F

void i2c_init()
{
    i2c_master_bus_config_t bc = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = (gpio_num_t)SDA,
        .scl_io_num = (gpio_num_t)SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags = { .allow_pd = false },
    };    
    esp_err_t rv = i2c_new_master_bus(&bc, &bus);
    i2c_device_config_t dc = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = ADDR_LSM6DSOX,
        .scl_speed_hz = 400000,
    };
    if (rv != ESP_OK)
        return;
    esp_err_t rimu = i2c_master_bus_add_device(bus, &dc, &imu);
    dc.device_address = ADDR_LIS3MDL;
    esp_err_t rmag = i2c_master_bus_add_device(bus, &dc, &mag);
    if (rimu != ESP_OK || rmag != ESP_OK)
    {
        ESP_LOGE("i2c", "One or two node configurations failed.");
        return;
    }
    uint8_t val = 0;
    uint8_t reg = IMU_WHO_AM_I_R;
    rv = i2c_master_transmit_receive(imu, &reg, 1, &val, 1, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
    if (rv != ESP_OK)
    {
        ESP_LOGE("i2c", "LSM6DSOX communication failed.");
        return;
    }
    if (val != IMU_WHO_AM_I_VAL)
    {
        ESP_LOGE("i2c", "LSM6DSOX WHO_AM_I mismatch.");
        return;
    }
    val = 0;
    reg = MAG_WHO_AM_I_R;
    rv = i2c_master_transmit_receive(mag, &reg, 1, &val, 1, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
     if (rv != ESP_OK)
    {
        ESP_LOGE("i2c", "LIS3MDL communication failed.");
        return;
    }
    if (val != MAG_WHO_AM_I_VAL)
    {
        ESP_LOGE("i2c", "LIS3MDL WHO_AM_I mismatch.");
        return;
    }
    ESP_LOGI("i2c", "I2C init succesful.");

    // Configuring the MAG sensor
    uint8_t msg[2];
    msg[0] = MAG_CTRL_REG1;
    msg[1] = 0b11100100;   // TEMP_EN, ultrahigh-performance mode, 1.25Hz conversion rate.
    i2c_master_transmit(mag, msg, 2, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
    msg[0] = MAG_CTRL_REG2;
    msg[1] = 0b00000000;    // Full scale is +/- 4 Gauss, most sensitive scale,
    i2c_master_transmit(mag, msg, 2, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
    msg[0] = MAG_CTRL_REG4;
    msg[1] = 0b00001100;    // ultrahigh-performance mode for axis Z as well.
    i2c_master_transmit(mag, msg, 2, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
    msg[0] = MAG_CTRL_REG5;
    msg[1] = 0b01000000;    // Block data update when reading.
    i2c_master_transmit(mag, msg, 2, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
    msg[0] = MAG_CTRL_REG3;
    msg[1] = 0b00000000;    // Continuous conversion mode. Starts conversions.
    i2c_master_transmit(mag, msg, 2, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
    // Should delay a second untill reading out the sensor value.
}

void i2c_deinit(void)
{
    i2c_master_bus_rm_device(imu);
    i2c_master_bus_rm_device(mag);
    i2c_del_master_bus(bus);
}

void i2c_read(meas_data_s *d)
{
    uint8_t req[1], resp[6];
    req[0] = MAG_OUT_X_L | 0x80;    // 0x80 for auto increment!
    esp_err_t rv = i2c_master_transmit_receive(mag, req, 1, resp, 6, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
    if (rv != ESP_OK)
    {
        ESP_LOGE("i2c", "LIS3MDL communication failed.");
        return;
    }
    d->mag_x = (int16_t)((uint16_t)resp[0] | ((uint16_t)resp[1] << 8));
    d->mag_y = (int16_t)((uint16_t)resp[2] | ((uint16_t)resp[3] << 8));
    d->mag_z = (int16_t)((uint16_t)resp[4] | ((uint16_t)resp[5] << 8));

    // Somehow just reading 8 chars does not work, i get an mag_x value at the temperature's
    // expected location. Workaround: New read for just temperature.
    req[0] = MAG_OUT_TEMP_L | 0x80;    // 0x80 for auto increment!
    rv = i2c_master_transmit_receive(mag, req, 1, resp, 2, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
    if (rv != ESP_OK)
    {
        ESP_LOGE("i2c", "LIS3MDL communication failed.");
        return;
    }   
    d->temp = (int16_t)((uint16_t)resp[0] | ((uint16_t)resp[1] << 8));
}





