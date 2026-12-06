// MinQ secret entry, laser capture, readout, and restart.
#include "demo.h"
#include "board.h"
#include "buttons.h"
#include "sensors.h"
#include "servos.h"
#include <ti/devices/msp/msp.h>
#include "../inc/Clock.h"
#include "../inc/ST7735.h"

#define CAL_MIN_SPAN 4u          // minimum gate-up minus gate-down difference, in ADC counts
#define SENSOR_SETTLE_10MS 100u  // 1 s for servos and photoresistors to settle before sampling
#define DARK_SETTLE_10MS 200u    // 2 s with lasers off before the ambient (dark) reading
#define SERVO_STAGGER_10MS 20u   // 200 ms between servo moves
#define BIT_COLOR ST7735_Color565(135u, 206u, 235u)

// Per-qubit HIGH/LOW thresholds in 1/16 counts, measured above the ambient (lasers-off)
// level. Set by Calibrate_Gates() before each game.
static int32_t Thresholds[CHANNELS];

static void Draw_Bitstring(uint32_t bits, int16_t y){
  uint16_t color = BIT_COLOR;
  for(uint32_t ch = 0; ch < CHANNELS; ++ch){
    char digit = (char)('0' + ((bits >> ch) & 1u));
    ST7735_DrawChar((int16_t)(12u + 30u * ch), y, digit, color, ST7735_BLACK, 2);
  }
}

static void Draw_Start_Screen(void){
  const char *text = "MinQ-II";
  int16_t x = 2; // 7 characters x 18 px at size 3, centered on 128 px
  ST7735_FillScreen(ST7735_BLACK);
  for(; *text; ++text, x += 18){
    ST7735_DrawChar(x, 50, *text, BIT_COLOR, ST7735_BLACK, 3);
  }
  ST7735_SetTextColor(ST7735_WHITE);
  ST7735_SetCursor(2, 10);
  ST7735_OutString("Press any button");
  ST7735_SetCursor(6, 11);
  ST7735_OutString("to start");
}

static void Set_All_Gates(bool raised){
  for(uint32_t qubit = 0; qubit < CHANNELS; ++qubit){
    Demo_Servo_Set(qubit, raised);
    SysTick_Wait10ms(SERVO_STAGGER_10MS);
  }
}

// Turn the lasers on, wait, read every channel, and subtract the ambient readings.
// The lasers are left on.
static bool Sweep_Lit(const uint16_t dark[CHANNELS], int32_t net[CHANNELS]){
  uint16_t lit[CHANNELS];
  GPIOA->DOUTSET31_0 = LASER_GATE_MASK;
  SysTick_Wait10ms(SENSOR_SETTLE_10MS);
  if(!Sensor_Sweep(lit)) return false;
  for(uint32_t qubit = 0; qubit < CHANNELS; ++qubit){
    net[qubit] = (int32_t)lit[qubit] - (int32_t)dark[qubit];
  }
  return true;
}

// Measure every channel with all Z gates down, then all up. Each state is read
// the same way Capture() reads it: lasers switched on, then a settle time, with
// the lasers-off (ambient) reading subtracted. Each qubit's threshold is the
// midpoint of its two readings. Returns false if the ADC times out or any
// channel's up reading is not at least CAL_MIN_SPAN counts above its down reading.
static bool Calibrate_Gates(int32_t down[CHANNELS], int32_t up[CHANNELS], bool *timedOut){
  uint16_t dark[CHANNELS];
  ST7735_FillScreen(ST7735_BLACK);
  ST7735_SetTextColor(ST7735_WHITE);
  ST7735_SetCursor(0, 7); // 20 chars: columns 0-19; column 20 triggers the driver's red '*'
  ST7735_OutString("calibrating gates...");

  GPIOA->DOUTCLR31_0 = LASER_GATE_MASK;
  SysTick_Wait10ms(DARK_SETTLE_10MS); // gates are already down
  bool valid = Sensor_Sweep(dark) && Sweep_Lit(dark, down);
  if(valid){
    GPIOA->DOUTCLR31_0 = LASER_GATE_MASK; // off while the gates move, as in a real game
    Set_All_Gates(true);
    valid = Sweep_Lit(dark, up);
  }
  GPIOA->DOUTCLR31_0 = LASER_GATE_MASK;
  Set_All_Gates(false);

  *timedOut = !valid;
  if(!valid) return false;
  bool ok = true;
  for(uint32_t qubit = 0; qubit < CHANNELS; ++qubit){
    if(up[qubit] - down[qubit] < (int32_t)(CAL_MIN_SPAN * READ_SCALE)) ok = false;
    Thresholds[qubit] = (down[qubit] + up[qubit]) / 2;
  }
  return ok;
}

// Show a reading above ambient in whole counts, clamped at zero.
static void Out_Counts(int32_t value){
  ST7735_OutUDec4((uint32_t)((value > 0 ? value : 0) / (int32_t)READ_SCALE));
}

static void Draw_Calibration_Failed(const int32_t down[CHANNELS], const int32_t up[CHANNELS],
    bool timedOut){
  ST7735_FillScreen(ST7735_BLACK);
  ST7735_SetTextColor(ST7735_WHITE);
  ST7735_SetCursor(1, 1);
  ST7735_OutString("Calibration failed");
  if(timedOut){
    ST7735_SetCursor(1, 3);
    ST7735_OutString("ADC timeout");
  }else{
    ST7735_SetCursor(1, 3);
    ST7735_OutString("    down  up");
    for(uint32_t qubit = 0; qubit < CHANNELS; ++qubit){
      ST7735_SetCursor(1, 4u + qubit);
      ST7735_OutChar('Q');
      ST7735_OutChar((char)('0' + qubit));
      ST7735_OutString("  ");
      Out_Counts(down[qubit]);
      ST7735_OutString("  ");
      Out_Counts(up[qubit]);
      if(up[qubit] - down[qubit] < (int32_t)(CAL_MIN_SPAN * READ_SCALE)) ST7735_OutString(" X");
    }
  }
  ST7735_SetCursor(2, 10);
  ST7735_OutString("Press any button");
  ST7735_SetCursor(6, 11);
  ST7735_OutString("to retry");
}

static void Draw_Entry_Screen(uint32_t bits){
  ST7735_FillScreen(ST7735_BLACK);
  ST7735_SetTextColor(ST7735_WHITE);
  ST7735_SetCursor(2, 2);
  ST7735_OutString("Enter your secret");
  ST7735_SetCursor(3, 3);
  ST7735_OutString("bitstring code");
  Draw_Bitstring(bits, 54);
  for(uint32_t ch = 0; ch < CHANNELS; ++ch){
    ST7735_SetCursor(2u + 5u * ch, 8);
    ST7735_OutChar('B');
    ST7735_OutChar((char)('0' + ch));
  }
  ST7735_SetCursor(1, 11);
  ST7735_OutString("Tap to toggle a bit");
  ST7735_SetCursor(1, 12);
  ST7735_OutString("Hold any to encode");
}

static void Draw_Winner(bool correct){
  const char *text = correct ? "MinQ wins!" : "You win";
  int16_t x = correct ? 4 : 22;
  for(; *text; ++text, x += 12){
    ST7735_DrawChar(x, 108, *text, ST7735_WHITE, ST7735_BLACK, 2);
  }
}

static void Capture(uint32_t enteredBits){
  uint16_t dark[CHANNELS];
  int32_t readings[CHANNELS];

  ST7735_FillScreen(ST7735_BLACK);
  ST7735_SetCursor(2, 5);
  ST7735_OutString("secret encoded in");
  ST7735_SetCursor(5, 6);
  ST7735_OutString("black box.");
  SysTick_Wait10ms(200);
  ST7735_SetCursor(2, 8);
  ST7735_OutString("enabling lasers...");
  bool valid = Sensor_Sweep(dark); // ambient level; the lasers have been off since calibration
  SysTick_Wait10ms(200);
  GPIOA->DOUTSET31_0 = LASER_GATE_MASK;

  ST7735_FillScreen(ST7735_BLACK);
  ST7735_SetCursor(4, 0);
  ST7735_OutString("your secret:");
  Draw_Bitstring(enteredBits, 11);
  SysTick_Wait10ms(SENSOR_SETTLE_10MS); // same settle time as calibration
  if(valid){
    uint16_t lit[CHANNELS];
    valid = Sensor_Sweep(lit);
    for(uint32_t qubit = 0; valid && qubit < CHANNELS; ++qubit){
      readings[qubit] = (int32_t)lit[qubit] - (int32_t)dark[qubit];
    }
  }

  ST7735_SetCursor(2, 4);
  ST7735_OutString("Press any button");
  ST7735_SetCursor(5, 5);
  ST7735_OutString("to continue");
  Wait_For_Button_Press();

  ST7735_FillRect(0, 30, 128, 130, ST7735_BLACK);
  if(!valid){
    ST7735_SetCursor(0, 3);
    ST7735_OutString("ADC timeout");
    return;
  }
  uint32_t guess = 0;
  for(uint32_t qubit = 0; qubit < CHANNELS; ++qubit){
    bool high = readings[qubit] >= Thresholds[qubit];
    if(high) guess |= 1u << qubit;
    ST7735_SetCursor(3, 3u + qubit);
    ST7735_OutChar('B');
    ST7735_OutChar((char)('0' + qubit));
    ST7735_OutString(" reads ");
    ST7735_SetTextColor(BIT_COLOR);
    ST7735_OutString(high ? "HIGH" : "LOW");
    ST7735_SetTextColor(ST7735_WHITE);
  }
  SysTick_Wait10ms(200);
  ST7735_SetCursor(2, 7);
  ST7735_OutString("MinQ guesses your");
  ST7735_SetCursor(5, 8);
  ST7735_OutString("secret is:");
  Draw_Bitstring(guess, 89);
  Draw_Winner(guess == enteredBits);
}

int Demo_Run(void){
  uint32_t bits = 0;
  Button buttons[CHANNELS];
  int32_t calDown[CHANNELS], calUp[CHANNELS];
  bool timedOut;

  __disable_irq();
  ActivatePortA();
  BoardIO_Init(); // drive the laser gate low before starting the clock and LCD
  Clock_Init_HFXT_16_80MHz(0);
  SysTick_Init();
  Sensor_Init();
  Servos_Init(DEMO_SERVO_REVERSED_MASK); // start with all waveplates down
  ST7735_InitR(INITR_REDTAB);
  Stop_LCD_Timer();
  Heartbeat_Start();

  for(;;){ // one pass per game: start screen, calibration, entry, capture
    Draw_Start_Screen();
    Wait_For_Button_Press();
    while(!Calibrate_Gates(calDown, calUp, &timedOut)){
      Draw_Calibration_Failed(calDown, calUp, timedOut);
      Wait_For_Button_Press();
    }

    bits = 0;
    Draw_Entry_Screen(bits);
    Buttons_Reset(buttons);
    bool finished = false;
    while(!finished){
      uint32_t toggles;
      SysTick_Wait10ms(1);
      if(Buttons_Poll(buttons, &toggles)){
        Capture(bits);
        ST7735_SetCursor(2, 13);
        ST7735_OutString("Press any button");
        ST7735_SetCursor(5, 14);
        ST7735_OutString("to restart");
        Wait_For_Button_Press();
        GPIOA->DOUTCLR31_0 = LASER_GATE_MASK;
        // Lower any raised gates so calibration starts with all gates down.
        for(uint32_t ch = 0; ch < CHANNELS; ++ch){
          if(bits & (1u << ch)){
            Demo_Servo_Set(ch, false);
            SysTick_Wait10ms(20); // stagger the return movement
          }
        }
        finished = true;
      }else if(toggles){
        bits ^= toggles;
        for(uint32_t ch = 0; ch < CHANNELS; ++ch){
          if(toggles & (1u << ch)) Demo_Servo_Set(ch, (bits & (1u << ch)) != 0);
        }
        Draw_Bitstring(bits, 54);
      }
    }
  }
}
