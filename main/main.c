#include <stdio.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_random.h"

QueueHandle_t qRawTemp;     
QueueHandle_t qFilteredTemp; 
SemaphoreHandle_t xLogMutex;  


typedef struct {
    int raw_val;
    int filtered_val;
    char mode[20];
    char alarm[20];
} SystemStatus;

// TaskSensor

void TaskSensor(void *pvParameters) {
    int raw_temp;
    while (1) {
        
        raw_temp = 30 + (esp_random() % 91); 

        
        xQueueSend(qRawTemp, &raw_temp, portMAX_DELAY);

      
        vTaskDelay(pdMS_TO_TICKS(300));
    }
}

// TaskFilter

void TaskFilter(void *pvParameters) {
    int received_temp;
    int history[3] = {0, 0, 0}; 
    int index = 0;
    int count = 0;

    while (1) {
        
        if (xQueueReceive(qRawTemp, &received_temp, portMAX_DELAY)) {
            
           
            history[index] = received_temp;
            index = (index + 1) % 3;
            if (count < 3) count++;

            int sum = 0;
            for (int i = 0; i < count; i++) {
                sum += history[i];
            }
            int filtered_temp = sum / count;

          
            
            int data_package[2] = {received_temp, filtered_temp};
            xQueueSend(qFilteredTemp, &data_package, portMAX_DELAY);
        }
    }
}

// TaskControl

void TaskControl(void *pvParameters) {
    int received_data[2]; 
    SystemStatus status;

    while (1) {
        
        if (xQueueReceive(qFilteredTemp, &received_data, portMAX_DELAY)) {
            status.raw_val = received_data[0];
            status.filtered_val = received_data[1];

            
            if (status.filtered_val < 70) {
                sprintf(status.mode, "HEATER ON");
            } else if (status.filtered_val > 80) {
                sprintf(status.mode, "COOLER ON");
            } else {
                sprintf(status.mode, "IDLE");
            }

            
            if (status.filtered_val > 110) {
                sprintf(status.alarm, "!!! ALARM !!!");
            } else {
                status.alarm[0] = '\0'; 
            }

            
            xSemaphoreTake(xLogMutex, portMAX_DELAY);
            printf("-----------------------------\n");
            printf("Sensor Raw: %d C\n", status.raw_val);         
            printf("Filtered:   %d C\n", status.filtered_val);     
            printf("Mode:       %s\n", status.mode);               
            if (status.alarm[0] != '\0') printf("%s\n", status.alarm); 
            xSemaphoreGive(xLogMutex);
        }
    }
}

// TaskLogger 

void TaskLogger(void *pvParameters) {
    while (1) {
        
        xSemaphoreTake(xLogMutex, portMAX_DELAY);
        
        xSemaphoreGive(xLogMutex);
        vTaskDelay(pdMS_TO_TICKS(2000)); 
    }
}

void app_main(void) {
    
    qRawTemp = xQueueCreate(10, sizeof(int));
    
   
    qFilteredTemp = xQueueCreate(10, sizeof(int) * 2);

   
    xLogMutex = xSemaphoreCreateMutex();

    if (qRawTemp != NULL && qFilteredTemp != NULL && xLogMutex != NULL) {
        
        xTaskCreate(TaskSensor,  "TaskSensor",  2048, NULL, 1, NULL);
        xTaskCreate(TaskFilter,  "TaskFilter",  2048, NULL, 1, NULL);
        xTaskCreate(TaskControl, "TaskControl", 2048, NULL, 1, NULL);
        xTaskCreate(TaskLogger,  "TaskLogger",  2048, NULL, 1, NULL);
        
        printf("All tasks created. Starting scheduler...\n");
    } else {
        printf("Error creating FreeRTOS objects.\n");
    }
}