// Hardware PWM and the demo's qubit-to-motor mapping.
#include "servos.h"
#include "board.h"
#include <ti/devices/msp/msp.h>
#include <ti/driverlib/dl_timera.h>
#include "../inc/LaunchPad.h"
#include "../inc/Clock.h"

#define SERVO_PERIOD_US 20000u
#define SERVO_DOWN_US     500u // calibrate endpoints to the installed servo
#define SERVO_UP_US      2500u // target 180 degrees of travel

typedef struct {
  GPTIMER_Regs *timer;
  DL_TIMER_CC_INDEX compare;
  uint32_t pinIndex;
  uint32_t pinFunction;
} ServoOutput;

// Physical connector order. The PCB swaps the MOTOR2 and MOTOR3 net names.
static const ServoOutput Servos[CHANNELS] = {
  {TIMA0, DL_TIMER_CC_0_INDEX, PA8INDEX,  IOMUX_PINCM19_PF_TIMA0_CCP0},
  {TIMA1, DL_TIMER_CC_0_INDEX, PA10INDEX, IOMUX_PINCM21_PF_TIMA1_CCP0},
  {TIMA0, DL_TIMER_CC_1_INDEX, PA9INDEX,  IOMUX_PINCM20_PF_TIMA0_CCP1},
  {TIMA1, DL_TIMER_CC_1_INDEX, PA11INDEX, IOMUX_PINCM22_PF_TIMA1_CCP1},
};

void Servo_Set(uint32_t channel, bool useLongPulse){
  const ServoOutput *servo = &Servos[channel];
  uint32_t pulse = useLongPulse ? SERVO_UP_US : SERVO_DOWN_US;
  // The down counter drives high on reload and low on the compare match.
  DL_TimerA_setCaptureCompareValue(servo->timer, SERVO_PERIOD_US - 1u - pulse, servo->compare);
}

// Physical MOTOR connector indices in qubit order Q0, Q1, Q2, Q3.
static const uint8_t Motor_By_Qubit[CHANNELS] = {2u, 1u, 0u, 3u};

void Demo_Servo_Set(uint32_t qubit, bool raised){
  uint32_t channel = Motor_By_Qubit[qubit];
  bool reversed = (DEMO_SERVO_REVERSED_MASK & (1u << channel)) != 0;
  Servo_Set(channel, raised != reversed);
}

static void ServoTimer_Init(GPTIMER_Regs *timer, bool fourChannels){
  const DL_TimerA_ClockConfig clock = {
    .clockSel = DL_TIMER_CLOCK_BUSCLK,
    .divideRatio = DL_TIMER_CLOCK_DIVIDE_8,
    .prescale = 9u, // 80 MHz / 8 / 10 = 1 MHz
  };
  const DL_TimerA_PWMConfig pwm = {
    .pwmMode = DL_TIMER_PWM_MODE_EDGE_ALIGN,
    .period = SERVO_PERIOD_US,
    .isTimerWithFourCC = fourChannels,
    .startTimer = DL_TIMER_STOP,
  };
  DL_TimerA_reset(timer);
  DL_TimerA_enablePower(timer);
  Clock_Delay(24);
  DL_TimerA_setClockConfig(timer, &clock);
  DL_TimerA_initPWMMode(timer, &pwm);
  DL_TimerA_setCounterControl(timer, DL_TIMER_CZC_CCCTL0_ZCOND,
      DL_TIMER_CAC_CCCTL0_ACOND, DL_TIMER_CLC_CCCTL0_LCOND);
  DL_TimerA_setCCPDirection(timer, DL_TIMER_CC0_OUTPUT | DL_TIMER_CC1_OUTPUT);
  DL_TimerA_enableClock(timer);
}

void Servos_Init(uint32_t initialLongPulseMask){
  ServoTimer_Init(TIMA0, true);
  ServoTimer_Init(TIMA1, false);
  for(uint32_t ch = 0; ch < CHANNELS; ++ch){
    const ServoOutput *servo = &Servos[ch];
    Servo_Set(ch, (initialLongPulseMask & (1u << ch)) != 0);
    DL_TimerA_setCaptCompUpdateMethod(servo->timer, DL_TIMER_CC_UPDATE_METHOD_ZERO_EVT,
        servo->compare);
  }
  DL_TimerA_enableShadowFeatures(TIMA0);
  DL_TimerA_enableShadowFeatures(TIMA1);
  DL_TimerA_startCounter(TIMA0);
  DL_TimerA_startCounter(TIMA1);
  for(uint32_t ch = 0; ch < CHANNELS; ++ch){
    IOMUX->SECCFG.PINCM[Servos[ch].pinIndex] = 0x80u | Servos[ch].pinFunction;
    SysTick_Wait10ms(20); // stagger the startup motion
  }
}
