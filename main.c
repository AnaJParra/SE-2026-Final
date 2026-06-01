/* Punto 3 */

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/spi_master.h"

#define PIN_MOSI 23
#define PIN_MISO 19
#define PIN_CLK 18
#define PIN_CS 5

spi_device_handle_t spi_handle; 

void mcp4132_write_register(uint8_t address, uint8_t data){
    uint8_t buffer[2];
    buffer[0] = address;
    buffer[1] = data;

    spi_transaction_t t = {
        .length = 16,
        .tx_buffer = buffer,
        .rx_buffer = NULL
    };
    spi_device_transmit(spi_handle, &t);
} 

void mcp4132_read_register(uint8_t address, uint8_t *data){
    uint8_t buffer[2];
    buffer[0] = address;
    buffer[1] = data;

    spi_transaction_t t = {
        .length = 16,
        .tx_buffer = buffer,
        .rx_buffer = NULL
    };
    spi_device_transmit(spi_handle, &t);
}

void app_main() {
    spi_bus_config_t spi_bus_init = {
        .mosi_io_num = PIN_MOSI,
        .miso_io_num = PIN_MISO,
        .sclk_io_num = PIN_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1
    };

    spi_bus_initialize(SPI2_HOST, &spi_bus_init, SPI_DMA_CH_AUTO);

    spi_device_interface_config_t spi_device_config = {
        .clock_speed_hz = 1000000,
        .mode = 0,
        .spics_io_num = PIN_CS,
        .queue_size = 1,
    };

    spi_bus_add_device(SPI2_HOST, &spi_device_config, &spi_handle);


}

/*Punto 4*/
void mcp4132_set_wiper(uint8_t value) {
    mcp4132_write_register(0x00, value);

    if (value > 128 || value < 0) {
        printf("Valor fuera de rango. Debe estar entre 0 y 128.\n");
    }
} 

/*Punto 5*/

#include "esp_adc/adc_oneshot.h"
#include "driver/timer.h"
#include "driver/ledc.h"

#define POT_ADC_CHANNEL ADC_CHANNEL_6
#define TIMER_GROUP TIMER_GROUP_0
#define TIMER_IDX TIMER_0
#define TIMER_DIVIDER 80
#define SAMPLE_FREQ_HZ 1000
#define TIMER_ALARM_US (1000000 / SAMPLE_FREQ_HZ)
#define LEDC_TIMER_NUM LEDC_TIMER_0
#define LEDC_CHANNEL_NUM LEDC_CHANNEL_0
#define LEDC_FREQ_HZ 5000
#define LEDC_RESOLUTION LEDC_TIMER_12_BIT

static adc_oneshot_unit_handle_t adc_handle;
static volatile bool sample_ready = false;

static bool IRAM_ATTR timer_callback(void*args){
    sample_ready = true;
    return false;
}

void app_main(void){
    adc_oneshot_unit_init_cfg_t adc_init_cfg = {
        .unit_id = ADC_UNIT_1,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    adc_oneshot_unit_init(&adc_init_cfg, &adc_handle);

    adc_oneshot_chan_cfg_t adc_chan_cfg = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,

    };
    adc_oneshot_config_channel(adc_handle, POT_ADC_CHANNEL, &adc_chan_cfg);
    
    timer_config_t timer_config = {
        .clk_src = TIMER_SRC_CLK_DEFAULT,
        .divider = TIMER_DIVIDER,
        .counter_dir = TIMER_COUNT_UP,
        .counter_en = TIMER_PAUSE,
        .alarm_en = TIMER_ALARM_EN,
        .auto_reload = true,
    };
    timer_init(TIMER_GROUP, TIMER_IDX, &timer_config);
    timer_set_alarm_value(TIMER_GROUP, TIMER_IDX, TIMER_ALARM_US);
    timer_set_counter_value(TIMER_GROUP, TIMER_IDX, 0);
    timer_enable_intr(TIMER_GROUP, TIMER_IDX);
    timer_isr_register(TIMER_GROUP, TIMER_IDX, timer_callback, NULL, ESP_INTR_FLAG_IRAM, NULL);
    timer_start(TIMER_GROUP, TIMER_IDX);

    ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = LEDC_FREQ_HZ,
        .duty_resolution = LEDC_RESOLUTION,
        .clk_cfg = LEDC_AUTO_CLK,

    };
    ledc_timer_config(&ledc_timer);

    ledc_channel_config_t ledc_channel = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .intr_type = LEDC_INTR_DISABLE,
        .gpio_num = 4,
        .duty = 0,
        .hpoint = 0,
    };
    ledc_channel_config(&ledc_channel);

    int adc_raw = 0;

    while (1) {
        if (sample_ready) {
            adc_oneshot_read(adc_handle, POT_ADC_CHANNEL, &adc_raw);
            sample_ready = false;

            uint32_t duty = (adc_raw * ((1 << LEDC_RESOLUTION) - 1)) / 4095;
            ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
        }
    }
}