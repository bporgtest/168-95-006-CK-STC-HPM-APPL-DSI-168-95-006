/*  4/07/04
|========================================================================
|
|  HC.C - Accuray Hand Console (Production Version)
|
|  This program implements a very simple 12-button hand console
|  for the Accuray table module.
|
|  This is the prototype version which runs on proto PCB: 168-93-037A.
|
|  Created:   12/13/03   S. Taylor
|
|  Tools:
|     Keil C-compiler, Cygnal IDE
|
|  Routines included in this module:
|
|   MAIN()  - main task loop
|   INIT() - system initialization
|   TIMER0_ISR()  -  Timer 0 interrupt service routine
|   SHOW_VERS()  - print program version string on debug port
|   SHOW_SERNO()  -  show unit serial number
|   DELAY() -  delay 10msec x N 
|   DO_SW_RESET()  -   execute software reset
|   ANALOG_INIT()  -  initialize Analog sub-systems
|   ADC0_CONVERT()  -  initiate an ADC conversion and return result
|   ADC_UPDATE()  -  read & convert ADC values
|   GET_BOARD_TEMP()  -  read board temp. ADC and convert to DegC
|=========================================================================
*/

#include <stdio.h>       // printf...
#include <ctype.h>       // toupper...
#include "regf040.h"	 // SFR declarations
#include "hc_uart.h"     // UART.C defines
#include "hc_can.h"      // CAN.C defines
#include "hc_cfg.h"      // CFG.C defines


#define HC_C             // We are inside HC.C
#include "hc.h"          // global defines

//  *** Global Values ***
WORD  timer;
bit  blink_flag;   /* when to toggle blink LED */
bit  old_tbl_estop;   
bit  old_sys_estop;   

// *** Local Prototypes ***
void init(void);
void show_vers(void);
void delay(int dly);  


/*
|-------------------------------------------
|     MAIN 
|-------------------------------------------
*/
void main (void) {
    BYTE xdata old_sw_0, old_sw_1, old_sw_2, old_sw_3;  
    BYTE xdata old_im;

    init();
    show_vers();
    show_serno();

    // Leave all LED's on for 200msec (CAN LEDs handled in CAN init) 
    LED_ESTOP_YEL_N = 0;   /* first Yellow */
    LED_MOVE_YEL_N = 0;
    LED_ESTOP_GRN_N = 1;
    LED_MOVE_GRN_N = 1;
    BLINK_LED_N = 0;
    SPARE_LED_N = 0;
    delay(20);       
    LED_ESTOP_GRN_N = 0;   /* then Green */
    LED_MOVE_GRN_N = 0;
    LED_ESTOP_YEL_N = 1;
    LED_MOVE_YEL_N = 1;
    delay(20);       
    LED_ESTOP_YEL_N = 1;   /* all OFF */
    LED_MOVE_YEL_N = 1;
    BLINK_LED_N = 1;
    SPARE_LED_N = 1;


    while(1){
        /* every 250msec */
        if(blink_flag){
            BLINK_LED_N = !BLINK_LED_N;   // toggle LED on/off 
            blink_flag = 0;

            adc_update();
        }

        can_update();   /* update CAN task */

        /*** handle LEDs here ***
        |    TBL   SYS   any in Comm  Tvl   | ESTOP   MOVE
        |   estop  estop motion  OK  Bypass |  LED     LED
        |  ---------------------------------|--------------
        |     x     x      x      0    0    |  OFF    OFF
        |     0     0      0      1    0    |  OFF    OFF
        |     0     0      1      1    0    |  OFF    GREEN
        |     0     0      1      1    1    |  OFF    YELLOW
        |     1     x      x      1    0    |  YEL    OFF
        |     0     1      0      1    0    |  GRN    OFF
        |     0     1      1      1    0    |  YEL    GREEN       
        |     0     1      1      1    1    |  YEL    YELLOW       
        */
        if(can_rx2_ok == 0){  /* no COMM */
            LED_ESTOP_GRN_N = 1;  /* OFF */
            LED_MOVE_GRN_N = 1;  /* OFF */
            LED_ESTOP_YEL_N = 1;  /* OFF */
            LED_MOVE_YEL_N = 1;  /* OFF */
        }
        else if(tbl_estop){  /* table E-stop (no motions) */
            LED_MOVE_GRN_N = 1;  /* OFF */
            LED_MOVE_YEL_N = 1;  /* OFF */
            LED_ESTOP_YEL_N = 0;  /* ON */
            LED_ESTOP_GRN_N = 1;  /* OFF */
        }
        else {  /* normal */
            if(sys_estop)  /* note: HC motions still OK */
                LED_ESTOP_GRN_N = 0;  /* ON */
            else
                LED_ESTOP_GRN_N = 1;  /* OFF */
            LED_ESTOP_YEL_N = 1;  /* OFF */

            /* any switch down - LED on */
#if 0
            if(sw_0 || sw_1 || sw_2 || sw_3){
#else
            if(in_motion){  /* any motor in motion */
#endif
                if(tvl_bypass){
                    LED_MOVE_YEL_N = 0;  /* YEL */
                    LED_MOVE_GRN_N = 1;  
                }
                else{
                    LED_MOVE_GRN_N = 0;  /* GRN */
                    LED_MOVE_YEL_N = 1;  
                }
            }
            else{
                LED_MOVE_GRN_N = 1;  /* OFF */
                LED_MOVE_YEL_N = 1;  /* OFF */
            }
        }


        /* show any button change */
        if(  (sw_0 != old_sw_0)
          || (sw_1 != old_sw_1)
          || (sw_2 != old_sw_2)
          || (sw_3 != old_sw_3) ) {
            printf("\nSW3210: %02bX.%02bX.%02bX.%02bXh", sw_3, sw_2, sw_1, sw_0);
            old_sw_0 = sw_0;
            old_sw_1 = sw_1;
            old_sw_2 = sw_2;
            old_sw_3 = sw_3;
        }

        if(tbl_estop != old_tbl_estop){
            old_tbl_estop = tbl_estop;
            if(tbl_estop)
                printf("\nTbl_Estop ON");
            else
                printf("\nTbl_Estop OFF");
        }

        if(sys_estop != old_sys_estop){
            old_sys_estop = sys_estop;
            if(sys_estop)
                printf("\nSys_Estop ON");
            else
                printf("\nSys_Estop OFF");
        }

        if(in_motion != old_im){
            printf("\nIn Motion: %02bXh", in_motion);
            old_im = in_motion;
        }

        do_debug_menu();     /* Debug Menu */

        /* Execute Software Reset if commanded */
        /* (first wait for CAN TX to complete) */
        if(sw_rst_flg && !can_tx_busy){
            do_sw_reset();
        }
    }
}


/*
|------------------------------------------------------------
|   INIT() - system initialization
|
|   This routine is called once immediately after wakeup to
|   initialize the processor and all required routines.
|
|------------------------------------------------------------
*/
void init(void){
    int n;

    // disable watchdog timer
    WDTCN = 0xDE;
    WDTCN = 0xAD;

    // Disable all interrupts
    IE = 0x00;          /* EA = 0 */
    EIE1 = 0x00; 
    EIE2 = 0x00;
    IP = 0x00;           /* all low priority */
    EIP1 = 0x00;
    EIP2 = 0x00;

    SFRPAGE = CONFIG_PAGE;        //Port SFR's on Configuration page (0F)

    //  Configure I/O pins

    P0 = 0xFF;        // P0 outputs high (or input)
    P0MDOUT = 0xF1;   // 1:push-pull outputs:  P0.0 (TX0), P0.4-P0.7 (LEDS)
                      // 0:open-drain/inputs:  rest are inputs
    
    P1 = 0xFF;        // outputs high (or don't care)
    P1MDIN = 0xFF;    // 1:digital I/O:  all
                      // 0:analog input: none
    P1MDOUT = 0x00;   // 1:push-pull outputs: none
                      // 0:open-drain/inputs: all

    P2 = 0xFF;        // outputs high (or don't care)
    P2MDIN = 0xFF;    // 1:digital I/O: all
                      // 0:analog input: none
    P2MDOUT = 0x0F;   // 1:push-pull outputs: P2.3-P2.0 (LEDs)
                      // 0:open-drain/input: P2.7-P2.4 

    P3 = 0xFF;        // outputs high (or don't care)
    P3MDIN = 0xFF;    // 1:digital I/O: all
                      // 0:analog input: none
    P3MDOUT = 0x00;   // 1:push-pull outputs: none
                      // 0:open-drain/input: all


    //   Setup I/O pins and crossbar assignments
    //   Note: all simple I/O except UART0
    XBR0 = 0x04;      // UART0EN  
    XBR1 = 0x00;      // none
    XBR3 = 0x80;      // Configure CAN TX pin (CTX) as push-pull (digital output)
    // Enable Crossbar
    XBR2 = 0x40;      // weakpullups enabled, XBARE
    
    //  disable External data bus
    SFRPAGE = EMI0_PAGE;   // External Memory Interface page (0)
    EMI0CF = 0x00;         // disabled

    //  Configure and switch to Crystal Oscillator
    SFRPAGE = CONFIG_PAGE;          // switch to config page to config oscillator
    OSCXCN = 0x67;                  // start external oscillator; 24.0 MHz Crystal
    for (n=0; n<255; n++);          // delay about 1ms  
    while ((OSCXCN & 0x80) == 0);   // wait for OSC to stabilize
    CLKSEL |= 0x01;                 // switch to external oscillator

    /* Setup Time Based Interrupt
     |    10msec 
     |    Timer 0 in 16-bit mode 1
     |    clk=sysclk/4
     |    reload = 65536-[(24000000/4)*10e-3] = 65536-60000=5536
     */
    SFRPAGE = TIMER01_PAGE;   /* 0 */
    CKCON = 0x11; // Timer1.clk=sysclk, timer0.clk=sysclk/4
    TMOD = 0x21;  // Timer1=8-bit autoreload (mode2)
                  // Timer0=16-bit timer (mode1)
    TL0 = TH0 = 0xFF;  // immediate reload 
    TR0 = 1;      // start timer 0
    ET0 = 1;      // Enable Timer 0 Interrupt


    init_uart();   /* setup UART for 19200 baud debug terminal */
    EA = 1;  /* let her rip! */

    cfg_init();      /* load config[] values */
    can_init();      /* init CAN routines */

    analog_init();   /* init ADC */

}


/*
|-------------------------------------------------------------------------
|  TIMER0_ISR()  -  Timer 0 interrupt service routine
|
|  This routine is called every 10msec as a result of Timer0 overflow.
|
|   
|-------------------------------------------------------------------------
*/
void Timer0_ISR (void) interrupt 1
{
    static BYTE  sec_scaler;
    static BYTE  sw_cnt;
    static BYTE xdata new_sw_0, new_sw_1, new_sw_2, new_sw_3;
    BYTE btemp0, btemp1, btemp2, btemp3;

//    TP29_BLIP = 1;   /* blip */

    TR0 = 0;    /* stop timer 0 */
    TH0 = HIGHBYTE(5536);  /* 10msec */
    TL0 = LOWBYTE(5536);
    TR0 = 1;   /* start timer 0 */

    timer++;   /* global tick timer */

    /* increment 1/4 second timer */
    sec_scaler++;
    if(sec_scaler >= 25){  /* every 250msec */
        sec_scaler = 0;
        blink_flag = 1; 
    }

    // handle CAN timer task
    can_tmr_task();

    /*  read and debounce pushbuttons */
    btemp0 = (~P0) & 0x0C;
    btemp1 = (~P1) & 0xFF;
    btemp2 = (~P2) & 0xF0;
    btemp3 = (~P3) & 0xFF;
    if((btemp0 != new_sw_0)
      || (btemp1 != new_sw_1)
      || (btemp2 != new_sw_2)
      || (btemp3 != new_sw_3)){
        new_sw_0 = btemp0;
        new_sw_1 = btemp1;
        new_sw_2 = btemp2;
        new_sw_3 = btemp3;
        sw_cnt = 5;
    }
    else{  /* no change this time */
        if(sw_cnt)
            sw_cnt--;
        else{ 
            /* if no change for 50msec, then use new value */
            sw_0 = new_sw_0;
            sw_1 = new_sw_1;
            sw_2 = new_sw_2;
            sw_3 = new_sw_3;
        }
    }


//    TP29_BLIP = 0;   /* blip */

}


/*
|-------------------------------------------------------------------------
|   SHOW_VERS()  - print program version string on debug port
|--------------------------------------------------------------------------
*/
void show_vers(void)
{
    /* Show version string in format of
     |   "Version Name, 1.23 3/15/02 - Mar 15 08:19:50 2002"
     |   where Version Name and version #'s are defined
     |   in project.h file.
     */
    printf("\n%s, %bd.%02bd - %s %s", 
        Version_Name, 
        Version_Major,
        Version_Minor,
        __TIME__,
        __DATE__
    );
}

/*
|-----------------------------------------------
|   SHOW_SERNO()  -  show unit serial number
|-----------------------------------------------
*/
void show_serno(void)
{
    printf("\nUnit Serial Number: %u", config[CFG_SERNO]);
}


/*
|---------------------------------------
|   DELAY() -  delay 10msec x N 
|---------------------------------------
*/
void delay(int dly)  
{
    int stime;
    
    stime = timer;
    while(timer - stime < dly){ }; 
}

/*
|-------------------------------------------------------------------------
|  DO_SW_RESET()  -   execute software reset
|--------------------------------------------------------------------------
*/
void do_sw_reset(void)
{
    printf("\n** Software Reset...");
    EA = 0;

    SFRPAGE = 0;
    RSTSRC = 0x03;  /* force H/W reset and maintain VDD monitoring */

}    

/*
|---------------------------------------------------------------
|  ANALOG_INIT()  -  initialize Analog sub-systems
|
|  ADC0 - 12-bit ADC
|  ADC2 -  8-bit ADC (not used)
|  DAC0/1 - DAC outputs (not used)
|  REF0 - Analog reference
|  CMP0 - Comparators
|---------------------------------------------------------------
*/
void analog_init(void){

    SFRPAGE = ADC0_PAGE;   /* 0 */
    REF0CN = 0x07;   /* use internal VREF, enable Temp sensor */


    /* 12-bit ADC0 */
    HVA0CN = 0x00;   /* HVAMP disabled */
    ADC0CF = 0xF8;   /* use SYSCLK/32, PGA gain = 1 */
    ADC0CN = 0xC0;   /* ADC0 enabled, LP tracking mode, manual start, right justify */

    AMX0CF = 0x00;   /* all single-ended inputs */
    AMX0SL = 0x0F;   /* select MUX ch: 15 = temp sensor */

    /* 8-bit ADC2 */
    SFRPAGE = ADC2_PAGE;   /* 2 */
    AMX2CF = 0x00;   /* All signled-ended inputs */
    AMX2SL = 0;      /* select CH0 (to start) */
    ADC2CF = 0x39;   /* SYSCLK/8, gain = 1 */
    ADC2CN = 0xC0;   /* ADC2 enabled, LP tracking mode, manual start */


    /* DAC0/1 outputs */
    SFRPAGE = DAC0_PAGE;   /* 0 */
    DAC0CN = 0x00;   /* Disable DAC0  */

    SFRPAGE = DAC1_PAGE;   /* 0 */
    DAC1CN = 0x00;   /* Disable DAC1  */

    /* others are not used */

}

/*
|-----------------------------------------------------------------------
|   ADC0_CONVERT()  -  initiate an ADC conversion and return result
|
|   This routine will initiate a conversion using ADC0, then
|   wait for and return the 12-bit result.
|
|   These channels are available:
|     0 = spare
|     1 = spare
|     2 = spare
|     3 = spare
|     4 = HVDA - 24V motor supply monitor
|     5 = AGND 
|     6 = P3EVEN (not available)
|     7 = P3ODD (not available)
|     8 = Temp Sensor
|
|   Result is returned as 16-bit unsigned value, left justified.
|
|  *** Note *** This routine doesn't seem to work correctly when
|  called from TIMER IRQ routine?  Not sure why but we hang here!
|------------------------------------------------------------------
*/
WORD  adc0_convert(BYTE ch)
{

    SFRPAGE = ADC0_PAGE;   /* 0 */
    
    AMX0SL = ch;    /* select MUX channel */
    AD0INT = 0;
    AD0BUSY = 1;    /* start conversion */
    while(!AD0INT){};
    return(ADC0);   /* return 16-bit value */

}


/*
|-------------------------------------------------------------
|   ADC_UPDATE()  -  read & convert ADC values
|
|   Scale factors are derived such that:
|     value = (adc * scaler) / 4096
|
|   24V monitor:
|     scaler = 2.41v * 12v/v * 10 = 289 = value at full scale
|   
|-------------------------------------------------------------
*/
void adc_update(void){

    int itemp;

    // use ADC0 ch0 to measure 24V Motor supply
    // 
    itemp = adc0_val[ADC0_CH0] = adc0_convert(ADC0_CH0);
    itemp = itemp - config[CFG_ADC0_OFFS];
    itemp = ((long)itemp * (long)config[CFG_ADC0_SCALER]) >> 12;
    if(itemp < 0)
        mon_24 = 0;
    else
        mon_24 = itemp;

    // use on-chip sensor for Board temperature
    btemp_degc = get_board_temp();

}


/*
|-------------------------------------------------------------------
|   GET_BOARD_TEMP()  -  read board temp. ADC and convert to DegC
|
|   Use built in die temperature sensor on Cygnal 8051C040 to
|   determine board temperature.
|
|   Temp (degC) ~= ((adc-1319)*843)/4096
|
|   Note: Equation is derived from data sheet description, based
|         on Vref = 2.41v.
|   
|-------------------------------------------------------------------
*/
BYTE get_board_temp(void)
{
    int itemp;

    #define  BTEMP_SCALE   843
    #define  BTEMP_OFFS   1319

    /* convert ADC channel - store result for debug */
    itemp = adc0_val[ADC0_BTEMP] = adc0_convert(ADC0_BTEMP);

    /* convert to Deg C */
    itemp = itemp - 1319;
    itemp = ((long)itemp * 843L) >> 12;
    if(itemp < 0)
        return(0);
    else
        return((BYTE)itemp);
}

/* end HC.C */

