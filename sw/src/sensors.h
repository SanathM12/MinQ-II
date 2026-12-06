#ifndef MINQ_SENSORS_H
#define MINQ_SENSORS_H

#include <stdbool.h>
#include "board.h"

#define ADC_TIMEOUT 4096u
#define READ_SCALE 16u           // averaged readings keep 1/16-count resolution
#define READ_TIMEOUT 0xFFFFu     // Sensor_ReadAverage timeout (valid readings are at most 65520)

void Sensor_Init(void);
void Mux_Select(uint32_t channel);
uint32_t Sensor_Read(void);
uint16_t Sensor_ReadAverage(uint32_t channel);
uint32_t Photo_To_Qubit(uint32_t photoChannel);
bool Sensor_Sweep(uint16_t readingsByQubit[CHANNELS]);

#endif
