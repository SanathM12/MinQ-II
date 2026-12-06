// LCD, mux, and ADC test modes, plus the standalone heartbeat test.
#include "diagnostics.h"
#include "board.h"
#include "buttons.h"
#include "sensors.h"
#include "servos.h"
#include <ti/devices/msp/msp.h>
#include "../inc/Clock.h"
#include "../inc/ST7735.h"

int main0(void){ // main0 blinks PA26 every 500 ms
  __disable_irq();
  ActivatePortA();              // reset and power Port A
  Clock_Init_HFXT_16_80MHz(0);  // 80 MHz bus, 0.005% accurate from external 16 MHz crystal
  Heartbeat_Start();
  while(1){
    __WFI();
  }
}

uint32_t Count; // number of 500 ms blinks, shown on LCD
int main1(void){ // ST7735 LCD test, also blinks PA26 every 500 ms
  __disable_irq();
  ActivatePortA();              // reset and power Port A
  Clock_Init_HFXT_16_80MHz(0);  // 80 MHz bus, 0.005% accurate from external 16 MHz crystal
  SysTick_Init();               // SysTick for accurate busy-wait delays
  ST7735_InitR(INITR_REDTAB);   // INITR_REDTAB for AdaFruit; also arms TimerG0 1 ms interrupts
  Stop_LCD_Timer();
  ST7735_FillScreen(ST7735_BLACK);
  ST7735_SetCursor(0, 0);
  ST7735_OutString("MinQ-II\n");
  ST7735_OutString("LCD test\n");
  ST7735_FillRect(0, 40, 42, 20, ST7735_RED);    // color bars to check
  ST7735_FillRect(43, 40, 42, 20, ST7735_GREEN); // RGB order
  ST7735_FillRect(86, 40, 42, 20, ST7735_BLUE);
  ST7735_DrawFastHLine(0, 70, 128, ST7735_WHITE);
  Count = 0;
  Heartbeat_Start();
  while(1){
    ST7735_SetCursor(0, 8);
    ST7735_OutString("Count = ");
    ST7735_OutUDec(Count);
    Count++;
    SysTick_Wait10ms(50);       // 500 ms
  }
}

int MuxTest_Run(void){
  uint32_t selected = 1u; // PHOTO2 / A1, held until a button selects another channel

  __disable_irq();
  ActivatePortA();
  Clock_Init_HFXT_16_80MHz(0);
  SysTick_Init();
  BoardIO_Init();
  Sensor_Init();
  GPIOA->DOUTSET31_0 = 1u << 14; // hold A1 during LCD startup
  ST7735_InitR(INITR_REDTAB);
  Stop_LCD_Timer();
  ST7735_FillScreen(ST7735_BLACK);
  ST7735_SetCursor(0, 0);
  ST7735_OutString("74HC4051 test\nB1-B4 select PHOTO\nLaser off\n");
  Heartbeat_Start();

  for(;;){
    uint32_t inputs = GPIOA->DIN31_0;
    for(uint32_t ch = 0; ch < 4u; ++ch){
      if(inputs & ButtonPins[ch]){
        selected = ch;
        break;
      }
    }
    Mux_Select(selected);
    uint32_t actual = (GPIOA->DIN31_0 & MUX_SELECT_MASK) >> 14;
    uint32_t raw = Sensor_Read();

    ST7735_SetCursor(0, 4);
    ST7735_OutString("PHOTO");
    ST7735_OutUDec(selected + 1u);
    ST7735_OutString(" / A");
    ST7735_OutUDec(selected);
    ST7735_SetCursor(0, 5);
    ST7735_OutString("S1:S0 read ");
    ST7735_OutUDec(actual >> 1);
    ST7735_OutUDec(actual & 1u);
    ST7735_SetCursor(0, 6);
    ST7735_OutString("ADC0 CH7 ");
    if(raw == ADC_TIMEOUT){
      ST7735_OutString("TIMEOUT");
    }else{
      ST7735_OutUDec(raw);
      ST7735_OutString("       ");
    }
    SysTick_Wait10ms(14);
  }
}

static void Draw_ADC_Test_Controls(uint32_t motorBits, bool lasersOn){
  ST7735_SetCursor(0, 10);
  ST7735_OutString("Motors 1-4: ");
  for(uint32_t ch = 0; ch < CHANNELS; ++ch){
    ST7735_OutChar((char)('0' + ((motorBits >> ch) & 1u)));
  }
  ST7735_SetCursor(0, 11);
  ST7735_OutString(lasersOn ? "Lasers: ON " : "Lasers: OFF");
}

int AdcTest_Run(void){
  Button buttons[CHANNELS];
  uint32_t motorBits = 0;
  uint32_t channel = 0, idleTicks = 0;
  bool lasersOn = false;

  __disable_irq();
  ActivatePortA();
  BoardIO_Init(); // hold the laser gate low
  Clock_Init_HFXT_16_80MHz(0);
  SysTick_Init();
  Sensor_Init();
  Servos_Init(0u);
  ST7735_InitR(INITR_REDTAB);
  Stop_LCD_Timer();

  ST7735_FillScreen(ST7735_BLACK);
  ST7735_SetTextColor(ST7735_WHITE);
  ST7735_SetCursor(0, 0);
  ST7735_OutString("Photodiode ADC");
  for(uint32_t ch = 0; ch < CHANNELS; ++ch){
    ST7735_SetCursor(0, 2u + ch);
    ST7735_OutString("PHOTO");
    ST7735_OutChar((char)('1' + ch));
    ST7735_OutString(" Q");
    ST7735_OutChar((char)('0' + Photo_To_Qubit(ch)));
  }
  ST7735_SetCursor(0, 7);
  ST7735_OutString("Tap B0-B3: motor");
  ST7735_SetCursor(0, 8);
  ST7735_OutString("Hold: laser toggle");
  Draw_ADC_Test_Controls(motorBits, lasersOn);
  Heartbeat_Start();
  Buttons_Reset(buttons);

  for(;;){
    // Read one channel at a time. Mux_Select provides the 10 ms delay
    // on sampling iterations so button polling stays responsive.
    if(idleTicks == 0u){
      uint32_t reading = Sensor_ReadAverage(channel);
      ST7735_SetCursor(11, 2u + channel);
      if(reading == READ_TIMEOUT){
        ST7735_OutString("----");
      }else{
        ST7735_OutUDec4(reading / READ_SCALE);
      }
      channel = (channel + 1u) % CHANNELS;
      idleTicks = 4u;
    }else{
      SysTick_Wait10ms(1);
      --idleTicks;
    }

    uint32_t toggles;
    if(Buttons_Poll(buttons, &toggles)){
      lasersOn = !lasersOn;
      if(lasersOn){
        GPIOA->DOUTSET31_0 = LASER_GATE_MASK;
      }else{
        GPIOA->DOUTCLR31_0 = LASER_GATE_MASK;
      }
      Draw_ADC_Test_Controls(motorBits, lasersOn);
    }else if(toggles){
      motorBits ^= toggles;
      for(uint32_t ch = 0; ch < CHANNELS; ++ch){
        if(toggles & (1u << ch)){
          Servo_Set(ch, (motorBits & (1u << ch)) != 0);
        }
      }
      Draw_ADC_Test_Controls(motorBits, lasersOn);
    }
  }
}
