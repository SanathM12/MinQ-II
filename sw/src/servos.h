#ifndef MINQ_SERVOS_H
#define MINQ_SERVOS_H

#include <stdbool.h>
#include <stdint.h>

#define DEMO_SERVO_REVERSED_MASK (1u << 1) // MOTOR2 raises on the shorter pulse

// Direct connector order for diagnostics, logical qubit order for the demo.
void Servos_Init(uint32_t initialLongPulseMask);
void Servo_Set(uint32_t channel, bool useLongPulse);
void Demo_Servo_Set(uint32_t qubit, bool raised);

#endif
