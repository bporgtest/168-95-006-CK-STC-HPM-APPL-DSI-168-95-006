/*
|=============================================================
|   HC.H   -   Defines for HC.C
|
|=============================================================
*/


/*  Version numbers follow form of:  x.yy
 |      x = major version:  0..9
 |      y = minor version: 00..99
 */
#define Version_Name   "Accuray Hand Console "
#define Version_Major  0x01
#define Version_Minor  0x04   /* V1.04 */
#define Version_Year     8    /* base year 2000 */
#define Version_Month    1    /* Jan */
#define Version_Day      9


// *** Common Defines **
#if !defined(BYTE_DEF)
  typedef unsigned char BYTE;
  typedef unsigned int WORD;
  typedef unsigned long;
  #define BYTE_DEF
#endif

#if !defined(min)
  #define MAX(a,b) ((a) > (b)) ? (a) : (b))
  #define MIN(a,b) ((a) < (b)) ? (a) : (b))
  #define RANGE_LMT(a, l, h) (((a) > (h)) ? (h) : (((a) < (l)) ? (l) : (a)))
#endif

#if !defined(LOWBYTE)
  #define LOWBYTE(word)   ((BYTE)( (word)&0xFF) )
  #define HIGHBYTE(word)  (LOWBYTE( (word)>>8 ) )
  #define DIM(x)          (sizeof(x) / sizeof(x[0]))
#endif

//  *** Global Values ***
//  These values are owned by SCAN.C module and
//  are "extern" to other modules.
//
#if defined(HC_C)
  #define  _EXTRN_            // inside CAMP.C module
#else
  #define  _EXTRN_  extern    // all other modules
#endif


/*** Global Variables ***/
_EXTRN_ bit   ea_flg;           // holds copy of EA flag bit
_EXTRN_ WORD  timer;

_EXTRN_ bit   tbl_estop;        // 1= TM reports Table ESTOP condition
_EXTRN_ bit   sys_estop;        // 1= TM reports System ESTOP condition
_EXTRN_ bit   tvl_bypass;       // 1= TM reports Travel Limits Bypassed
_EXTRN_ bit   sw_rst_flg;      // 1=execute Software reset


_EXTRN_ BYTE xdata in_motion;   // which axis are currently in motion
  #define   XIM    0x01     // X in motion
  #define   YIM    0x02     // Y in motion
  #define   ZIM    0x04     // Z in motion
  #define   PIM    0x08     // P in motion
  #define   RIM    0x10     // R in motion

_EXTRN_ BYTE xdata sw_0;  /* debounced switches #0 */
  /* Note: Head up/down reversed */
  #define   SW0_RR_SLOW_KEY    0x04   /* P0.2 SW1 - Roll Right (+) Slow */
  #define   SW0_RR_FAST_KEY    0x08   /* P0.3 SW2 - Roll Right (+) fast */

_EXTRN_ BYTE xdata sw_1;  /* debounced switches #1 */
  #define   SW1_YM_SLOW_KEY  0x01  /* P1.0 SW15 - Y- Slow */
  #define   SW1_YM_FAST_KEY  0x02  /* P1.1 SW16 - Y- fast */
  #define   SW1_XP_SLOW_KEY  0x04  /* P1.2 SW17 - X+ Slow */
  #define   SW1_XP_FAST_KEY  0x08  /* P1.3 SW18 - X+ fast */
  #define   SW1_XM_SLOW_KEY  0x10  /* P1.4 SW19 - X- Slow */
  #define   SW1_XM_FAST_KEY  0x20  /* P1.5 SW20 - X- fast */
  #define   SW1_TREAT_KEY    0x40  /* P1.6 SW21 - TREAT */
  #define   SW1_HOME_KEY     0x80  /* P1.7 SW22 - HOME */

_EXTRN_ BYTE xdata sw_2;  /* debounced switches #2 */
  #define   SW2_ZP_SLOW_KEY  0x10  /* P2.4 SW11 - Z+ Slow */
  #define   SW2_ZP_FAST_KEY  0x20  /* P2.5 SW12 - Z+ fast */
  #define   SW2_YP_SLOW_KEY  0x40  /* P2.6 SW13 - Y+ Slow */
  #define   SW2_YP_FAST_KEY  0x80  /* P2.7 SW14 - Y+ fast */

_EXTRN_ BYTE xdata sw_3;  /* debounced switches #3 */
  #define   SW3_RL_SLOW_KEY   0x01 /* P3.0 SW3  - Roll Left (-) Slow */
  #define   SW3_RL_FAST_KEY   0x02 /* P3.1 SW4  - Roll Left (-) Fast */
  #define   SW3_HDDN_SLOW_KEY 0x04 /* P3.2 SW5  - Head Down (-) Slow */
  #define   SW3_HDDN_FAST_KEY 0x08 /* P3.3 SW6  - Head Down (-) fast */
  #define   SW3_HDUP_SLOW_KEY 0x10 /* P3.4 SW7  - Head Up (+) Slow */
  #define   SW3_HDUP_FAST_KEY 0x20 /* P3.5 SW8  - Head Up (+) fast */
  #define   SW3_ZM_SLOW_KEY   0x40 /* P3.6 SW9  - Z- Slow */
  #define   SW3_ZM_FAST_KEY   0x80 /* P3.7 SW10 - Z- fast */


_EXTRN_ WORD xdata adc0_val[9];  // ADC0 values
   #define  ADC0_CH0         0   // 24V Mon
   #define  ADC0_CH1         1   // spare
   #define  ADC0_CH2         2   // spare
   #define  ADC0_CH3         3   // spare
   #define  ADC0_CH4         4   // HVDA
   //                        5   // AGND
   //                        6   // P3EVEN
   //                        7   // P3ODD
   #define  ADC0_BTEMP       8   // Board Temperature

_EXTRN_ WORD xdata mon_24;     // 24V monitor (x0.1v)
_EXTRN_ BYTE xdata btemp_degc; // board temperature (Deg C)


/*  Port Usage   */
sbit   LED_D1    = P2^0;    /* P2.0 LED_D1 output (0=ON) */
#define  RX_LED_N   LED_D1  /* Wink for CAN RX */
sbit   LED_D2    = P2^1;    /* P2.1 LED_D2 output (0=ON) */
#define  TX_LED_N   LED_D2  /* wink for CAN TX */
sbit   LED_D3    = P2^2;    /* P2.2 LED_D3 output (0=ON) */
#define  BLINK_LED_N   LED_D3  /* Blink every second */
sbit   LED_D4    = P2^3;    /* P2.3 LED_D4 output (0=ON) */
#define  SPARE_LED_N   LED_D3  /* Spare */

#if 0
sbit   LED_ESTOP_YEL_N   = P0^4;    /* P0.4 LED output (0=ON) */
sbit   LED_ESTOP_GRN_N   = P0^5;    /* P0.5 LED output (0=ON) */
sbit   LED_MOVE_YEL_N    = P0^6;    /* P0.6 LED output (0=ON) */
sbit   LED_MOVE_GRN_N    = P0^7;    /* P0.7 LED output (0=ON) */
#else /* FIX PCB layout problem: ESTOP & MOVE LEDs are reversed */
   /* Also YEL & GRN are reversed */
sbit   LED_MOVE_GRN_N    = P0^4;    /* P0.4 LED output (0=ON) */
sbit   LED_MOVE_YEL_N    = P0^5;    /* P0.5 LED output (0=ON) */
sbit   LED_ESTOP_GRN_N   = P0^6;    /* P0.6 LED output (0=ON) */
sbit   LED_ESTOP_YEL_N   = P0^7;    /* P0.7 LED output (0=ON) */
#endif

sbit   SW1       = P0^2;    /* P0.2 SW1 - HD UP Slow */
sbit   SW2       = P0^3;    /* P0.3 SW2 - HD UP Fast */
sbit   SW3       = P3^0;    /* P3.0 SW3 - HD DN slow */
sbit   SW4       = P3^1;    /* P3.1 SW4 - HD DN fast */
sbit   SW5       = P3^2;    /* P3.2 SW5 - Roll LF slow */
sbit   SW6       = P3^3;    /* P3.3 SW6 - Roll LF fast */
sbit   SW7       = P3^4;    /* P3.4 SW7 - Roll RT slow */
sbit   SW8       = P3^5;    /* P3.5 SW8 - Roll RT fast */
sbit   SW9       = P3^6;    /* P3.6 SW9 - X- slow */
sbit   SW10      = P3^7;    /* P3.7 SW10 - X- fast */
sbit   SW11      = P2^4;    /* P2.4 SW11 - X+ slow */
sbit   SW12      = P2^5;    /* P2.5 SW12 - X+ fast */
sbit   SW13      = P2^6;    /* P2.6 SW13 - Y- slow */
sbit   SW14      = P2^7;    /* P2.7 SW14 - Y- fast */
sbit   SW15      = P1^0;    /* P1.0 SW15 - Y+ slow */
sbit   SW16      = P1^1;    /* P1.1 SW16 - Y+ fast */
sbit   SW17      = P1^2;    /* P1.2 SW17 - Z+ slow */
sbit   SW18      = P1^3;    /* P1.3 SW18 - Z+ fast */
sbit   SW19      = P1^4;    /* P1.4 SW19 - Z- slow */
sbit   SW20      = P1^5;    /* P1.5 SW20 - Z- fast */
sbit   SW21      = P1^6;    /* P1.6 SW21 - Home */
sbit   SW22      = P1^7;    /* P1.7 SW22 - Treat */



// *** HC.C Prototypes ***
void init(void);
void show_vers(void);
void show_serno(void);
void delay(int dly);
void do_sw_reset(void);
void analog_init(void);
WORD  adc0_convert(BYTE ch);
void adc_update(void);
BYTE get_board_temp(void);

// *** DBG.C prototypes ***
void do_debug_menu(void);
void show_debug_data(void);
void do_debug_exit(void);


#undef  _EXTRN_
