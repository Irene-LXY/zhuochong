#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include "weather.h"

namespace Weather {
namespace {
QueueHandle_t results = nullptr;

void fetch(void*) {
    // One HTTPS request per worker. No access to LVGL, Wi-Fi credentials or UI strings.
    esp_http_client_config_t cfg{};
    cfg.url = "https://api.open-meteo.com/v1/forecast?latitude=30.59&longitude=114.31"
              "&current=temperature_2m,weather_code&timezone=Asia%2FShanghai";
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.timeout_ms = 7000;
    cfg.disable_auto_redirect = true;
    Observation result{};
    auto client = esp_http_client_init(&cfg);
    if (client) {
        if (esp_http_client_open(client, 0) == ESP_OK &&
            esp_http_client_fetch_headers(client) >= 0 &&
            esp_http_client_get_status_code(client) == 200) {
            char body[1536]{};
            int n = esp_http_client_read_response(client, body, sizeof(body)-1);
            if (n > 0 && esp_http_client_is_complete_data_received(client)) parse(body, result);
        }
        esp_http_client_cleanup(client);
    }
    xQueueSend(results, &result, 0);
    vTaskDelete(nullptr);
}
}

bool request() {
    if (!results) results = xQueueCreate(1, sizeof(Observation));
    return results && xTaskCreate(fetch, "weather", 12288, nullptr, 1, nullptr) == pdPASS;
}
bool receive(Observation& out) {
    return results && xQueueReceive(results, &out, 0) == pdTRUE;
}
}
