#include "Indoor.h"
#include <Arduino.h>
#include <DHT.h>

namespace Indoor {
namespace {
QueueHandle_t queue;
void sample(void*) {
  DHT sensor(DHTPIN,DHTTYPE);
  sensor.begin();
  vTaskDelay(pdMS_TO_TICKS(2000));
  for (;;) {
    Reading r;
    r.humidity=sensor.readHumidity();
    r.celsius=sensor.readTemperature(); // Same cached DHT frame.
    r.valid=isfinite(r.celsius) && isfinite(r.humidity) &&
            r.humidity>=0 && r.humidity<=100 && r.celsius>=0 && r.celsius<=50;
    r.failed=!r.valid;
    if (r.valid) Serial.printf("DHT11: %.1f C, %.1f %% RH\n",r.celsius,r.humidity);
    else Serial.println("DHT11: invalid reading");
    xQueueOverwrite(queue,&r);
    vTaskDelay(pdMS_TO_TICKS(5000));
  }
}
}
bool begin() {
  queue=xQueueCreate(1,sizeof(Reading));
  return queue && xTaskCreate(sample,"indoor",3072,nullptr,1,nullptr)==pdPASS;
}
bool poll(Reading& reading) {
  return queue && xQueueReceive(queue,&reading,0)==pdTRUE;
}
}
