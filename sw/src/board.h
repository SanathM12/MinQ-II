#ifndef MINQ_BOARD_H
#define MINQ_BOARD_H

#include <stdint.h>

// Shared channel count and connector GPIO masks.
#define CHANNELS 4u
#define MUX_SELECT_MASK ((1u << 14) | (1u << 15))
#define LASER_GATE_MASK (1u << 12)
extern const uint32_t ButtonPins[CHANNELS];

void ActivatePortA(void);
void BoardIO_Init(void);
void Heartbeat_Start(void);
void Stop_LCD_Timer(void);
void Blink_Init(void);
void Blink_Out(uint32_t data);

#endif
