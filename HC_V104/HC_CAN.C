/*  2/10/2004
|=========================================================================
|
|  HC_CAN.C  -  CAN routines for Cygnal 8051C041
|
|  This modules includes the necessary routines for CAN interface
|  using the Cygnal 8051C041 processor.   All of the special
|  CAN periperal tasks are handled here.  The most application specific
|  logic is handled outside this module.
|
|  Functions included in this module:
|     CAN_INIT()  -  initialize CAN controller
|     CAN_UPDATE()  -  process CAN task functions
|     CAN_TMR_TASK()  -  execute CAN tasks from timer IRQ
|     CAN_SHOW_STAT()   -   show CAN debug status data
|     CAN_SEND()  -   send CAN data message
|     CAN_SET_RX_OBJ() -  setup RX object
|
|  Local Functions:
|     CAN_INT_HDL()  -  CAN interrupt handler
|     CAN_SET_TX_OBJ()  -  setup msg object for TX
|     CAN_DECODE_ACT()  -   Decode Action Command message
|
|  General Notes of Interest:
|    1) Only 11-bit ID's are supported.  XTD not used.
|    2) Remote Frames are not supported.
|    3) All Transmit messages use message object #1.  Only one
|       TX message can be active at once.   TX_BUSY_FLAG indicates
|       state of transmit logic and caller should wait until
|       previous message is complete before sending next msg.
|    4) All other messages objects are available for RX objects
|    5) FIFO mode not currently supported.  Each RX object is
|       double buffered in that when message is received it is
|       copied to a private buffer which the application must
|       empty before a new message arrives.  If a new message
|       arrives before the buffer is read, then an overrun
|       condition will occur and the new data will overwrite the
|       old data with unpredicable results.
|    6) RX messages do not report the exact ID value received, rather
|       only the data.  It is assumed that for most applications
|       this information is not needed and not included for sake
|       of efficiency.  Likewise the number of data bytes received
|       is not reported, since in most applications all 8 bytes
|       are used.
|    7) The F041 utilizes the Bosch C_CAN periperal which supports
|       a total of 32 simulatenous message objects.  One of these
|       is dedicated here for all Transmit messages and the remaining
|       objects can be setup for RX messages with specific ID's.
|       Since most applications will not require all 32 objects, the
|       amount of code and memory storage can be optimzed somewhat
|       for only the required number of objects.   The define for
|       CAN_NUM_OBJ should be configured in the CAN.H file for the
|       maximum number of objects required.
|
|=========================================================================
*/

#include <stdio.h>       // printf...
#include "regf040.h"     // SFR declarations
#include "canregs.h"

#include "hc.h"        // project defines
#include "hc_cfg.h"      // CFG.C defines
#define  CAN_C           // Take ownership of CAN values
#include "hc_can.h"

/* ========================================================================= */
/*                                                                           */
/*                 Global Varibles                                           */
/*                                                                           */
/* ========================================================================= */


// *** local variables ***
static xdata BYTE tx_led_cnt, rx_led_cnt;
static xdata BYTE can_rx2_timer;
static xdata BYTE can_rx3_timer;

bit can_hc1_flag;   /* 1=time to send HC1 packet */
bit can_boff;

/* ========================================================================= */
/*                                                                           */
/*                 Functions                                                 */
/*                                                                           */
/* ========================================================================= */

/* local prototypes */
void can_decode_rx2(void);
void can_decode_tm1(void);
void can_decode_tm2(void);
void can_decode_rx3(void);
void can_send_hc1(void);
static void can_set_tx_obj(
    BYTE  obj       /* object #, 2..32 (normally only 1 is used for TX) */
    );

/*
|----------------------------------------------------------------------------
| CAN_INIT()  -  initialize CAN controller
|
| Initialization of CAN Controller and routines.   This routine must be called
| once during system initialization to setup the hardware and software items
| as required.
|
| Notes:
|   1)  This call should be made after hardware crossbar and I/O ports
|       have been configured.  Also serial ports for printf's must be
|       configured (unless printf's are removed below).
|
|--------------------------------------------------------------------------
*/
void can_init(void)
{
    BYTE i;

    printf("\nCAN init...");

    /* Assumes Crossbar and CAN TX pin have been previously setup */

    SFRPAGE = CAN0_PAGE;   // CAN register page (1)
    CAN0CN = 0x41;         // CCE=1, INIT=1

    // Init Bit Timing
    //
    //  baud | N  BRP tq (ns)| sync tseg1 tseg2 |sjw|15--Bit Timing Reg--0 |
    // ------+---+---+-------+-----+-----+------+---+-+---+-------+--------|------
    //  125K | 24  8  333.3  |  1    16     7   | 4 |0 110.1111.11 00.0111 | 6FC7h
    //  250K | 16  6  250    |  1    10     5   | 4 |0 100.1001.11 00.0101 | 49C5h
    //  400K | 15  4  166.6  |  1     9     5   | 4 |0 100.1000.11 00.0011 | 48C3h
    //  500K | 16  3  125    |  1    10     5   | 4 |0 100.1001.11 00.0010 | 49C2h
    // 1000K | 24  1  41.6   |  1    16     7   | 4 |0 110.1111.11 00.0000 | 6FC0h
    //

    CAN0ADR = BITREG;      // Bit Timing Register
    CAN0DAT = 0x6FC7;      // 125kbit

    CAN0ADR = BRPEXT;      // BRP Extension Register
    CAN0DATL = 0x00;       //

    // clear message valid bits in ALL objects
    CAN0ADR = IF1CMDMSK;   // start at Command Mask Register 1
    CAN0DAT = 0x00FF;      // update everything
    CAN0DAT = 0xFFFF;      // MASK1 = 0xFFFF (all bits checked)
    CAN0DAT = 0xFFFF;      // MASK2 = 0xFFFF
    CAN0DAT = 0x0000;      // ARB1 = 0x0000
    CAN0DAT = 0x0000;      // ARB2 = 0x0000, MSGVAL=0
    CAN0DAT = 0x0000;      // Control = 0x0000
    CAN0DAT = 0x0000;      // DATA_A1 = 0x0000
    CAN0DAT = 0x0000;      // DATA_A2 = 0x0000
    CAN0DAT = 0x0000;      // DATA_B1 = 0x0000
    CAN0DAT = 0x0000;      // DATA_B2 = 0x0000

    // for each object, write message values
    for(i=1; i<=32; i++){
        CAN0ADR = IF1CMDRQST;
        CAN0DATL = i;         /* object # */
    }

    // Configure Object #1 as dedicated sender
    can_set_tx_obj(1);

    // Clear all data values
    can_timer = 0;
#if CAN_NUM_OBJ >= 2
    can_rx2_flag = 0;
    can_rx2_cnt = 0;
    can_rx2_timer = 0;
#endif
#if CAN_NUM_OBJ >= 3
    can_rx3_flag = 0;
    can_rx3_cnt = 0;
    can_rx3_timer = 0;
#endif
#if CAN_NUM_OBJ >= 4
    can_rx4_flag = 0;
    can_rx4_cnt = 0;
#endif
#if CAN_NUM_OBJ >= 5
    can_rx5_flag = 0;
    can_rx5_cnt = 0;
#endif
#if CAN_NUM_OBJ >= 6
    can_rx6_flag = 0;
    can_rx6_cnt = 0;
#endif
#if CAN_NUM_OBJ >= 7
    can_rx7_flag = 0;
    can_rx7_cnt = 0;
#endif
#if CAN_NUM_OBJ >= 8
    can_rx8_flag = 0;
    can_rx8_cnt = 0;
#endif
#if CAN_NUM_OBJ >= 9
    can_rx9_flag = 0;
    can_rx9_cnt = 0;
#endif

    for (i = 0; i < 8; i++) {
        can_tx_data[i] = 0x00;
#if CAN_NUM_OBJ >= 2
        can_rx2_data[i] = 0x00;
#endif
#if CAN_NUM_OBJ >= 3
        can_rx3_data[i] = 0x00;
#endif
#if CAN_NUM_OBJ >= 4
        can_rx4_data[i] = 0x00;
#endif
#if CAN_NUM_OBJ >= 5
        can_rx5_data[i] = 0x00;
#endif
#if CAN_NUM_OBJ >= 6
        can_rx6_data[i] = 0x00;
#endif
#if CAN_NUM_OBJ >= 7
        can_rx7_data[i] = 0x00;
#endif
#if CAN_NUM_OBJ >= 8
        can_rx8_data[i] = 0x00;
#endif
#if CAN_NUM_OBJ >= 9
        can_rx9_data[i] = 0x00;
#endif

    }
    tx_led_cnt = 20;   /* ON for 200msec at startup */
    rx_led_cnt = 20;
    rx_pkt_cnt = 0;
    tx_pkt_cnt = 0;
    can_tx_busy = 0;
    can_boff = 0;

    can_hc1_flag = 0;

    can_timer = 0;
    can_overrun_cnt = 0;

    tvl_bypass = 0;
    tbl_estop = 0;
    sys_estop = 0;
    in_motion = 0;

    // clear INIT and CCE bits, set IE
#if 1
    CAN0CN = 0x02;
    EIE2 |= 0x20;  /* ECAN0=1, enable CAN interrupts */
#endif


    // Setup Obj RX Object
    can_set_rx_obj(2, config[CFG_CAN_RX_ID], config[CFG_CAN_RX_MASK]);
    can_set_rx_obj(3, config[CFG_CAN_RX3_ID], config[CFG_CAN_RX_MASK]);
    can_set_rx_obj(4, 0x205, 0x7FF);  /* TM5 */

    printf(" Ready");
}


/*
|--------------------------------------------------------------------------
|   CAN_UPDATE()  -  process CAN task functions
|
|   This routine is called periodically from the main loop
|   to process and update misc. CAN task functions.
|
|   Actions here are application specific and this routine will
|   need to be modified as needed for any specific application.
|--------------------------------------------------------------------------
*/
void can_update(void){

    /*
    | Process RX Obj 2 packets.
    */
    if(can_rx2_flag){
        /* decode packet from obj 2 */
        can_decode_tm1();
        can_rx2_cnt++;  /* count # of RX2 pkts */
        rx_pkt_cnt++;   /* count ALL RX pkts */
        can_rx2_flag = 0;
        can_rx2_timer = 0;
        if(!can_rx2_ok){
            can_rx2_ok = 1;  /* RX2 is active */
            printf("\nTM1 OK");
        }
    }
    else {  /* no RX2 data */
        if(can_rx2_timer > 200){  /* 2.0 second */
            if(can_rx2_ok){
                printf("\nTM1 timeout");
                tbl_estop = 0;
                sys_estop = 0;
                tvl_bypass = 0;
                in_motion &= ~0x07;
            }
            can_rx2_ok = 0;
        }
    }

    if(can_rx3_flag){
        /* decode packet from obj 3 */
        can_decode_tm2();
        can_rx3_cnt++;  /* count # of RX3 pkts */
        rx_pkt_cnt++;   /* count ALL RX pkts */
        can_rx3_flag = 0;
        can_rx3_timer = 0;
        if(!can_rx3_ok){
            can_rx3_ok = 1;  /* RX3 is active */
            printf("\nTM2 OK");
        }
    }
    else {  /* no RX3 data */
        if(can_rx3_timer > 200){  /* 2.0 second */
            if(can_rx3_ok){
                printf("\nTM2 timeout");
                in_motion &= ~0x18;
            }
            can_rx3_ok = 0;
        }
    }

    /*
    | Process TM5 packets using Obj 4
    */
    if(can_rx4_flag && !can_tx_busy){  /* don't decode until TX is free */
        /* decode packet from obj 4 */
        can_decode_act();
        can_rx4_cnt++;  /* count # of RX4 pkts */
        rx_pkt_cnt++;   /* count ALL RX pkts */
        can_rx4_flag = 0;
    }
    /* no timeout on events */


#if 0 // not currently used
    /*
    | Process RX Obj 3 packets.
    */
    if(can_rx3_flag){
        /* decode packet from obj 3 */
        can_decode_rx3();
        can_rx3_cnt++;  /* count # of RX3 pkts */
        rx_pkt_cnt++;   /* count ALL RX pkts */
        can_rx3_flag = 0;
        can_rx3_timer = 0;
        if(!can_rx3_ok){
            can_rx3_ok = 1;  /* RX3 is active */
            printf("\nRX3 OK");
        }
    }
    else {  /* no RX3 data */
        if(can_rx3_timer > 200){  /* 2.0 second */
            if(can_rx3_ok)
                printf("\nRX3 timeout");
            can_rx3_ok = 0;
        }
    }
#endif


    /* Time to send delayed ST1 packet?
     | TX flags are set in timer interrupt routine
     | when it is time to send another packet
     |
     | Since TX routines are not buffered, only attempt to
     | send when the TX logic is not already busy with another
     | message (can_tx_busy).  Only send one message at a time here.
     |
     */
    if(can_hc1_flag && !can_tx_busy){
        can_send_hc1();
        can_hc1_flag = 0;
    }

    if(can_tx_busy){
        if(can_tx_tmr > 5){  /* more than 10msec */
            if(!can_boff){
                if(config[CFG_DB_PRT] & 0x01)
                    printf("\nCAN TX Busy Timeout");
            }
            can_tx_busy = 0;
            can_tx_tmr = 0;
        }
    }

    if(can_timer >= 50){  /* every 500msec */
        can_timer = 0;
        /* Periodically check if CAN controller is in BUSOFF state
         | This occurs when there is nobody else on bus to talk to or
         | when a serious communication fault exists.  Our approach here
         | is to simply try again every 1/2 second.
         */
        SFRPAGE = CAN0_PAGE;   // CAN register page (1)
        can_stat = CAN0STA;
        if(can_stat & 0x80){  /* BOff? */
            // clear INIT and CCE bits, set IE
            CAN0CN = 0x02;
            if(!can_boff){
                printf("\nBOFF, SR:%02bX", can_stat);
                can_boff = 1;
            }
            can_tx_busy = 0;
        }
        else{
            if(can_boff){
                printf("\nBOFF Cleared, SR:%02bX", can_stat);
                can_boff = 0;
            }
        }
    }
}



/*
|--------------------------------------------------------------------------
| CAN_SET_RX_OBJ()  -  setup object for RX
|
| This routine will initialize a CAN message object for Receiving a
| particular ID message.   This routine should be called from the
| application program typically during initialization time to setup
| and configure message objects for receiving.
|
| Pass:
|     obj  - message object number (2..32)
|     id   - 11-bit ID value (0x000-0x7FF, 0xFFFF=disable)
|    mask  - 11-bit ID mask (1=must match, 0=ignore)
|            (each object has it's own ID mask)
|
| Notes:
|  1) Interface Register set #1 (IF1) are used here.
|  2) Only 11-bit ID's are used
|  3) RX objects do not currently support FIFO modes.
|--------------------------------------------------------------------------
*/
void can_set_rx_obj(
    BYTE  obj,       /* object #, 2..32 */
    WORD   id,       /* message ID,  0x000-0x7FF (0xFFFF = disable) */
    WORD mask        /* ID mask, 1=must match, 0=skip bit */
    )
{
    printf("\nCAN_SET_RX_OBJ: %bd, ID:%03X, Mask:%03X",
        obj, id, mask);

    if(obj < 2 || obj > CAN_NUM_OBJ)  /* must be legal object # */
        return;

    SFRPAGE = CAN0_PAGE;   // CAN register page (1)

    // CmdMask set to update: Wr+Mask+Arb+Control
    CAN0ADR = IF1CMDMSK;   // start at Command Mask Register 1
    CAN0DAT = 0x00F0;

    // setup MASK regs with selected MASK
    CAN0DAT = 0xFFFF;      // MASK1 = Msk15-0=1 (not used for 11-bit mode)
    CAN0DAT = (mask << 2) | 0xC003;  // MASK2= Msk28-18=mask, MXtd=1, MDir=1, Msk17-16=1

    if(id == 0xFFFF){  /* disable? */

        // setup Arbitration regs with commanded ID
        CAN0DAT = 0x0000;      // IF1ARB1: ID15-0 = 0x00
        CAN0DAT = 0x0000;      // IF1ARB2: ID28-18=0x00, MsgVal=0

        // Setup control regs
        CAN0DAT = 0x0000;      // IF1MSGC: IE = 0

        // Transfer message to selected OBJ
        CAN0ADR = IF1CMDRQST;
        CAN0DATL = obj;

        printf(" - Disabled ");
    }
    else {  /* normal */

        // setup Arbitration regs with commanded ID
        CAN0DAT = 0x0000;      // IF1ARB1: ID15-0 = 0x00
        CAN0DAT = (id << 2) | 0x8000;  // IF1ARB2: ID28-18=id, MsgVal=1, Dir=0 (RX)

        // Setup control regs
        CAN0DAT = 0x1480;      // IF1MSGC: UMask, RxIE, EoB, DLC=0 (don't care)

        // Transfer message to selected OBJ
        CAN0ADR = IF1CMDRQST;
        CAN0DATL = obj;

        printf(" - Enabled ");
    }
}

/*
|--------------------------------------------------------------------------
| CAN_SET_TX_OBJ()  -  setup object for TX
|
| This routine will initialize a CAN message object for Transmitting.
| Currently only this routine is only used internally here and is not
| a public routine.
|
| Notes:
|  1) Interface Register set #1 (IF1) are used here.
|  2) DLC setup for 8 bytes (always)
|--------------------------------------------------------------------------
*/
static void can_set_tx_obj(
    BYTE  obj       /* object #, 2..32 (normally only 1 is used for TX) */
    )
{
#if 0
    printf("\nCAN_SET_TX_OBJ: %bd", obj);
#endif

    SFRPAGE = CAN0_PAGE;   // CAN register page (1)

    // set CmdMask to update: Wr+Mask+Arb+Cntrl (skip data)
    CAN0ADR = IF1CMDMSK;   // Command Mask Register 1
    CAN0DATL = 0xF0;       // CMDMSK = update all values except data

    // setup MASK to all 1's (all bits must match)
    CAN0DAT = 0xFFFF;      // Mask1: Msk15-0 = 1 (match all)
    CAN0DAT = 0xFFFF;      // Mask2: Msk27-16 = 1, MXtd=1, MDir=1

    // setup Arbirtration Regs - ID don't matter here, so set to 0x000
    // ID will be updated later for each send
    CAN0DAT = 0x0000;      // ARB1: ID15-0 = 0 (not used)
    CAN0DAT = 0xA000;      // ARB2: ID28-16 = 0, MsgVal=1, Xtd=0, Dir=1 (TX)

    // setup MsgControl regs for TX
    CAN0DAT = 0x1888;      // MsgCtrl: UMask=1, TxIE=1, EoB=1, DLC=8

    // skip data for now, will be updated each send...

    // Transfer to selected Message Object
    CAN0ADR = IF1CMDRQST;
    CAN0DATL = obj;

}

/*
|--------------------------------------------------------------------------
| CAN_SEND()  -   send CAN data message
|
| Called to send message through message object #1.
|
| Pass:   id            = 11-bit right justified ID (0x000-0x7FF)
|         can_tx_data[] = 8 data bytes to send
|
| Notes:
|   1)  Interface Registers set #1 (IF1) are used here for TX
|   2)  8 bytes are always sent (DLC=8 setup in can_set_tx_obj())
|   3)  These routines are not buffered.  Therefore only one TX
|       message can be active at one time.   Once a message is sent
|       using this routine, the TX logic is "busy" until the
|       CAN periperal responds that the message TX is successful.  At
|       that time the CAN_TX_BUSY flag will be cleared and we can
|       then accept a new message for sending via this routine.
|
|       *********************************************************
|       *** Always check that CAN_TX_BUSY is clear before     ***
|       *** calling this routine.                             ***
|       *********************************************************
|--------------------------------------------------------------------------
*/
void can_send(WORD id)
{

    if(can_tx_busy)
        printf("\nCAN TX Overrun!");
    can_tx_busy = 1;       // Will be cleared when TX complete in IRQ handler...
    can_tx_tmr = 0;

    SFRPAGE = CAN0_PAGE;   // CAN register page (1)

    // CmdMask set to update: Wr+Arb+NewDat+DataA+DataB
    CAN0ADR = IF1CMDMSK;   // start at Command Mask Register 1
    CAN0DAT = 0x00A7;

    // setup Arbitration regs with commanded ID
    CAN0ADR = IF1ARB1;     // Arbitration Register 1
    CAN0DAT = 0x0000;      // IF1ARB1: ID15-0=0 (not used for 11-bit ID's)
    CAN0DAT = (id << 2) | 0xA000;  // IF1ARB2: ID28-18=id, MsgVal=1, Dir=1

    CAN0ADR = IF1DATA1;    // IF1 Data Regs
    CAN0DATH = can_tx_data[1];   // note: write HIGH byte first
    CAN0DATL = can_tx_data[0];   //  write to LOW byte inc's addr
    CAN0DATH = can_tx_data[3];
    CAN0DATL = can_tx_data[2];
    CAN0DATH = can_tx_data[5];
    CAN0DATL = can_tx_data[4];
    CAN0DATH = can_tx_data[7];
    CAN0DATL = can_tx_data[6];

    // Transfer message
    CAN0ADR = IF1CMDRQST;
    CAN0DATL = 1;   // sent via OBJ #1

}



/*
|----------------------------------------------------------------------------
|   CAN_SHOW_STAT()   -   show CAN debug status data
|
|   This routine can be called by the applications debug routines
|   to dump the status of the CAN periperal on the debug port.   Each
|   message object configured will also be shown.
|--------------------------------------------------------------------------
*/
void can_show_stat(void)
{
    BYTE i, j;
    WORD arb;
    WORD mask;
    WORD ctrl;


    printf("\n** CAN Status ** ");
    printf("\nCANSTA:%02bX CANCN:%02bX rx_cnt:%3u tx_cnt:%3u ovrrun:%bd tx_busy:%bd",
        can_stat, CAN0CN, rx_pkt_cnt, tx_pkt_cnt, can_overrun_cnt, (BYTE)can_tx_busy);

    /* show any configured message object */
    for(i=1; i<=CAN_NUM_OBJ; i++){

        SFRPAGE = CAN0_PAGE;   // CAN register page (1)

        // read back message object
        CAN0ADR = IF1CMDMSK;
        CAN0DAT = 0x0073;  // Rd+Mask+Arb+Ctrl+DataA+DataB
        CAN0ADR = IF1CMDRQST;
        CAN0DATL = i;

        CAN0ADR = IF1ARB2;
        arb = CAN0DAT;
        if(arb & 0x8000){  /* MsgVal? */

            SFRPAGE = CAN0_PAGE;   // CAN register page (1) (printf hacks this below)
            CAN0ADR = IF1MSK2;
            mask = CAN0DAT;

            CAN0ADR = IF1MSGC;
            ctrl = CAN0DAT;  // msg ctrl
            can_tx_data[1] = CAN0DATH;
            can_tx_data[0] = CAN0DATL;
            can_tx_data[3] = CAN0DATH;
            can_tx_data[2] = CAN0DATL;
            can_tx_data[5] = CAN0DATH;
            can_tx_data[4] = CAN0DATL;
            can_tx_data[7] = CAN0DATH;
            can_tx_data[6] = CAN0DATL;

            // Print values (note SFRPAGE is reset by printf)
            printf("\nmsg:%2bd id:%03X", i, (arb >> 2) & 0x7FF);
            if(arb & 0x2000)
               printf(" TX");
            else
               printf(" RX");
            printf(" Msk:%03X", (mask >> 2) & 0x7FF);
            printf(" Mctrl:%04X", ctrl);
            for(j=0; j<8; j++){  /* 8 data bytes */
                printf(" %02bX", can_tx_data[j]);
            }
        }
        else{
            printf("\nMsg:%2bd arb:%04X", i, arb);
        }
    }
    printf("\n");

}


/*
|--------------------------------------------------------------------------
| CAN_INT_HDL()  -  CAN interrupt handler
|
| CAN interrupt service routine.
|
| This routine is executed whenever the CAN periperal completes a TX
| or RX, or an error is detected.
|
| For RX events, the data is copied into a buffer assigned to each
| object and a ready flag is set.  The application program must poll these
| flags and process the data as required.
|
| For TX events, the TX_BUSY_FLAG is cleared, making way for the next
| message to be sent.
|
| For status errors, - these are not handled yet.
|
| Notes:
|   1)  Interface Registers #2 (IF2) are used here to avoid conflicts with
|       main application thread with uses IF1 registers.
|
|-------------------------------------------------------------------------
*/
void can_int_hdl(void) interrupt 19
{
    BYTE intid;
    BYTE statint;

//    TP30_BLIP = 1;

    SFRPAGE = CAN0_PAGE;   // CAN register page (1)

    while(1){  /* process all available interrupt sources.. */

        // Read Interrupt Register and decide what source of IRQ is
        CAN0ADR = INTREG;      // Interrupt Register
        statint = CAN0DATH;
        intid = CAN0DATL;
        if(statint){
            /* handle status Interrupt... */
            /* nothing to do right now except read status */
            can_stat = CAN0STA;
        }
        else if(intid){  /* process Message Object Interrupt */

            // for all message objects (both RX & TX), transfer
            // message object to IF2, and ClrPndInt.
            CAN0ADR = IF2CMDMSK;
            CAN0DAT = 0x000F;  // Rd+ClrIntPnd+ClrNewDat+DataA+DataB

            CAN0ADR = IF2CMDRQST;
            CAN0DATL = intid;


            switch(intid){
                case 1:   /* TX object */
                    tx_led_cnt = 1;             /* LED turns on for about 1*10msec */
                    tx_pkt_cnt++;               /* count # of successful TX's for debug */
                    can_tx_busy = 0;            /* TX complete - OK for next */
                    break;

#if CAN_NUM_OBJ >= 2
                case 2:   /* RX object */
                    CAN0ADR = IF2DATA1;
                    can_rx2_data[1] = CAN0DATH;
                    can_rx2_data[0] = CAN0DATL;
                    can_rx2_data[3] = CAN0DATH;
                    can_rx2_data[2] = CAN0DATL;
                    can_rx2_data[5] = CAN0DATH;
                    can_rx2_data[4] = CAN0DATL;
                    can_rx2_data[7] = CAN0DATH;
                    can_rx2_data[6] = CAN0DATL;
                    if(can_rx2_flag)  // already set indicates an overrun
                        can_overrun_cnt++;
                    can_rx2_flag = 1;         /* set New_Msg */
                    rx_led_cnt = 1;             /* LED turns on for about 1*10msec */
                    break;
#endif

#if CAN_NUM_OBJ >= 3
                case 3:   /* RX object */
                    CAN0ADR = IF2DATA1;
                    can_rx3_data[1] = CAN0DATH;
                    can_rx3_data[0] = CAN0DATL;
                    can_rx3_data[3] = CAN0DATH;
                    can_rx3_data[2] = CAN0DATL;
                    can_rx3_data[5] = CAN0DATH;
                    can_rx3_data[4] = CAN0DATL;
                    can_rx3_data[7] = CAN0DATH;
                    can_rx3_data[6] = CAN0DATL;
                    if(can_rx3_flag)  // already set indicates an overrun
                        can_overrun_cnt++;
                    can_rx3_flag = 1;         /* set New_Msg */
                    rx_led_cnt = 1;             /* LED turns on for about 1*10msec */
                    break;
#endif

#if CAN_NUM_OBJ >= 4
                case 4:   /* RX object */
                    CAN0ADR = IF2DATA1;
                    can_rx4_data[1] = CAN0DATH;
                    can_rx4_data[0] = CAN0DATL;
                    can_rx4_data[3] = CAN0DATH;
                    can_rx4_data[2] = CAN0DATL;
                    can_rx4_data[5] = CAN0DATH;
                    can_rx4_data[4] = CAN0DATL;
                    can_rx4_data[7] = CAN0DATH;
                    can_rx4_data[6] = CAN0DATL;
                    if(can_rx4_flag)  // already set indicates an overrun
                        can_overrun_cnt++;
                    can_rx4_flag = 1;         /* set New_Msg */
                    rx_led_cnt = 1;             /* LED turns on for about 1*10msec */
                    break;
#endif

#if CAN_NUM_OBJ >= 5
                case 5:   /* RX object */
                    CAN0ADR = IF2DATA1;
                    can_rx5_data[1] = CAN0DATH;
                    can_rx5_data[0] = CAN0DATL;
                    can_rx5_data[3] = CAN0DATH;
                    can_rx5_data[2] = CAN0DATL;
                    can_rx5_data[5] = CAN0DATH;
                    can_rx5_data[4] = CAN0DATL;
                    can_rx5_data[7] = CAN0DATH;
                    can_rx5_data[6] = CAN0DATL;
                    if(can_rx5_flag)  // already set indicates an overrun
                        can_overrun_cnt++;
                    can_rx5_flag = 1;         /* set New_Msg */
                    rx_led_cnt = 1;             /* LED turns on for about 1*10msec */
                    break;
#endif

#if CAN_NUM_OBJ >= 6
                case 6:   /* RX object */
                    CAN0ADR = IF2DATA1;
                    can_rx6_data[1] = CAN0DATH;
                    can_rx6_data[0] = CAN0DATL;
                    can_rx6_data[3] = CAN0DATH;
                    can_rx6_data[2] = CAN0DATL;
                    can_rx6_data[5] = CAN0DATH;
                    can_rx6_data[4] = CAN0DATL;
                    can_rx6_data[7] = CAN0DATH;
                    can_rx6_data[6] = CAN0DATL;
                    if(can_rx6_flag)  // already set indicates an overrun
                        can_overrun_cnt++;
                    can_rx6_flag = 1;         /* set New_Msg */
                    rx_led_cnt = 1;             /* LED turns on for about 1*10msec */
                    break;
#endif

#if CAN_NUM_OBJ >= 7
                case 7:   /* RX object */
                    CAN0ADR = IF2DATA1;
                    can_rx7_data[1] = CAN0DATH;
                    can_rx7_data[0] = CAN0DATL;
                    can_rx7_data[3] = CAN0DATH;
                    can_rx7_data[2] = CAN0DATL;
                    can_rx7_data[5] = CAN0DATH;
                    can_rx7_data[4] = CAN0DATL;
                    can_rx7_data[7] = CAN0DATH;
                    can_rx7_data[6] = CAN0DATL;
                    if(can_rx7_flag)  // already set indicates an overrun
                        can_overrun_cnt++;
                    can_rx7_flag = 1;         /* set New_Msg */
                    rx_led_cnt = 1;             /* LED turns on for about 1*10msec */
                    break;
#endif

#if CAN_NUM_OBJ >= 8
                case 8:   /* RX object */
                    CAN0ADR = IF2DATA1;
                    can_rx8_data[1] = CAN0DATH;
                    can_rx8_data[0] = CAN0DATL;
                    can_rx8_data[3] = CAN0DATH;
                    can_rx8_data[2] = CAN0DATL;
                    can_rx8_data[5] = CAN0DATH;
                    can_rx8_data[4] = CAN0DATL;
                    can_rx8_data[7] = CAN0DATH;
                    can_rx8_data[6] = CAN0DATL;
                    if(can_rx8_flag)  // already set indicates an overrun
                        can_overrun_cnt++;
                    can_rx8_flag = 1;         /* set New_Msg */
                    rx_led_cnt = 1;             /* LED turns on for about 1*10msec */
                    break;
#endif

#if CAN_NUM_OBJ >= 9
                case 9:   /* RX object */
                    CAN0ADR = IF2DATA1;
                    can_rx9_data[1] = CAN0DATH;
                    can_rx9_data[0] = CAN0DATL;
                    can_rx9_data[3] = CAN0DATH;
                    can_rx9_data[2] = CAN0DATL;
                    can_rx9_data[5] = CAN0DATH;
                    can_rx9_data[4] = CAN0DATL;
                    can_rx9_data[7] = CAN0DATH;
                    can_rx9_data[6] = CAN0DATL;
                    if(can_rx9_flag)  // already set indicates an overrun
                        can_overrun_cnt++;
                    can_rx9_flag = 1;         /* set New_Msg */
                    rx_led_cnt = 1;             /* LED turns on for about 1*10msec */
                    break;
#endif

            }
        }
        else{  /* no more interrupts to service */
            break;
        }
    }

//    TP30_BLIP = 0;
}


/*
|--------------------------------------------------------------------------
|   CAN_TMR_TASK()  -  execute CAN tasks from timer IRQ
|
|   This routine is called each pass thru the 10msec timer IRQ to
|   process CAN tasks.
|
|   *** Caution ***
|   This routine executes under the timer interrupt thread, therefore
|   caution must be used.
|--------------------------------------------------------------------------
*/
void can_tmr_task(void){

    static BYTE time_scaler;

    can_timer++;
    can_rx2_timer++;
    can_rx3_timer++;

    /* increment TX busy timer */
    if(can_tx_busy)
        can_tx_tmr++;

    /* Decide when to send periodic packets  */
    time_scaler++;
    if(time_scaler >= (BYTE)config[CFG_CAN_TX_RATE]){  /* every 50msec */
        can_hc1_flag = 1;   /* time to send HC1 packet */
        time_scaler = 0;  /* restart sequence */
    }

#if 0
    else if(time_scaler >= (BYTE)config[EE_CAN_TX_SN2]){
        can_sn2_flag = 1;   /* time to send SN2 packet */
        time_scaler = 0;  /* restart sequence */
    }
#endif

    /* pulse CAN TX and RX leds
     | CAN routines will set these counters to a non-zero value
     | whenever the LEDs should blink.  The count represents
     | the number of 10msec interrupt periods to pulse the
     | LED ON.
     */
    if (tx_led_cnt){
        tx_led_cnt--;
        TX_LED_N = 0;  /* turn ON TX led */
    }
    else{
        TX_LED_N = 1;  /* OFF */
    }
    if (rx_led_cnt){
        rx_led_cnt--;
        RX_LED_N = 0;  /* turn ON RX led */
    }
    else{
        RX_LED_N = 1;  /* OFF */
    }
}


/*
|-------------------------------------------------------
|  CAN_DECODE_RX2()  -
|
|  Sample RX2 handler.... This routine should be
|  replaced with one that processes the RX data
|  in a manner useful to the application.
|-------------------------------------------------------
*/
#if 0  /* not currently used */
void can_decode_rx2(void)
{
    if(config[CFG_DB_PRT] & 0x01){
        printf("\nRX2: %02bX %02bX %02bX %02bX %02bX %02bX %02bX %02bX  cnt:%bu ",
            can_rx2_data[0], can_rx2_data[1], can_rx2_data[2], can_rx2_data[3],
            can_rx2_data[4], can_rx2_data[5], can_rx2_data[6], can_rx2_data[7],
            can_rx2_cnt);
    }
}
#endif

/*
|-------------------------------------------------------
|  CAN_DECODE_RX3()  -
|
|  Sample RX3 handler.... This routine should be
|  replaced with one that processes the RX data
|  in a manner useful to the application.
|-------------------------------------------------------
*/
#if 0  // not currently used
void can_decode_rx3(void)
{
    printf("\nRX3: %02bX %02bX %02bX %02bX %02bX %02bX %02bX %02bX ",
        can_rx3_data[0], can_rx3_data[1], can_rx3_data[2], can_rx3_data[3],
        can_rx3_data[4], can_rx3_data[5], can_rx3_data[6], can_rx3_data[7]);
}
#endif



/*
|--------------------------------------------------------------------------
|  CAN_DECODE_TM1()
|
|  Format:
|
|  Byte 0:   X position LSB  (Head/Foot), 0.1 mm
|  Byte 1:   X position MSB
|            bits: 1.6..0.0 = 15-bit 2's comp X position (x0.1mm)
|                             range: -1638.4mm to +1638.3mm
|            bit 1.7:  XIM - X axis In Motion
|                      0 = X not moving, 1=X motor moving
|
|  Byte 2:   Y position LSB  (left/right), 0.1 mm
|  Byte 3:   Y position MSB
|            bits: 3.6..2.0 = 12-bit 2's comp Y position (x0.1mm)
|                             range: -204.8mm to +204.7mm
|            bit 3.4:  spare (reserved
|            bit 3.5:  SES - System E-Stop
|                      0 = normal, 1=System Estop Asserted (no remote motions)
|            bit 3.6:  DRM - Display Relative Mode
|                      0 = absolute mode, 1=relative mode
|            bit 3.7:  YIM - Y axis In Motion
|                      0 = Y not moving, 1=Y motor moving
|
|  Byte 4:   Z position LSB  (Up/Down), 0.1 mm
|  Byte 5:   Z position MSB
|            bits: 5.6..4.0 = 15-bit 2's comp Z position (x0.1mm)
|                             range: -1638.4mm to +1638.3mm
|            bit 5.7:  ZIM - Z axis In Motion
|                      0 = Z not moving, 1=Z motor moving
|
|  Byte 6:   Travel Limits
|            bit 6.0:  XLL, X Low Limit
|                      0=not at low limit, 1=Low Limit Reached
|            bit 6.1:  XHL, X High Limit
|                      0=not at high limit, 1=High Limit Reached
|            bit 6.2:  YLL, Y Low Limit
|                      0=not at low limit, 1=Low Limit Reached
|            bit 6.3:  YHL, Y High Limit
|                      0=not at high limit, 1=High Limit Reached
|            bit 6.4:  ZLL, Z Low Limit
|                      0=not at low limit, 1=Low Limit Reached
|            bit 6.5:  ZHL, Z High Limit
|                      0=not at high limit, 1=High Limit Reached
|            bit 6.6:  ES, Emergency Stop
|                      0=normal, 1=Estop relay is open (no motions)
|            bit 6.7:  TLB, Travel Limit Bypass
|                      0=normal, 1=Travel Limits are Bypassed
|
|  Byte 7:   Error Code
|            bits 7.7..7.0 = 8-bit unsigned error code value:
|                      0 = no error
|                     else error # (TBD)
|
|--------------------------------------------------------------------------
*/
void can_decode_tm1(void)
{
    /* currently we only use ESTOP bit....*/
    if(can_rx2_data[3] & 0x20)
        sys_estop = 1;
    else
        sys_estop = 0;

    if(can_rx2_data[6] & 0x40)
        tbl_estop = 1;
    else
        tbl_estop = 0;

    if(can_rx2_data[6] & 0x80)
        tvl_bypass = 1;
    else
        tvl_bypass = 0;

    if(can_rx2_data[1] & 0x80)  /* X in motion */
        in_motion |= 0x01;
    else
        in_motion &= ~0x01;

    if(can_rx2_data[3] & 0x80)  /* Y in motion */
        in_motion |= 0x02;
    else
        in_motion &= ~0x02;

    if(can_rx2_data[5] & 0x80)  /* Z in motion */
        in_motion |= 0x04;
    else
        in_motion &= ~0x04;
}

/*
|--------------------------------------------------------------------------
|  CAN_DECODE_TM2()
|
|  Format:
|
|  Byte 0:   P position (Pitch)
|            bits: 0.7..0.0 = 8-bit 2's comp Tilt position (x0.1deg)
|                             range: -12.8deg to +12.7deg
|
|  Byte 1:   R position (Roll)
|            bits: 1.7..1.0 = 8-bit 2's comp Roll position (x0.1deg)
|                             range: -12.8deg to +12.7deg
|
|  Byte 2:   PR Limits
|            bit 2.0 [0x01] = PIM, P axis In Motion
|                      0 = P not moving, 1=P motor moving
|            bit 2.1 [0x02] = PLL, P Low Limit
|                      0=not at low limit, 1=Low Limit Reached
|            bit 2.2 [0x04] = PHL, P High Limit
|                      0=not at high limit, 1=High Limit Reached
|            bit 2.3 [0x08] = RIM, R axis In Motion
|                      0 = R not moving, 1=R motor moving
|            bit 2.4 [0x10] = RLL, R Low Limit
|                      0=not at low limit, 1=Low Limit Reached
|            bit 2.5 [0x20] = RHL, R High Limit
|                      0=not at high limit, 1=High Limit Reached
|            bit 2.6 [0x40] = CRX, CAN RX
|                      0=no HC1/AC1 detected, 1=HC1 or AC1 detected
|            bit 2.7 [0x80] = DRM - Display Relative Mode
|                      0 = absolute mode, 1=relative mode
|
|  Byte 3:   Misc.
|            bit 3.0 = Beep
|                      0 = normal, 1=Generate Beep (0->1)
|            bit 3.1 = CZ, Collizion Zone
|                      0 = normal, 1=motions restricted by collision zone
|            bit 3.2 = Reserved
|            bit 3.3 = Reserved
|            bits 3.7-3.4 = RSW, Rotary Switch
|                      0000 = position 0
|                       ..       ..
|                      1001 = position 9
|
|  Byte 4:   Status
|            bit 4.0 = BSA, CAN Bus A connection present
|                      0=no CAN A connection, 1=CAN A is connected
|            bit 4.1 = BSB, CAN Bus B connection present
|                      0=no CAN B connection, 1=CAN B is connected
|            bit 4.2 = WIM, W-axis (Yaw) in Motion
|                      0=W not moving, 1=W moving
|            bit 4.3:  WLL, W Low Limit
|                      0=not at low limit, 1=Low Limit Reached
|            bit 4.4:  WHL, W High Limit
|                      0=not at high limit, 1=High Limit Reached
|            bit 4.5 = HME, Handcontrol Motion Enable
|                      0=not enabled, 1=enabled for motion
|            bit 4.6 = RME, Remote Motion Enable
|                      0=not enabled, 1=enabled for motion
|            bit 4.7 = REA, Remote Enable Active
|                      0=not enabled by REMOTE
|                      1=Motion circuits enabled for motions by REMOTE
|                      (reports final motion enable status)
|
|  Byte 5:   W position (Yaw) - [not used]
|            bits: 0.7..0.0 = 8-bit 2's comp Tilt position (x0.1deg)
|                             range: -12.8deg to +12.7deg
|  Byte 6:   CAN Protocol Version
|            bit 6.0 = Vers.0
|            bit 6.1 = Vers.1
|            bit 6.2 = Vers.2
|            bit 6.3 = Vers.3
|            bits 6.3-6.0 form a 4-bit value which identifies which
|            can protocol version is in force.   These bits can be
|            used to provide backwords compatiblity for older units.
|               0 = original V1.1 - Proto systems
|               1 = new V2.2 systems
|               2..15 = reserved.
|
|            bit 6.4 = Reserved
|            bit 6.5 = Reserved
|            bit 6.6 = Reserved
|            bit 6.7 = Reserved
|
|  Byte 7:   Reserved
|
|
|--------------------------------------------------------------------------
*/
void can_decode_tm2(void)
{
    if(can_rx3_data[2] & 0x01)  /* P in motion */
        in_motion |= 0x08;
    else
        in_motion &= ~0x08;

    if(can_rx3_data[2] & 0x08)  /* R in motion */
        in_motion |= 0x10;
    else
        in_motion &= ~0x10;
}




/*
|--------------------------------------------------------------------------
|  CAN_SEND_HC1()  -  build and send HC1 CAN data packet
|
|  This routine formats data into the required HC1 CAN packet format,
|  and then sends it.
|
|
|   Format:
|   data 0:   XYZ Jog
|               bit 0:  XJD - X jog direction
|                             0 = jog up, 1=jog down
|               bit 1:  XJM - X jog move
|                             0 = stop, 1=jog X
|               bit 2:  YJD - Y jog direction
|                             0 = jog up, 1=jog down
|               bit 3:  YJM - Y jog move
|                             0 = stop, 1=jog Y
|               bit 4:  ZJD - Z jog direction
|                             0 = jog up, 1=jog down
|               bit 5:  ZJM - Z jog move
|                             0 = stop, 1=jog Z
|               bit 6:  ESS - Emergency Stop Switch
|                             0 = OK, 1=stop all motions
|               bit 7:  MEN - Motion Enable
|                             0 = ME released, 1=pressed
|
|  data 1:  TR Jog
|               bit 0:  TJD - T jog direction
|                             0 = jog up, 1=jog down
|               bit 1:  TJM - T jog move
|                             0 = stop, 1=jog T
|               bit 2:  RJD - R jog direction
|                             0 = jog up, 1=jog down
|               bit 3:  RJM - R jog move
|                             0 = stop, 1=jog R
|               bits 7..4: GoTo command
|                          7654
|                          0000 =  0 = stop
|                          0001 =  1 = GoTo Predefined Position #1 (home)
|                          0010 =  2 = GoTo Predefined Position #2 (head)
|                          0011 =  3 = GoTo Predefined Position #3
|                          0100 =  4 = GoTo Predefined Position #4
|                          0101 =  5 = GoTo Predefined Position #1 (home)
|                          0101 =  6 = reserved
|                          0111 =  7 = reserved
|                          1000 =  8 = GoTo Operator Defined ABSOLUTE position
|                          1001 =  9 = GoTo Operator Defined RELATIVE position
|                          1010 = 10 = GoTo User Stored Position #1
|                          1011 = 11 = GoTo User Stored Position #2
|                          1100 = 12 = GoTo User Stored Position #3
|                          1101 = 13 = GoTo User Stored Position #4
|                          1110 = 14 = reserved
|                          1111 = 15 = reserved
|
|  data 2:  Axes Enables
|               bit 0:  XEN - X axis GoTo enable
|                             0 = do not move X during GoTo move
|                             1 = move X during GoTo move
|               bit 1:  YEN - Y axis GoTo enable
|                             0 = do not move Y during GoTo move
|                             1 = move Y during GoTo move
|               bit 2:  ZEN - Z axis GoTo enable
|                             0 = do not move Z during GoTo move
|                             1 = move Z during GoTo move
|               bit 3:  TEN - T axis GoTo enable
|                             0 = do not move T during GoTo move
|                             1 = move T during GoTo move
|               bit 4:  REN - R axis GoTo enable
|                             0 = do not move R during GoTo move
|                             1 = move R during GoTo move
|               bit 5:  0 - reserved
|               bit 6:  0 - reserved
|               bit 7:  0 - reserved
|
|  data 3:  Board Temperature
|               bit 7..0:  unsigned 8-bit integer representing the
|                          handheld board temperature (Deg C).
|
|  data 4:  Jog Speed
|               bit 0:  XJS - X Jog Speed
|                             0 = Jog Slow, 1 = Jog Fast
|               bit 1:  YJS - Y Jog Speed
|                             0 = Jog Slow, 1 = Jog Fast
|               bit 2:  ZJS - Z Jog Speed
|                             0 = Jog Slow, 1 = Jog Fast
|               bit 3:  PJS - P Jog Speed
|                             0 = Jog Slow, 1 = Jog Fast
|               bit 4:  RJS - R Jog Speed
|                             0 = Jog Slow, 1 = Jog Fast
|               bit 5:  WJS - W Jog Speed
|                             0 = Jog Slow, 1 = Jog Fast
|               bit 6:  0 - reserved
|               bit 7:  0 - reserved
|
|  data 5:  Reserved - 00
|  data 6:  Reserved - 00
|  data 7:  Reserved - 00
|
|--------------------------------------------------------------------------
*/
void can_send_hc1(void)
{

    /* start with all OFF */
    can_tx_data[0] = 0;  /* no XYZ jog */
    can_tx_data[1] = 0;  /* no TR jog, no GoTo */
    can_tx_data[2] = 0;  /* no enables */
    can_tx_data[3] = 0;
    can_tx_data[4] = 0;  /* slow jog */
    can_tx_data[5] = 0;
    can_tx_data[6] = 0;
    can_tx_data[7] = 0;


    if(!tbl_estop && can_rx2_ok){  /* no motions if ESTOP or no COMM */
        /* give priority to JOG keys */
        if( (sw_0 != 0)
          || (sw_1 & 0x3F)  /* only jog buttons */
          || (sw_2 != 0)
          || (sw_3 != 0)){

            /* X jog */
            if(sw_1 & (SW1_XP_SLOW_KEY+SW1_XP_FAST_KEY)){
                can_tx_data[0] |= 0x02;  /* X plus */
                if((sw_1 & SW1_XP_FAST_KEY) && (sw_1 & SW1_XP_SLOW_KEY))   //if(sw_1 & SW1_XP_FAST_KEY)
                    can_tx_data[4] |= 0x01;  /* X fast */
            }
            else if(sw_1 & (SW1_XM_SLOW_KEY+SW1_XM_FAST_KEY)){
                can_tx_data[0] |= 0x03;  /* X down */
                if((sw_1 & SW1_XM_FAST_KEY) && (sw_1 & SW1_XM_SLOW_KEY))   //if(sw_1 & SW1_XM_FAST_KEY)
                    can_tx_data[4] |= 0x01;  /* X fast */
            }

            /* Y jog */
            if(sw_2 & (SW2_YP_SLOW_KEY+SW2_YP_FAST_KEY)){
                can_tx_data[0] |= 0x08;  /* Y plus */
                if((sw_2 & SW2_YP_FAST_KEY) && (sw_2 & SW2_YP_SLOW_KEY))   //if(sw_2 & SW2_YP_FAST_KEY)
                    can_tx_data[4] |= 0x02;  /* Y fast */
            }
            else if(sw_1 & (SW1_YM_SLOW_KEY+SW1_YM_FAST_KEY)){
                can_tx_data[0] |= 0x0C;  /* Y down */
                if((sw_1 & SW1_YM_FAST_KEY) && (sw_1 & SW1_YM_SLOW_KEY))   //if(sw_1 & SW1_YM_FAST_KEY)
                    can_tx_data[4] |= 0x02;  /* Y fast */
            }

            /* Z jog */
            if(sw_2 & (SW2_ZP_SLOW_KEY+SW2_ZP_FAST_KEY)){
                can_tx_data[0] |= 0x20;  /* Z plus */
                if((sw_2 & SW2_ZP_FAST_KEY) && (sw_2 & SW2_ZP_SLOW_KEY))   //if(sw_2 & SW2_ZP_FAST_KEY)
                    can_tx_data[4] |= 0x04;  /* Z fast */
            }
            else if(sw_3 & (SW3_ZM_SLOW_KEY+SW3_ZM_FAST_KEY)){
                can_tx_data[0] |= 0x30;  /* Z down */
                if((sw_3 & SW3_ZM_FAST_KEY) && (sw_3 & SW3_ZM_SLOW_KEY))   //if(sw_3 & SW3_ZM_FAST_KEY)
                    can_tx_data[4] |= 0x04;  /* Z fast */
            }


            /* Pitch jog */
            if(sw_3 & (SW3_HDUP_SLOW_KEY+SW3_HDUP_FAST_KEY)){
                can_tx_data[1] |= 0x02;  /* Head Up (pitch +) */
                if((sw_3 & SW3_HDUP_FAST_KEY) && (sw_3 & SW3_HDUP_SLOW_KEY))  //if(sw_3 & SW3_HDUP_FAST_KEY)
                    can_tx_data[4] |= 0x08;  /* pitch fast */
            }
            else if(sw_3 & (SW3_HDDN_SLOW_KEY+SW3_HDDN_FAST_KEY)){
                can_tx_data[1] |= 0x03;  /* Head Down (pitch -) */
                if((sw_3 & SW3_HDDN_FAST_KEY) && (sw_3 & SW3_HDDN_SLOW_KEY))  //if(sw_3 & SW3_HDDN_FAST_KEY)
                    can_tx_data[4] |= 0x08;  /* pitch fast */
            }

            /* Roll jog */
            if(sw_0 & (SW0_RR_SLOW_KEY+SW0_RR_FAST_KEY)){
                can_tx_data[1] |= 0x08;  /* Roll Right (+) */
                if((sw_0 & SW0_RR_FAST_KEY) && (sw_0 & SW0_RR_SLOW_KEY))  //if(sw_0 & SW0_RR_FAST_KEY)
                    can_tx_data[4] |= 0x10;  /* Roll fast */
            }
            else if(sw_3 & (SW3_RL_SLOW_KEY+SW3_RL_FAST_KEY)){
                can_tx_data[1] |= 0x0C;  /* R Left (-) */
                if((sw_3 & SW3_RL_FAST_KEY) && (sw_3 & SW3_RL_SLOW_KEY))  //if(sw_3 & SW3_RL_FAST_KEY)
                    can_tx_data[4] |= 0x10;  /* Roll fast */
            }


            /* Special case for JOG + HOME keys */
            /* Allow HOME cmd to allow TM to override travel limits */
            if(sw_1 & SW1_HOME_KEY){
                can_tx_data[1] |= 0x10;  /* goto Pos #1 */
            }

            //  can_tx_data[0] |= 0x80;  /* MEN */

        }
        else if(sw_1 & SW1_HOME_KEY){
//            can_tx_data[0] = 0x80;  /* MEN */
            can_tx_data[1] = 0x10;  /* goto Pos #1 */
            can_tx_data[2] = 0x1F;  /* all axes move */
        }
        else if(sw_1 & SW1_TREAT_KEY){
//            can_tx_data[0] = 0x80;  /* MEN */
            can_tx_data[1] = 0x20;  /* goto Pos #2 */
            can_tx_data[2] = 0x1F;  /* all axes move */
        }
    }

    can_send(config[CFG_CAN_TX_ID]+1);

}

/*
|------------------------------------------------------------------------
|  CAN_DECODE_ACT()  -   Decode Action Command message
|
|  This routine will decode and process Event messages
|  from MC89 CAN packets.   These messages are
|  received from the MCPU to execute infrequent
|  tasks.    Each command packet received will result
|  in a DH8 response packet being sent.
|
|  The format of a command packet is:
|    byte 0:   Command Value
|    byte 1:   Subcommand value
|    byte 2:   Value #1, LSB
|    byte 3:   Value #1, MSB
|    byte 4:   Value #2, LSB
|    byte 5:   Value #2, MSB
|    byte 6:   Value #3, LSB
|    byte 7:   Value #3, MSB
|
|  Command Types:
|    00    No Operation - echo back data values
|    01    Reset - Execute software reset
|    02    Get Software Version
|    81    Set Config Parameter
|    82    Get Config Parameter
|    83    Load Config Defaults
|
|  Subcommand and data values vary according to the command type.
|
|  Command 01 - NOP
|  ---------------------------
|  Command Pkt:
|    byte 0:   00
|    byte 1:   data 1
|    byte 2:   data 2
|    byte 3:   data 3
|    byte 4:   data 4
|    byte 5:   data 5
|    byte 6:   data 6
|    byte 7:   data 7
|
|  Response:
|    byte 0:   00
|    byte 1:   data 1 (echo)
|    byte 2:   data 2 (echo)
|    byte 3:   data 3 (echo)
|    byte 4:   data 4 (echo)
|    byte 5:   data 5 (echo)
|    byte 6:   data 6 (echo)
|    byte 7:   data 7 (echo)
|
|  Command 01 - Reset
|  ---------------------------
|  Command Pkt:
|    byte 0:   01
|    byte 1:   0
|    byte 2:   AA    must be AA
|    byte 3:   55    must be 55
|    byte 4:   00
|    byte 5:   00
|    byte 6:   00
|    byte 7:   00
|
|  Response:
|    byte 0:   01
|    byte 1:   00
|    byte 2:   AA
|    byte 3:   55
|    byte 4:   00
|    byte 5:   00
|    byte 6:   00
|    byte 7:   00
|  Response packet is sent prior to reset execution.
|
|  Command 02 - Get Software Version
|  ---------------------------------
|  Command Pkt:
|    byte 0:   02
|    byte 1:   00
|    byte 2:   00
|    byte 3:   00
|    byte 4:   00
|    byte 5:   00
|    byte 6:   00
|    byte 7:   00
|
|  Response:
|    byte 0:   02
|    byte 1:   00
|    byte 2:   Minor Revision Code: 8-bit integer value: YY=0-99
|    byte 3:   Major Revsion
|              bits 3.3-3.0: Major revision code: X=0-9
|              bits 3.7-3.4: reserved
|    byte 4:   LSB of YMD code
|    byte 5:   MSB of YMD code
|              bits 5.7-5.1 = Year, 7-bit integer, with base year 2002:
|                             0=2002, 1=2003, 127=2127
|              bits 5.0-4.5 = Month, 4-bit integer:
|                             1=Jan.. 12=Dec
|              bits 4.4-4.0 = Day of Month, 5-bit integer
|                             1=day #1,  31=day #31
|    byte 6:   LSB of unit serial number
| c:\Keil\C51\bin\oh51 dib.omf HEXFILE (dbx.hex)
lchex  -t -fff -p -r1000,3fff -Nsib.hex dbx.hex 
del dbx.hex
copy sib*.hex "c:\program files\Windows NT\HyperTerminal"
pause                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  break;
    }


    if((BYTE)config[CFG_DB_PRT] & DBPRT_HC3_08) {
        printf("\nHC3 cmd:%02bXh sub:%02bXh  Val1:% 5d[%04X]",
            cmd, subcmd, data1, data1);
        printf(" Val2:% 5d[%04X] Val3:% 5d[%04X]",
            data2, data2, data3, data3);
    }

    /* format data to send - often echo of what we received */
    can_tx_data[0] = cmd;
    can_tx_data[1] = subcmd;
    can_tx_data[2] = LOWBYTE(data1);
    can_tx_data[3] = HIGHBYTE(data1);
    can_tx_data[4] = LOWBYTE(data2);
    can_tx_data[5] = HIGHBYTE(data2);
    can_tx_data[6] = LOWBYTE(data3);
    can_tx_data[7] = HIGHBYTE(data3);

    /* send response */
    can_send(config[CFG_CAN_TX_ID]+3);   /* HC3 */
}

/* end can.c */

