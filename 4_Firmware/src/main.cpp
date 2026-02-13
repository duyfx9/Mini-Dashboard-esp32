#include <Arduino.h>
#include "app/SysCtrl.h"

SysCtrl systemController;

void setup() {
    systemController.init();
}

void loop() {
    vTaskDelete(NULL); 
}