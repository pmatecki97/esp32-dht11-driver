#ifndef DHT11_H
#include<driver/gpio.h>
#include<esp_err.h>
typedef struct {
    uint8_t temperature;
    uint8_t humidity;
}dht11_reading_t;
esp_err_t dht11_read(gpio_num_t pin, dht11_reading_t *out);
#define DHT11_H
#endif