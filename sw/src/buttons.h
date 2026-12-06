#ifndef MINQ_BUTTONS_H
#define MINQ_BUTTONS_H

#include <stdbool.h>
#include "board.h"

typedef struct {
  bool raw;
  bool stable;
  bool holdReported;
  uint32_t debounceTicks;
  uint32_t downTicks;
} Button;

void Buttons_Reset(Button buttons[CHANNELS]);
bool Buttons_Poll(Button buttons[CHANNELS], uint32_t *toggles);
void Wait_For_Button_Press(void);

#endif
