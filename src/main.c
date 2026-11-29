#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include"esp_log.h"
#include"dht11.h"
#define DHT11_PIN GPIO_NUM_4
static const char *TAG="MAIN";

void app_main(void) {
    gpio_reset_pin(DHT11_PIN);  //domyślne ustawienie pinu
    gpio_set_pull_mode(DHT11_PIN,GPIO_FLOATING); //wyłącz pullup
    dht11_reading_t reading = {0}; //zmienna do której zpisujuemy odczyt
    while (1) {
        esp_err_t err = dht11_read(DHT11_PIN,&reading); //wywołanie funkcji odczytu
        if (err == ESP_OK) {
            ESP_LOGI(TAG,"Temperatura: %d C | Wilgotnosc: %d %%",reading.temperature,reading.humidity);
        }
        else {
            ESP_LOGE(TAG,"Blad: %s",esp_err_to_name(err));
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}