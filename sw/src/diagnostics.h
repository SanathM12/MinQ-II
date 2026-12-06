#ifndef MINQ_DIAGNOSTICS_H
#define MINQ_DIAGNOSTICS_H

#include <stdint.h>

extern uint32_t Count;
int main0(void); // standalone heartbeat bring-up entry point
int main1(void); // LCD test
int MuxTest_Run(void);
int AdcTest_Run(void);

#endif
