/*
|========================================================================= 
| 
|  HC_CFG.C  
| 
|  Config Menu Routines.  These routines provide a mechanism for 
|  non-volatile storage and control of configuration items.
|
|  Routines in this module:
|    CFG_ENTER()  -  interactive entry of CONFIG parameters
|    CFG_UTIL()  -  CONFIG[] utility menu
|    CFG_SAVE()  -  save CONFIG[] to FLASH memory
|    CFG_INIT()  -  initialize CONFIG[] array from FLASH
|    CFG_LOAD_DEF()  -  load CONFIG defaults
|
|========================================================================= 
*/

#include <stdio.h>
#include <regf040.h>	 // SFR declarations

#include "hc.h"
#include "hc_uart.h"        

#define  CFG_C
#include "hc_cfg.h"       
#undef   CFG_C


/*
|-------------------------------------------------------------------------
|  CFG_ENTER()  -  interactive entry of CONFIG parameters
|
|  This routine prompts the user to view and optionally adjust
|  configuration parameter values.  Each parameter is displayed
|  as a text string followed by the value.   The user can
|  enter a new value or skip it and move to the next parameters.
|
|  These actions are supported:
|
|    <Enter> - advanced to next parameter.
|    <Bksp>  - backup to previous parameter.
|    <Esc>   - abort entry, exit menu
|    value<Enter> - store new value.  Value is limited to 
|                   appropriate min/max range for the particular
|                   parameter.
|   
|   0x(value)  - enter HEX value.
|
|
|--------------------------------------------------------------------------
*/
void cfg_enter(void)
{
    int itemp;
    int stat;
   

    BYTE i;
    BYTE fmt;
    BYTE addr;
    int  min;
    int  max;
    BYTE update_flag;
    
    update_flag = 0;
    printf("\n*** Configure System Values ***\n");
    i = 0;
    while(i < NUM_CFG_DEF){
        addr = cfg[i].cfg_addr;
        fmt = cfg[i].disp_format;
        min = cfg[i].min_data;
        max = cfg[i].max_data;

        itemp = config[addr];
        printf("%s", cfg[i].desc);
        if(fmt == 0)  /* unsigned decimal */
            printf(" [%6u]: ", itemp);
        else if(fmt == 1)  /* signed decimal */
            printf(" [% 6d]: ", itemp);
        else if(fmt == 2)   /* HEX BYTE */
            printf(" [   %02bXh]: ", LOWBYTE(itemp));
        else if(fmt == 3)   /* HEX WORD */
            printf(" [ %04Xh]: ", itemp);

        gets(sbuf, SBUFLEN);
        if(sbuf[0] == ESC){  /* abort entry */
            break;
        }
        else if(sbuf[0] == '\b'){   /* backup one parameter */
            if(i > 0)
                i--;
            printf("\n");
        }
        else{ 
            /* allow entry in any format */
            stat = sscanf(sbuf, "%i", &itemp);
            if(stat == 1){
                if(fmt == 1) {  /* signed */
                    if(itemp > max)
                       itemp = max;
                    else if(itemp < min)
                       itemp = min;
                }
                else{  /* unsigned */
                    if((WORD)itemp > (WORD)max)
                       itemp = max;
                    else if((WORD)itemp < (WORD)min)
                       itemp = min;
                }
                config[addr] = itemp;
                update_flag = 1;

                switch(cfg[i].action){
                    case 0:   /* no action */
                    default:
                        break;

                }
            }  /* end if stat==1 */
            else{  /* nothing entered - advance to next item */
                i++;
            }
        }
    }

    // If any value was updated, then we need to also update
    // non-volatile array in FLASH.
    //
    if(update_flag){
        cfg_save();
    }
    printf("\n");
}




/*
|-------------------------------------------------------------------------
|  CFG_UTIL()  -  CONFIG[] utility menu
|-------------------------------------------------------------------------
*/
void cfg_util(void)
{
    char c;
    BYTE addr;
    int itemp;
    int stat;
    BYTE update_flag;  
    
    printf("\nCFG Utility Menu> 1=Edit, 2=Load Defaults, 3=Show Non-Defaults: ");
    c = getchar();
    if(c == '1'){  /* interactive Edit */
        addr = 0;
        update_flag = 0;
        while(1){
            printf("\nEnter CONFIG Addr [0..63]: ");
            gets(sbuf, SBUFLEN);
            if(sbuf[0] == ESC)
               break;
            stat = sscanf(sbuf, "%d", &itemp);
            if(stat == 1){
                addr = itemp;
                if(addr > CONFIG_SIZE)
                    addr = CONFIG_SIZE-1;
            }
            while(1){
                itemp = config[addr];
                printf("CONFIG addr:%3bd data:% 6d [%04X] ",
                    addr, itemp, itemp);

                gets(sbuf, SBUFLEN);
                c = sbuf[0];
                if(c == ESC){  /* abort entry */
                    break;
                }
                else if(c == '\b'){
                   if(addr != 0)
                       addr--;
                   else
                       addr = CONFIG_SIZE-1;
                   printf("\n");
                }
                else if(c == 0){   /* '\n' */
                   addr++;
                   if(addr > CONFIG_SIZE-1)
                       addr = 0;
                }
                else{ 
                    /* allow entry in any format */
                    stat = sscanf(sbuf, "%i", &itemp);
                    if(stat == 1){
                        config[addr] = itemp;
                        update_flag = 1;
                    }
                }
            }
        }
        if(update_flag){
            cfg_save();
        }
    }
    else if(c == '2'){
        printf("\nOK to load entire CONFIG with defaults? (Y/N): ");
        c = getchar();
        if(c == 'Y' || c == 'y'){
            cfg_load_def();
        }
    }
    else if(c == '3'){
        printf("\nValues which differ from default...");
        c = 0;
        for(addr=0; addr<CONFIG_SIZE; addr++){
            if(config[addr] != cfg_def[addr]){
                printf("\nLoc:%2bd Value:% 5d [%04X]  Default:% 5d [%04X]",
                    addr, config[addr], config[addr], cfg_def[addr], cfg_def[addr]);
                c++;
            }
        }
        printf("\n %bd values differ.", c);
    }
    printf("\n");
}    


/*
|--------------------------------------------------------------------
|   CFG_SAVE()  -  save CONFIG[] to FLASH memory
|
|   This value will copy all values in the config[] array into
|   Flash memory.   The flash sector is first erased, and then
|   all values are copied.
|
|   Note: This routine requires approx 20msec to complete and
|   interrupts are disabled during operation.
|--------------------------------------------------------------------
*/
void cfg_save(void)
{
    BYTE i;     /* must be internal data (non-xdata) */

//    P2_4_BLIP = 1;
    SFRPAGE = 0;
    FLSCL = 0x81;   /* enable FLASH read/writes */
    PSCTL = 0x04;   /* SFLE=1 - enable scratchpad flash access */

    EA = 0;   /* hold off interrupts during this wildness */
    PSCTL = 0x07;   /* SFLE=1, PSEE=1, PSWE=1 - enable Erase */
    cfg_dat_wr[0] = 0x00;   /* dummy write to initiate sector erase */
    PSCTL = 0x05;   /* disable flash erase, allow write */
    
    /* copy all values from config[] into FLASH sector */
    for(i=0; i<CONFIG_SIZE; i++){
        // Caution! - here we can read normal xdata locations (i.e. config[])
        // but writes are directed to flash instead of xdata.  These
        // memories overlap in this mode.
        if(config[i] != 0xFFFF)   
            cfg_dat_wr[i] = config[i];
    }

    PSCTL = 0x00;    /* SFLE=0 - disable scratchpad access */
    FLSCL = 0x80;    /* disable access to FLASH */
    EA = 1;

//    P2_4_BLIP = 0;
    printf("\nconfig saved.");

}


/*
|--------------------------------------------------------------------
|  CFG_INIT()  -  initialize CONFIG[] array from FLASH
|
|  This routine will copy all values in a FLASH sector into
|  a working configuration array:  config[].
|
|--------------------------------------------------------------------
*/
void cfg_init(void)
{
    BYTE i;

    SFRPAGE = 0;   
    ea_flg = EA;
    EA = 0;         /* just to be safe... */
    FLSCL = 0x81;   /* enable FLASH read/writes */
    PSCTL = 0x04;   /* SFLE=1 - enable scratchpad flash access */

    /* copy all values from FLASH sector into XDATA array */
    for(i=0; i<CONFIG_SIZE; i++){
        config[i] = cfg_dat_rd[i];  
    }

    PSCTL = 0x00;    /* SFLE=0 - disable scratchpad access */
    FLSCL = 0x80;    /* disable access to FLASH */

    /* If CFG Version is different - force autoload of all defaults */
    if(config[CFG_VERS] != cfg_def[CFG_VERS]){
        cfg_load_def();
    }

    EA = ea_flg;       /* do this later! */
}

/*
|--------------------------------------------------------------------
|   CFG_LOAD_DEF()  -  load CONFIG defaults
|--------------------------------------------------------------------
*/
void cfg_load_def(void)
{
    BYTE addr;

    printf("\nLoading CONFIG defaults...");
    for(addr=0; addr<CONFIG_SIZE-1; addr++)  /* all except SERNO */
        config[addr] = cfg_def[addr];
    cfg_save();  /* copy to FLASH sector */
}

/* end cfg.c */
