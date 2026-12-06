// Button debouncing, tap and hold detection, and screen advancement.
#include "buttons.h"
#include <ti/devices/msp/msp.h>
#include "../inc/Clock.h"

#define BUTTON_DEBOUNCE_TICKS 3u   // 30 ms at a 10 ms poll interval
#define BUTTON_HOLD_TICKS     100u // 1 s after debouncing

// Ignore buttons that were already held at startup.
void Buttons_Reset(Button buttons[CHANNELS]){
  uint32_t pins = GPIOA->DIN31_0;
  for(uint32_t ch = 0; ch < CHANNELS; ++ch){
    bool down = (pins & ButtonPins[ch]) != 0;
    buttons[ch] = (Button){.raw = down, .stable = down, .holdReported = down};
  }
}

// A tap toggles a bit on release. A hold submits the secret.
bool Buttons_Poll(Button buttons[CHANNELS], uint32_t *toggles){
  bool capture = false;
  uint32_t pins = GPIOA->DIN31_0;
  *toggles = 0;
  for(uint32_t ch = 0; ch < CHANNELS; ++ch){
    Button *button = &buttons[ch];
    bool down = (pins & ButtonPins[ch]) != 0;
    if(down != button->raw){
      button->raw = down;
      button->debounceTicks = 0;
    }else if(down != button->stable && ++button->debounceTicks >= BUTTON_DEBOUNCE_TICKS){
      button->stable = down;
      if(down){
        button->downTicks = 0;
        button->holdReported = false;
      }else if(!button->holdReported){
        *toggles |= 1u << ch;
      }
    }
    if(down && button->stable && !button->holdReported &&
        ++button->downTicks >= BUTTON_HOLD_TICKS){
      button->holdReported = true;
      capture = true;
    }
  }
  return capture;
}

void Wait_For_Button_Press(void){
  const uint32_t mask = ButtonPins[0] | ButtonPins[1] | ButtonPins[2] | ButtonPins[3];
  // Debounce a release first so a held button cannot advance two screens.
  for(uint32_t phase = 0; phase < 2u; ++phase){
    uint32_t stableTicks = 0;
    while(stableTicks < BUTTON_DEBOUNCE_TICKS){
      SysTick_Wait10ms(1);
      bool pressed = (GPIOA->DIN31_0 & mask) != 0;
      stableTicks = (pressed == (phase == 1u)) ? stableTicks + 1u : 0u;
    }
  }
}
