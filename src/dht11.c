#include"dht11.h"
#include<freertos/FreeRTOS.h>
#include"freertos/task.h"
#include<esp_rom_sys.h>
/*ZASADA DZIAŁANIA KOMUNIKACJI DHT11:
 *1.SYGNAŁ STARTOWY: Pin w trymie output przez min.18ms. To wybudza czujnik, następnie dajemy stan wysoki
 *na 20-40us po czym przełączamy tryb na intput.
 *2.POTWIERDZENIE GOTOWOŚCI Czujnik przesyła sygnał startu 0 przez 80us, 1 przez 80us i 0 przez 80us-to
 *oznacza start nadawania
 *3.TRANSMISJA 40 BITÓW DANYCH: Zaczynając od najstarszego bitu MSB każdy pojedynczy bit zaczyna sie od
 *50us stanu niskiego dział to jak separator. Nastepnie ustawiany jest stan wysoki prze z określony czas
 *(26-28 us oznacza 0, `70us oznacza 1). Wystarczy odczekać 40us po zboczu narastającym i odczytać wartość.
 *4.STRUKTURA DANYCH: data[0] -część całkowita wilgotności (%), data[1] - część ułamkowa wilgotności
 *(dla tego modułu zawsze 0), data[2] - część całkowita temperatury, data[3] - cześć ułamkowa temperatury
 *(dla tego modułu zawsze 0), data[4] - suma kontrolna (najmłodszy bajt sumy czterach poprzednich bajtów)
 */
/*Static powoduje że zmienna jest widoczna tylko w tym module
 *i istnieje w RAM do końca działania programu.
 *Ta zmienna powoduje, że utworzony jest zamek sprzętowo-programowy, którego zadaniem jest zsynchronizowanie
 *dostępu do krytycznego fragmentu kodu.*/
static portMUX_TYPE dht11_mux = portMUX_INITIALIZER_UNLOCKED;
/*
 *Funkcja wait_for_level zatrzymuje program w pętli do momentu, aż wybrany GPIO przyjmie oczekiwany stan logiczny
 */
static int wait_for_level(gpio_num_t pin, int expected_level,uint32_t timeout) {
    uint32_t elapsed =0;
    while (gpio_get_level(pin)!=expected_level) { //dopuki stan na pinie jest inny niż oczekiwany
        if (elapsed >= timeout) { //jeśli osiągnięty maksymalny czas
            return -1;
        }
        esp_rom_delay_us(1); //zatrzymuje procesor na mikrosekundę
        elapsed++;
    }
    return elapsed; //zwróć czas jaki zajęło osiągnięcie oczekiwanego stanu
}
/*
 * Funkcja dht11_read realizuje pełna komunikację między czujnikia a mikrokontrolerem.
 */
esp_err_t dht11_read(gpio_num_t pin, dht11_reading_t *out) {
    if (out==NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    uint8_t data[5]={0}; //5 bajtowy bufor na odbierane dane
    gpio_set_direction(pin,GPIO_MODE_OUTPUT); //przełączenie na tryb output
    gpio_set_level(pin,0); //stan niski
    vTaskDelay(pdMS_TO_TICKS(20)); //uśpij na 20ms
    gpio_set_level(pin,1); //stan wysoki
    esp_rom_delay_us(30); //odczekaj 30 ms
    gpio_set_direction(pin,GPIO_MODE_INPUT); //przełącz na input
    portENTER_CRITICAL(&dht11_mux);//wyłącz przerwania i przełączanie wątków
    if (wait_for_level(pin,0,100)<0) { //czeka 100ms aż czujnik da 0 [zwraca czas czyli >0 gdy sukces]
        portEXIT_CRITICAL(&dht11_mux);
        return ESP_ERR_TIMEOUT;
    }
    if (wait_for_level(pin,1,100)<0){ //czeka 100 ms aż czujnik da  1
        portEXIT_CRITICAL(&dht11_mux);
        return ESP_ERR_TIMEOUT;
    }
    if (wait_for_level(pin, 0, 100) < 0) { //czeka 100 ms aż czujnik da 0
        portEXIT_CRITICAL(&dht11_mux);
        return ESP_ERR_TIMEOUT;
    }
    for(int i=0;i<40;i++) { // petla odczytująca dane z czujnika
        if (wait_for_level(pin,1,80)<0) {
            portEXIT_CRITICAL(&dht11_mux);
            return ESP_ERR_TIMEOUT;
        }
        esp_rom_delay_us(40); //odczekaj 40us między odczytami
        data[i/8] = data[i/8] <<1; //wybierz majt i przesuń jego bity o 1 w lewo
        if (gpio_get_level(pin)==1) { //jeśli po 40 ms jest dalej stan wysoki
            data[i/8] |=1; //zapisz 1 na najmłodszy bit
            if (wait_for_level(pin,0,80)<0) { //czeka 80ms aż bedzie 0
                portEXIT_CRITICAL(&dht11_mux);
                return ESP_ERR_TIMEOUT;
            }
        }
    }
    portEXIT_CRITICAL(&dht11_mux);
    uint8_t checksum =(data[0] + data[1] + data[2] + data[3]) &0xFF; //oblicza sumę kontrolną
    if (checksum != data[4]) {// Sprawdzenie sumy kontrolnej, aby upewnić się, że dane nie zostały przekłamane podczas transmisji
        return ESP_ERR_INVALID_CRC;
    }
    out->humidity = data[0];
    out->temperature = data[2];
    return ESP_OK;
}