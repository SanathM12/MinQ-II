// GPIO, PA26 heartbeat, and the LCD timer on the MSPM0G3507 board.
// ********NOT A LAUNCHPAD****************
// The 32-pin VSSOP package has no Port B, so LaunchPad_Init() is NOT used
// (it would power Port B and reconfigure PA0/PA18). ActivatePortA() is used instead.
// Hardware connections
// 16 MHz crystal connected across
//   PA5 is HFXIN
//   PA6 is HFXOUT
// PA26 is GPIO output (blink)
// **********Adafruit ST7735R TFT (U2), 160 tall, 128 wide*******************
// Backlight LITE (pin 10) to +3.3 V
// MISO (pin 9)           to SPI1 POCI: PA16
// SCK (pin 8)            to SPI1 SCLK: PA17
// MOSI (pin 7)           to SPI1 PICO: PA18
// TFT_CS (pin 6)         to PA27 (GPIO)
// CARD_CS (pin 5)        to PA25 (GPIO)
// Data/Command (pin 4)   to PA13 (GPIO), high for data, low for command
// RESET (pin 3)          to PA24 (GPIO)
// VCC (pin 2)            to +3.3 V
// Gnd (pin 1)            to ground

#include "board.h"
#include <ti/devices/msp/msp.h>
#include "../inc/LaunchPad.h"
#include "../inc/Clock.h"
#include "../inc/Timer.h"

#define BLINK_PORT     GPIOA
#define BLINK_PIN      (1<<26)      // PA26
#define BLINK_INDEX    (PA26INDEX)  // PA26 GPIO, IOMUX PINCM index 58
#define Blink_Toggle() (BLINK_PORT->DOUTTGL31_0 = BLINK_PIN)

const uint32_t ButtonPins[CHANNELS] = {1u << 0, 1u << 1, 1u << 3, 1u << 4};

void BoardIO_Init(void){
  const uint32_t gpio = 0x81u; // connected, function 1 (GPIO)
  const uint32_t input = gpio | IOMUX_PINCM_INENA_ENABLE;
  GPIOA->DOUTCLR31_0 = LASER_GATE_MASK | MUX_SELECT_MASK;
  IOMUX->SECCFG.PINCM[PA12INDEX] = gpio;
  IOMUX->SECCFG.PINCM[PA14INDEX] = input; // read back the driven pad levels
  IOMUX->SECCFG.PINCM[PA15INDEX] = input;
  GPIOA->DOESET31_0 = LASER_GATE_MASK | MUX_SELECT_MASK;
  IOMUX->SECCFG.PINCM[PA0INDEX] = input | IOMUX_PINCM_PIPD_ENABLE;
  IOMUX->SECCFG.PINCM[PA1INDEX] = input | IOMUX_PINCM_PIPD_ENABLE;
  IOMUX->SECCFG.PINCM[PA3INDEX] = input | IOMUX_PINCM_PIPD_ENABLE;
  IOMUX->SECCFG.PINCM[PA4INDEX] = input | IOMUX_PINCM_PIPD_ENABLE;
}

void Heartbeat_Start(void){
  Blink_Init();
  TimerG12_IntArm(Clock_Freq() / 2u, 3u); // one interrupt every 500 ms
  __enable_irq();
}

void Stop_LCD_Timer(void){
  // SPI1_Init starts TIMG0 for SD-card timing. The display uses polling.
  TIMG0->COUNTERREGS.CTRCTL &= ~1u;
  NVIC_DisableIRQ(TIMG0_INT_IRQn);
  NVIC_ClearPendingIRQ(TIMG0_INT_IRQn);
}

void TIMG12_IRQHandler(void){
  if(TIMG12->CPU_INT.IIDX == GPTIMER_CPU_INT_IIDX_STAT_Z){
    Blink_Toggle();
  }
}

// Acknowledge a TIMG0 event if the SPI library's SD-card timer is enabled.
void TIMG0_IRQHandler(void){
  (void)TIMG0->CPU_INT.IIDX;
}

// Reset and enable power to GPIO Port A
void ActivatePortA(void){
    // RSTCTL
    //   bits 31-24 unlock key 0xB1
    //   bit 1 is Clear reset sticky bit
    //   bit 0 is reset gpio port
  GPIOA->GPRCM.RSTCTL = (uint32_t)0xB1000003;
    // PWREN
    //   bits 31-24 unlock key 0x26
    //   bit 0 is Enable Power
  GPIOA->GPRCM.PWREN = (uint32_t)0x26000001;
  Clock_Delay(24); // time for gpio to power up
}

// Initialize PA26 as a GPIO output, initially low
void Blink_Init(void){
// PINCM
//   bit 7 is PC peripheral connected, enable transparent data flow
//   bit 0 selects GPIO function
  IOMUX->SECCFG.PINCM[BLINK_INDEX] = (uint32_t) 0x00000081;
  BLINK_PORT->DOUTCLR31_0 = BLINK_PIN;  // start low
  BLINK_PORT->DOESET31_0 = BLINK_PIN;   // enable PA26 output
}

// Set PA26 high (data != 0) or low (data == 0)
void Blink_Out(uint32_t data){
  if(data){
    BLINK_PORT->DOUTSET31_0 = BLINK_PIN;
  }else{
    BLINK_PORT->DOUTCLR31_0 = BLINK_PIN;
  }
}
