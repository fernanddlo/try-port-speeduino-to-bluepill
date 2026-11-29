#ifndef AUX_H
#define AUX_H

#include "config_pages.h"
#include "statuses.h"

void initialiseAuxPWM(void);
void vvtControl(void);
void initialiseFan(uint8_t fanPin);

void fanControl(void);

void vvt1On(void);
void vvt1Off(void);
void vvt2On(void);
void vvt2Off(void);

void fanOn(void);
void fanOff(void);

#ifndef MINIMAL_ECU
void airConControl(void);
void initialiseAirCon(void);
void boostControl(void);
void boostDisable(void);
void nitrousControl(void);
void wmiControl(void);
#endif

#if defined(PWM_FAN_AVAILABLE)//PWM fan not available on Arduino MEGA
extern uint16_t fan_pwm_max_count; //Used for variable PWM frequency
void fanInterrupt(void);
#endif

extern uint16_t vvt_pwm_max_count; //Used for variable PWM frequency
#ifndef MINIMAL_ECU
extern uint16_t boost_pwm_max_count; //Used for variable PWM frequency

void boostInterrupt(void);
#endif
void vvtInterrupt(void);

#endif