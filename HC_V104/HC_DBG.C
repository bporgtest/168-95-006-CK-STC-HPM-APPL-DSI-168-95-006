/*  2/11/04
|========================================================================= 
| 
|  HC_DBG.C   
| 
|  Debug Routines for Accuray Handheld Pendant 
|
|  Routines in this module:
|    do_debug_menu() - process debug commands
|    SHOW_DEBUG_DATA() - show misc. debug data on debug terminal
|    DO_SW_RESET()  -   execute software reset
|    DO_DEBUG_EXIT()  -  exit to debug monitor
|========================================================================= 
*/

#include <stdio.h>       // printf...
#include <ctype.h>       // toupper...
#include "regf040.h"     // SFR declarations
#include "hc.h"          // HC project defines
#include "hc_uart.h"     // UART.C defines
#include "hc_can.h"      // CAN.C defines
#include "hc_cfg.h"      // CFG.C defines

bit db_show_flag;
void show_debug_data(void);


/*** Local Prototypes ***/


/*
|---------------------------------------------------
|   DO_DEBUG_MENU()  -  handle debug menu tasks
|---------------------------------------------------
*/
void do_debug_menu(void)
{
    char c;
    static xdata BYTE db_timer = 0;
    xdata char btemp;

    if(db_show_flag){
        btemp = LOWBYTE(timer);  /* global 10msec ticker.. */
        if (btemp-db_timer > 50){  /* every 50x10msec = 1/2 second */
            if((BYTE)config[CFG_DB_TERM_TYPE] == 1){  /* ANSI terminal */
                putchar(ESC);
                putchar('H'); 
            }
            else{   /* TV920 terminal */
                putchar(0x1E);   /* home cursor (no clear screen) */
            }
            show_debug_data();        
            db_timer = btemp;
        }
    }

    c = if_getchar();  /* get character (if available) */
    if(c){
        switch(toupper(c)){
            case '?':
                show_vers();
                show_serno();
                printf("\n A - Show debug data ");
                printf("\n C - Enter Config values");
                printf("\n D - show CAN status");
                printf("\n U - CFG Utility menu");
                printf("\n X - Clear screen");
                printf("\n^A - Toggle debug data show");
                printf("\n^R - software RESET");
                break;

            case 'A':
                show_debug_data();
                break;

            case 'C': /* set Config values */
                cfg_enter();
                break;

            case 'D': /* show CAN data */
                can_show_stat();
                break;

            case 'X':  
                clear_screen();
                break;

            case 'U':  /* CFG util */
                cfg_util();
                break;

            case CNTL_A:  /* toggle continuous SHOW status */
                db_show_flag = !db_show_flag;
                if(db_show_flag){
                    clear_screen();
                }
                break;

            case CNTL_R:  /* software RESET */
                printf("\nReset: 1=HW Reset, 2=Exit to Boot Loader: ");
                c = getchar();
                if(c == '1')
                    do_sw_reset();
                else if(c == '2')
                    do_debug_exit();
                break;

            default:
                db_show_flag = 0;
                printf("\n");
                break;

        }
        putchar('\n');
    }
}



/*
|-------------------------------------------------------------------------
|   SHOW_DEBUG_DATA() - show Debug data values
|-------------------------------------------------------------------------- 
*/
void show_debug_data(void)
{
   
    printf("\n*** Debug Data ***");

    printf("\nADC0[0]:%5u  24V:%2u.%uV  Btemp:%2bu DegC  ",
        adc0_val[0], 
        mon_24/10, mon_24%10, 
        btemp_degc
        );


    printf("\nP0:%02bX P1:%02bX P2:%02bX P3:%02bX",
       P0, P1, P2, P3);

    printf("\nSW_0:%02bX  SW_1:%02bX  SW_2:%02bX  SW_3:%02bX",
        sw_0, sw_1, sw_2, sw_3);

//  ** Add interesting print outs here **

    printf("\n\n");
}


/*
|-------------------------------------------------------------------------
|  DO_DEBUG_EXIT()  -  Exit to Boot Loader
|--------------------------------------------------------------------------
*/
void do_debug_exit(void)
{
    void (*f)(void);

    printf("\n** Exiting to Boot Loader...");
    EA = 0;

    /* jump to absolute addr 0x00AB */
    f = 0x00AB;
    f();

}    


/* end DBG.C */

