// MinQ-II application mode selection.
#include "demo.h"
#include "diagnostics.h"

#define APP_DEMO 0
#define APP_MUX_TEST 1
#define APP_LCD_TEST 2
#define APP_ADC_TEST 3
#ifndef APP_MODE
#define APP_MODE APP_DEMO
#endif

int main(void){
  switch(APP_MODE){
    case APP_MUX_TEST: return MuxTest_Run();
    case APP_LCD_TEST: return main1();
    case APP_ADC_TEST: return AdcTest_Run();
    default: return Demo_Run();
  }
}
