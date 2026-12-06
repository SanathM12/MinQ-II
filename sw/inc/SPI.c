/* SPI.c
 * Jonathan Valvano
 * November 21, 2022
 * Derived from uart_rw_multibyte_fifo_poll_LP_MSPM0G3507_nortos_ticlang
 */

// hardware connections, LaunchPad Port B pinout
// **********ST7735 TFT and SDC*******************
// ST7735
// Backlight (pin 10)     to +3.3 V
// MISO (pin 9)           to SPI1 POCI: PB7
// SCK (pin 8)            to SPI1 SCLK: PB9
// MOSI (pin 7)           to SPI1 PICO: PB8
// TFT_CS (pin 6)         to GPIO:  PB6
// CARD_CS (pin 5)        to PB0 (GPIO)
// Data/Command (pin 4)   to PB16 (GPIO), high for data, low for command
// RESET (pin 3)          to PB15 (GPIO)
// VCC (pin 2)            to +3.3 V
// Gnd (pin 1)            to ground

// **********HiLetgo ST7735 TFT and SDC *******************
// ST7735
// LED-   (pin 16) TFT, to ground
// LED+   (pin 15) TFT, to +3.3 V
// SD_CS  (pin 14) SDC, to PB0 chip select
// MOSI   (pin 13) SDC, to PB8 MOSI
// MISO   (pin 12) SDC, to PB7 MISO
// SCK    (pin 11) SDC, to serial clock
// CS     (pin 10) TFT, to PB6  GPIO
// SCL    (pin 9)  TFT, to PB9  SPI1 SCLK
// SDA    (pin 8)  TFT, to PB8  MOSI SPI1 PICO
// A0     (pin 7)  TFT, to PB16 Data/Command, high for data, low for command
// RESET  (pin 6)  TFT, to PB15 reset (GPIO), low to reset
// NC     (pins 3,4,5)
// VCC    (pin 2)       to +3.3 V
// GND    (pin 1)       to ground

// **********ST7735 TFT and SDC*******************
// ST7735, MinQ-II board, VSSOP-32 M0G3507QDGS32RQ1
// Backlight (pin 10)     to +3.3 V
// MISO (pin 9)           to SPI1 POCI: PA16
// SCK (pin 8)            to SPI1 SCLK: PA17
// MOSI (pin 7)           to SPI1 PICO: PA18
// TFT_CS (pin 6)         to GPIO:  PA27
// CARD_CS (pin 5)        to PA25 (GPIO)
// Data/Command (pin 4)   to PA13 (GPIO), high for data, low for command
// RESET (pin 3)          to PA24 (GPIO)
// VCC (pin 2)            to +3.3 V
// Gnd (pin 1)            to ground

#include <stdbool.h>
#include <ti/devices/msp/msp.h>
#include "../inc/SPI.h"
#include "../inc/Clock.h"
#include "../inc/Timer.h"
#include "../inc/LaunchPad.h"

 //---------SPI1_Reset------------
 // Reset LCD
 // Input: none
 // Output: none
 // at 48 MHz
 void SPI1_Reset(void){
  // GPIOB->DOUTSET31_0 = 1<<15; // PB15=!RST=1
   TFT_RST_HIGH();
   Clock_Delay1ms(500);        // 500ms (calibrated with logic analyzer)
   //GPIOB->DOUTCLR31_0 = 1<<15; // PB15=!RST=0
   TFT_RST_LOW();
   Clock_Delay1ms(500);        // 500ms
   //GPIOB->DOUTSET31_0 = 1<<15; // PB15=!RST=1
   TFT_RST_HIGH();
   Clock_Delay1ms(500);        // 500ms
 }

 //********SPI1_Init*****************
// Initialize SPI1 interface to SDC and TFT
// inputs: none
// outputs: none
// outputBitRate = (spiInputClock) / ((1 + SCR) * 2)
// 99 for   400,000 bps slow mode, used during initialization
// 4  for 8,000,000 bps fast mode, used during disk I/O
// Version for both SDC and TFT
int LCDresetFlag;
void SPI1_Init(void){
  TimerG0_IntArm(1000,40,1);            // initialize TimerG0 for 1 ms interrupts
  CS_Init();                            // initialize whichever GPIO pin is CS for the SD card
  uint32_t busfreq =  Clock_Freq();
      // assumes GPIOA and GPIOB are reset and powered previously
      // RSTCLR to SPI1 peripherals
      //   bits 31-24 unlock key 0xB1
      //   bit 1 is Clear reset sticky bit
      //   bit 0 is reset gpio port
  SPI1->GPRCM.RSTCTL = 0xB1000003;
      // Enable power to SPI1 peripherals
      // PWREN
      //   bits 31-24 unlock key 0x26
      //   bit 0 is Enable Power
  SPI1->GPRCM.PWREN = 0x26000001;
    // configure PB9 PB6 PB8 as alternate SPI1 function
  IOMUX->SECCFG.PINCM[SPI1_SCLKINDEX]  = 0x00000083;  // SPI1 SCLK
  //  IOMUX->SECCFG.PINCM[PB6INDEX]  = 0x00000083;  // SPI1 CS0
  IOMUX->SECCFG.PINCM[SPI1_PICOINDEX]  = 0x00000083;  // SPI1 PICO
  IOMUX->SECCFG.PINCM[TFT_RST_INDEX] = 0x00000081;  // GPIO output, LCD !RST
  IOMUX->SECCFG.PINCM[TFT_DC_INDEX] = 0x00000081;  // GPIO output, LCD D/C RS
//  IOMUX->SECCFG.PINCM[PB15INDEX] = 0x00000081;  // GPIO output, LCD !RST
//  IOMUX->SECCFG.PINCM[PB16INDEX] = 0x00000081;  // GPIO output, LCD RS
// ** IOMUX->SECCFG.PINCM[PA13INDEX] = 0x00000081;  // GPIO output, LCD RS
  IOMUX->SECCFG.PINCM[SPI1_POCIINDEX]  = 0x00040083;  // SPI1 POCI
  IOMUX->SECCFG.PINCM[TFT_CS_INDEX]  = 0x00000081;  // PB6 is regular GPIO
//  IOMUX->SECCFG.PINCM[PB6INDEX]  = 0x00000081;  // PB6 is regular GPIO
  Clock_Delay(24); // time for gpio to power up
  // Initialize the output latches before enabling the drivers.
  TFT_DC_HIGH();
  TFT_RST_HIGH();
  TFT_CS_HIGH();
  TFT_DC->DOESET31_0 = TFT_DC_PIN;
  TFT_RST->DOESET31_0 = TFT_RST_PIN;
  TFT_CS->DOESET31_0 = TFT_CS_PIN;
  SPI1->CLKSEL = 8; // SYSCLK
  // bit 3 SYSCLK
  // bit 2 MFCLK
  // bit 1 LFCLK
  SPI1->CLKDIV = 0; // divide by 1
  // bits 2-0 n (0 to 7), divide by n+1
  //Set the bit rate clock divider to generate the serial output clock
  //     outputBitRate = (spiInputClock) / ((1 + SCR) * 2)
  //     8,000,000 = (16,000,000)/((0 + 1) * 2)
  //     8,000,000 = (32,000,000)/((1 + 1) * 2)
  //     6,666,667 = (40,000,000)/((2 + 1) * 2)
  //    10,000,000 = (40,000,000)/((1 + 1) * 2)
  //     8,000,000 = (80,000,000)/((4 + 1) * 2)
  //     8,000,000 = (Clock_Freq)/((m + 1) * 2)
  //     m = (Clock_Freq/16000000) - 1
  if(busfreq <= 16000000){
    SPI1->CLKCTL = 0; // frequency= busfreq/2
  }else if(busfreq == 40000000){
    SPI1->CLKCTL = 1; // frequency= 10MHz
     // SPI1->CLKCTL = 2; // frequency= 6.66MHz
  }else{
    SPI1->CLKCTL = busfreq/16000000 -1; // 8 MHz
   }
   SPI1->CTL0 = 0x0007;
  // bit 14 CSCLR=0 not cleared
  // bits 13-12 CSSEL=0 CS0
  // bit 9 SPH = 0
  // bit 8 SPO = 0
  // bits 6-5 FRF = 00 (3 wire)
  // bits 4-0 n=7, data size is n+1 (8bit data)
    SPI1->CTL1 = 0x0015;
  // bits 29-24 RXTIMEOUT=0
  // bits 23-16 REPEATX=0 disabled
  // bits 15-12 CDMODE=0 manual
  // bit 11 CDENABLE=0 CS3
  // bit 7-5 =0 no parity
  // bit 4=1 MSB first
  // bit 3=0 POD (not used, not peripheral)
  // bit 2=1 CP controller mode
  // bit 1=0 LBM disable loop back
  // bit 0=1 enable SPI
  TFT_CS_HIGH();             // disable LCD
  if(LCDresetFlag) return;
  LCDresetFlag = 1;
  SPI1_Reset();
}

// SDC CS initialization
void CS_Init(void){
  IOMUX->SECCFG.PINCM[SDC_CS_INDEX]  = (uint32_t) 0x00000081;
 // IOMUX->SECCFG.PINCM[PB0INDEX]  = (uint32_t) 0x00000081;
// **   IOMUX->SECCFG.PINCM[PA12INDEX]  = (uint32_t) 0x00000081;
  SDC_CS_HIGH();
  SDC_CS->DOESET31_0 = SDC_CS_PIN;
}

/* STAT register
 * 4 BUSY 0h = SPI is in idle mode. 1h = SPI is currently transmitting and/or receiving data, or transmit FIFO is not empty.
   3 RNF Receive FIFO not full 0h = Receive FIFO is full. 1h = Receive FIFO is not full.
   2 RFE Receive FIFO empty. 0h = Receive FIFO is not empty. 1h = Receive FIFO is empty.
   1 TNF Transmit FIFO not full 0h = Transmit FIFO is full. 1h = Transmit FIFO is not full.
   0 TFE Transmit FIFO empty. 0h = Transmit FIFO is not empty. 1h = Transmit FIFO is empty.*/
   
static void TFT_Transfer(uint8_t byte, bool data){
  while(SPI1->STAT & SPI_STAT_BUSY_MASK){}
  // Discard bytes left by any previous SPI user.
  while(!(SPI1->STAT & SPI_STAT_RFE_MASK)){
    (void)SPI1->RXDATA;
  }
  SDC_CS_HIGH();
  if(data){
    TFT_DC_HIGH();
  }else{
    TFT_DC_LOW();
  }
  TFT_CS_LOW();
  SPI1->TXDATA = byte;
  // The new RX byte confirms this transfer ran. Wait for the last clock
  // edge before deasserting the LCD's software-controlled chip select.
  while(SPI1->STAT & SPI_STAT_RFE_MASK){}
  (void)SPI1->RXDATA;
  while(SPI1->STAT & SPI_STAT_BUSY_MASK){}
  TFT_CS_HIGH();
}

void TFT_OutData(char data){
  TFT_Transfer((uint8_t)data, true);
}

void TFT_OutCommand(char command){
  TFT_Transfer((uint8_t)command, false);
}
