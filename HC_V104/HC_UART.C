/*  UART.C  -  4/02/03
|=========================================================================
|
|  UART.C  
| 
|  Routines to handle Serial Port UART task using Cygnal 8051C040 UART0.
| 
|  Routines in this module:
|   INIT_UART()  -  initialize serial debug channel
|   if_getchar()  - return serial character (if available)
|   _getkey() - low level get character (no echo)
|   gets() - input string
|   clear_screen()  -  clear debug terminal screen
|   PUTCHAR() - send char to terminal
| 
|  These routines are setup to work in conjunction with the
|  Keil library routines:
|    getchar()
|    printf()
|    scanf() 
|    etc...
|
|  Notes:
|    1)  CAUTION!!! - these routines set the SFRPAGE register to 0
|        to access the serial registers.   Calling routines must remember
|        to restore SFRPAGE values as needed between printouts.
|
|
|  Created:  4/28/03  S. Taylor
|  Updated:  4/29/03  S. Taylor
|========================================================================= 
*/

#include <ctype.h>       // isprint()
#include "regf040.h"	 // SFR declarations
#include "hc.h"        // project defines
#include "hc_cfg.h"      // CFG.C defines

#define UART_C
#include "hc_uart.h"     // global defines


/*
|-------------------------------------------------------------------------
|   INIT_UART()  -  initialize serial debug channel
|--------------------------------------------------------------------------
*/
void init_uart(void)
{

    /* Setup UART0
    |    19200 baud, 8N1, polled mode
    |    Timer 1 provides baud clock.
    |    Timer1 clk = sysclk = 24e6 (assumes SMOD=1)
    |    Reload = 256-(clk/16*baud)=256-(1.5e6/19200)=256-78=178
    |
    |   Note: sysclk should be configured for 24.000mhz prior to
    |         coming here...
    */
    SFRPAGE = TIMER01_PAGE;   /* also UART0_PAGE (0) */
    CKCON |= 0x10;   // Timer1.clk=sysclk, timer0.clk=unchanged
    TMOD = (TMOD & 0x0F) | 0x20;  // Timer1=8-bit autoreload (mode2)
    TL1 = 0xFF;      // immediate reload
    TH1 = 178;       // 19200 baud
    TR1 = 1;         // go

    SSTA0 = 0x10;    // SMOD0=1, RX/TXclk=timer1
    SCON0 = 0x50;    // mode 1: 8-bit UART 
    TI0 = 1;         // start with TX Ready 
    RI0 = 0;         // none received 

}



/*
|--------------------------------------------------------------
|  if_getchar()  - return serial character (if available)
|
|  return next character if available, otherwise
|  return NULL (0);
|--------------------------------------------------------------
*/
char if_getchar(void)
{
    char c;

    SFRPAGE = UART0_PAGE;   /* page 0 */
    if(RI0){
        c = getchar();
    }
    else{
        c = 0;
    }
    return(c);
}


/*
|--------------------------------------------------------------
|  _getkey() - low level get character (no echo)
|
|  return next character - wait if needed
|--------------------------------------------------------------
*/
char _getkey (void)
{
    char c;

    SFRPAGE = UART0_PAGE;   /* page 0 */
    while(!RI0){};  /* wait for character ready */
    c = SBUF0;
    RI0 = 0;
    return(c);
}


/*
|--------------------------------------------------------------
|  gets() - input string
|
|  This routine replaces the standard library version of gets().
|  This version will abort on any <ESC> or <Cntrl-C> key and 
|  will leave an <ESC> character in the first string position.
|  Otherwise it works the same as the normal gets().
|
|  Note:  this routine includes MXLEN parameter to match the
|         verion in the Keil library, even though this isn't
|         standard ANSI.
|--------------------------------------------------------------
*/
char *gets(char *s, int mxlen)
{
    char c;
    char *ps;
    
    ps = s;   /* mark beginning of string */
    while(1){
        c = _getkey();  /* no echo */
        if(c == '\r'){
            putchar('\n');   /* also echo's '\r' */
            break;
        }
        else if(c == ESC){  /* abort on <ESC> */
            s = ps;  /* dump any char's so far */
            *s++ = ESC;  
            break;
        }
        else if(c == CNTL_C){
            s = ps;
            *s++ = ESC;  
            break;
        }
        else if(c == '\b'){  /* BKSP */
            if(s > ps){  /* any char in string? */
                putchar('\b');
                putchar(' ');
                putchar('\b');
                s--;
            }
            else{   /* return with just <BKSP> in buffer */
                s = ps;
                *s++ = c;
                break;
            }
        }
        else if((s-ps) >= mxlen) {   /* stop when full */
            break;
        }
        else{
            *s++ = c;
            putchar(c);  /* echo */
        }
    }
    *s = '\0';
    if((c == ESC)||(c == CNTL_C))
        return(0);
    else
        return(s);
}



/*
|-------------------------------------------------------------------------
|   clear_screen()  -  clear debug terminal screen
|--------------------------------------------------------------------------
*/
void clear_screen(void)
{

    if((BYTE)config[CFG_DB_TERM_TYPE] == 1){    /* VT52 terminal (Hyperterminal) */
        putchar(ESC); 
        putchar('H');  /* home */
        putchar(ESC);
        putchar('J');  /* clr screen */
    }
    else{    /* TV910/920 terminal (XTALK) */
        putchar(26);   /* ^Z = home & clr screen */
    }
}


/*
|-------------------------------------------------------------------------
|  PUTCHAR() - send char to terminal
|     expands '\n' into CR LF
|--------------------------------------------------------------------------
*/
char putchar (char c)  {

    SFRPAGE = UART0_PAGE;   /* page 0 */
    if (c == '\n')  {
        while (!TI0);
        TI0 = 0;
        SBUF0 = '\r';                /* output CR  */
    }
    while (!TI0);
    TI0 = 0;
    return (SBUF0 = c);
}

/* end uart.c */
