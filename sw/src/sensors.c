// 74HC4051 channel selection and ADC0 acquisition.
#include "sensors.h"
#include <ti/devices/msp/msp.h>
#include "../inc/LaunchPad.h"
#include "../inc/Clock.h"

#define ADC_SAMPLES 256u         // averaged per reading; noise drops by about sqrt(ADC_SAMPLES)

void Sensor_Init(void){
  // PA22 is ADC0 channel 7. Disconnect digital pad functions and pulls.
  IOMUX->SECCFG.PINCM[PA22INDEX] = 0;
  ADC0->ULLMEM.GPRCM.RSTCTL = ADC12_RSTCTL_KEY_UNLOCK_W |
      ADC12_RSTCTL_RESETSTKYCLR_CLR | ADC12_RSTCTL_RESETASSERT_ASSERT;
  ADC0->ULLMEM.GPRCM.PWREN = ADC12_PWREN_KEY_UNLOCK_W | ADC12_PWREN_ENABLE_ENABLE;
  Clock_Delay(24);
  ADC0->ULLMEM.GPRCM.CLKCFG = ADC12_CLKCFG_KEY_UNLOCK_W | ADC12_CLKCFG_SAMPCLK_SYSOSC;
  ADC0->ULLMEM.CLKFREQ = ADC12_CLKFREQ_FRANGE_RANGE24TO32;
  ADC0->ULLMEM.CTL0 = ADC12_CTL0_SCLKDIV_DIV_BY_8 | ADC12_CTL0_PWRDN_MANUAL;
  ADC0->ULLMEM.CTL1 = ADC12_CTL1_TRIGSRC_SOFTWARE; // single conversion, automatic sample time
  ADC0->ULLMEM.CTL2 = ADC12_CTL2_RES_BIT_12;
  ADC0->ULLMEM.MEMCTL[0] = ADC12_MEMCTL_CHANSEL_CHAN_7 | ADC12_MEMCTL_VRSEL_VDDA_VSSA;
  ADC0->ULLMEM.SCOMP0 = 320u; // long acquisition for the 100 kOhm divider and mux
}

uint32_t Sensor_Read(void){
  ADC0->ULLMEM.CPU_INT.ICLR = ADC12_CPU_INT_ICLR_MEMRESIFG0_CLR;
  ADC0->ULLMEM.CTL0 |= ADC12_CTL0_ENC_ON; // re-enable for each single conversion
  ADC0->ULLMEM.CTL1 |= ADC12_CTL1_SC_START;
  // Wait for a fresh result, with a timeout so a stalled ADC is visible.
  for(uint32_t i = 0; i < 100000u; ++i){
    if(ADC0->ULLMEM.CPU_INT.RIS & ADC12_CPU_INT_RIS_MEMRESIFG0_MASK){
      return ADC0->ULLMEM.MEMRES[0] & 0xFFFu;
    }
  }
  return ADC_TIMEOUT;
}

void Mux_Select(uint32_t channel){
  uint32_t requested = channel << 14;
  GPIOA->DOUTCLR31_0 = MUX_SELECT_MASK & ~requested;
  GPIOA->DOUTSET31_0 = requested;
  SysTick_Wait10ms(1);
}

// Returns the average of ADC_SAMPLES conversions in 1/16 counts (divide by READ_SCALE
// for counts), or READ_TIMEOUT. Keeping the fraction matters when the whole
// down-to-up swing is only a few counts.
uint16_t Sensor_ReadAverage(uint32_t channel){
  Mux_Select(channel);
  // Discard the first conversion after a mux switch; the 100 kOhm divider
  // can carry a little charge over from the previous channel.
  if(Sensor_Read() == ADC_TIMEOUT) return READ_TIMEOUT;
  uint32_t sum = 0;
  for(uint32_t sample = 0; sample < ADC_SAMPLES; ++sample){
    uint32_t raw = Sensor_Read();
    if(raw == ADC_TIMEOUT) return READ_TIMEOUT;
    sum += raw;
  }
  return (uint16_t)(sum / (ADC_SAMPLES / READ_SCALE));
}

// The PCB routes PHOTO1 through PHOTO4 to Q3 through Q0.
uint32_t Photo_To_Qubit(uint32_t photoChannel){
  return CHANNELS - 1u - photoChannel;
}

bool Sensor_Sweep(uint16_t readingsByQubit[CHANNELS]){
  for(uint32_t photo = 0; photo < CHANNELS; ++photo){
    uint16_t reading = Sensor_ReadAverage(photo);
    if(reading == READ_TIMEOUT) return false;
    readingsByQubit[Photo_To_Qubit(photo)] = reading;
  }
  return true;
}
