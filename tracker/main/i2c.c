#include "driver/i2c_master.h"
#include "i2c.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

#define SDA 6   // LP-I2C-pins!
#define SCL 7   //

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

#define IMU_FIFO_CTRL1      0x07
#define IMU_FIFO_CTRL2      0x08
#define IMU_FIFO_CTRL3      0x09
#define IMU_FIFO_CTRL4      0x0A
#define IMU_CTRL1_XL        0x10
#define IMU_CTRL2_G         0x11
#define IMU_CTRL3_C         0x12
#define IMU_CTRL4_C         0x13
#define IMU_CTRL5_C         0x14
#define IMU_CTRL6_C         0x15
#define IMU_CTRL7_G         0x16
#define IMU_CTRL8_XL        0x17
#define IMU_CTRL9_XL        0x18
#define IMU_CTRL10_C        0x19
#define IMU_FIFO_STATUS1    0x3A
#define IMU_FIFO_STATUS2    0x3B
#define IMU_FIFO_DATA_OUT_TAG   0x78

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

void i2c_init_devices(void);
static bool is_init = false;

// Read write macro with error capture and return.
#define I2C_RW(DEV, REQ, REQS, RESP, RESPS)                                  \
do {                                                                        \
    esp_err_t rv = ESP_FAIL;                                                \
    for (int _i = 0; _i <= 3; _i++) {   /* 1 poging + 3 retries */           \
        rv = i2c_master_transmit_receive(DEV, REQ, REQS, RESP, RESPS,      \
                I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);                 \
        if (rv == ESP_OK) break;                                            \
        /*vTaskDelay(pdMS_TO_TICKS(1)); */ /* "even niet": de chip zn ademteug */ \
    }                                                                       \
    if (rv != ESP_OK) {                                                     \
        ESP_LOGE("i2c", " %s communication failed after 3 retries (%s), "    \
                 "reading %d bytes from 0x%02X",                             \
                 #DEV, esp_err_to_name(rv), (int)(RESPS), (REQ)[0]);        \
        return;                                                             \
    }                                                                       \
} while (0)

void i2c_init_peripherals()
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
    {
        ESP_LOGE("i2c", "Bus peripheral configuration failed.");
        return;
    }
    esp_err_t rimu = i2c_master_bus_add_device(bus, &dc, &imu);
    dc.device_address = ADDR_LIS3MDL;
    esp_err_t rmag = i2c_master_bus_add_device(bus, &dc, &mag);
    if (rimu != ESP_OK || rmag != ESP_OK)
    {
        ESP_LOGE("i2c", "One or two node configurations failed.");
        return;
    }
    ESP_LOGI("i2c", "Init hardware peripherals successful.");
    i2c_init_devices();
}

void i2c_init_devices()
{
    uint8_t val = 0;
    uint8_t reg = IMU_WHO_AM_I_R;
    esp_err_t rv = i2c_master_transmit_receive(imu, &reg, 1, &val, 1, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS);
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

#define CONF_IMU(X,Y) \
    { \
        uint8_t msg[2]; \
        msg[0] = X; \
        msg[1] = Y; \
        esp_err_t rv = i2c_master_transmit(imu, msg, 2, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS); \
        if (rv != ESP_OK) \
        { \
            ESP_LOGE("i2c", "ADDR_LSM6DSOX writing reg 0x%02X.", msg[0]); \
            return; \
        } \
    }

    CONF_IMU(IMU_CTRL3_C,       0b01000100); // BDU, Auto increment registers on read.   
    CONF_IMU(IMU_FIFO_CTRL1,    0b00000000);
    CONF_IMU(IMU_FIFO_CTRL2,    0b00000000);
    CONF_IMU(IMU_FIFO_CTRL4,    0b00010110); // Temperature FIFO rate 1.6 Hz, FIFO in continuous mode.
    CONF_IMU(IMU_CTRL4_C,       0b00000000);
    CONF_IMU(IMU_CTRL5_C,       0b00000000);
    CONF_IMU(IMU_CTRL6_C,       0b00000000); // High performance operating mode for accelerometer. Gyro LPF1 = 8.3 Hz.
    CONF_IMU(IMU_CTRL7_G,       0b01000000); // Gyro HPF active. 0.016 Hz
    CONF_IMU(IMU_CTRL8_XL,      0b00000000); // None of the fancy filtering functions.
    CONF_IMU(IMU_CTRL9_XL,      0b00000010); // None of the DEN things, disable MIPI I3C. Note that it is not clear that I2C keeps working...
    CONF_IMU(IMU_CTRL10_C,      0b00000000); // No timestamps
    CONF_IMU(IMU_CTRL1_XL,      0b00100000); // Accelerometer ODR 26 Hz, +/- 2G.
    CONF_IMU(IMU_CTRL2_G,       0b00100000); // Gyro ODR 26 Hz. Full scale = 250 degrees per second.
    CONF_IMU(IMU_FIFO_CTRL3,    0b00100010); // Both the acc and gyro have 26Hz sampling rate.

#define CONF_MAG(X,Y) \
    { \
        uint8_t msg[2]; \
        msg[0] = X; \
        msg[1] = Y; \
        esp_err_t rv = i2c_master_transmit(mag, msg, 2, I2C_MASTER_TIMEOUT_MS / portTICK_PERIOD_MS); \
        if (rv != ESP_OK) \
        { \
            ESP_LOGE("i2c", "LIS3MDL writing reg 0x%02X.", msg[0]); \
            return; \
        } \
    }

    CONF_MAG(MAG_CTRL_REG1,     0b11100100); // TEMP_EN, ultrahigh-performance mode, 1.25Hz conversion rate.
    CONF_MAG(MAG_CTRL_REG2,     0b00000000); // Full scale is +/- 4 Gauss, most sensitive scale,
    CONF_MAG(MAG_CTRL_REG4,     0b00001100); // ultrahigh-performance mode for axis Z as well.
    CONF_MAG(MAG_CTRL_REG5,     0b01000000); // Block data update when reading.
    CONF_MAG(MAG_CTRL_REG3,     0b00000000); // Continuous conversion mode. Starts conversions.

    ESP_LOGI("i2c", "Init devices succesful");
    is_init = true;
}

void i2c_deinit(void)
{
    i2c_master_bus_rm_device(imu);
    i2c_master_bus_rm_device(mag);
    i2c_del_master_bus(bus);
    is_init = false;
}

void i2c_read(meas_data_s *d)
{
    if (! is_init)
        i2c_init_devices();
    if (! is_init)
        return;

    is_init = false;    // Dont worry, just makes it false if any failure path is taken. The happy path turns it true again.
    uint8_t req[1], resp[7];
    // Reading the IMU
    req[0] = IMU_FIFO_STATUS1;
    I2C_RW(imu, req, 1, resp, 2);  
    uint16_t fifo_len = (uint16_t) resp[0] | ((uint16_t) (resp[1] & 0x03)) << 8;
    //ESP_LOGI("imu", "fifo len: %u", fifo_len);
    int32_t sum[7] = {0}, cnt[3] = {0}; // gyro 123, accel 123, temp
    req[0] = IMU_FIFO_DATA_OUT_TAG;
    while (fifo_len)
    {
        I2C_RW(imu, req, 1, resp, 7);
       switch((resp[0] & 0xF8) >> 3)
        {
            case 0x01:  // Gyroscope NC
                sum[0] += (int16_t)((uint16_t)resp[1] | ((uint16_t)resp[2] << 8));
                sum[1] += (int16_t)((uint16_t)resp[3] | ((uint16_t)resp[4] << 8));
                sum[2] += (int16_t)((uint16_t)resp[5] | ((uint16_t)resp[6] << 8));
                cnt[0] ++;
                //ESP_LOGI("imu", "got gyroscope record");
                break;
            case 0x02:  // Accelerometer NC
                sum[3] += (int16_t)((uint16_t)resp[1] | ((uint16_t)resp[2] << 8));
                sum[4] += (int16_t)((uint16_t)resp[3] | ((uint16_t)resp[4] << 8));
                sum[5] += (int16_t)((uint16_t)resp[5] | ((uint16_t)resp[6] << 8));
                cnt[1] ++;
                //ESP_LOGI("imu", "got accelerometer record");
                break;
            case 0x03:  // Temperature
                sum[6] += (int16_t)((uint16_t)resp[1] | ((uint16_t)resp[2] << 8));
                cnt[2] ++;            
                //ESP_LOGI("imu", "got temperature record");
                break;
            default:
                ESP_LOGE("imu", "got unknown record");
                break;
        }
        fifo_len--;
    }
    d->rot_x = sum[0] / cnt[0];
    d->rot_y = sum[1] / cnt[0];
    d->rot_z = sum[2] / cnt[0];
    d->acc_x = sum[3] / cnt[1];
    d->acc_y = sum[4] / cnt[1];
    d->acc_z = sum[5] / cnt[1];
    // Temperature? We have it from MAG as well. With same peculearities...
//*/

    // Reading the MAG
    req[0] = MAG_OUT_X_L | 0x80;    // 0x80 for auto increment!
    I2C_RW(mag, req, 1, resp, 6);
    d->mag_x = (int16_t)((uint16_t)resp[0] | ((uint16_t)resp[1] << 8));
    d->mag_y = (int16_t)((uint16_t)resp[2] | ((uint16_t)resp[3] << 8));
    d->mag_z = (int16_t)((uint16_t)resp[4] | ((uint16_t)resp[5] << 8));

    // Somehow just reading 8 chars does not work, i get an mag_x value at the temperature's
    // expected location. Workaround: New read for just temperature.
    req[0] = MAG_OUT_TEMP_L | 0x80;    // 0x80 for auto increment!
    I2C_RW(mag, req, 1, resp, 2);
    d->temp = (int16_t)((uint16_t)resp[0] | ((uint16_t)resp[1] << 8));
    is_init = true;
}





