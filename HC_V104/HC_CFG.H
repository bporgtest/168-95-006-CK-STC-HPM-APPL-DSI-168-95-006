/*
|========================================================
|  HC_CFG.H   -   Configuration Parameter Defines
|========================================================
*/


// *** Global Values ***
// Values defined here are owned by CFG.C module and
// are "extern" to other modules.
//
#ifdef  CFG_C
  #define   _EXTRN_          // inside CFG.C
#else
  #define   _EXTRN_  extern  // all other modules
#endif  

#if !defined(BYTE_DEF)
  typedef unsigned char BYTE;
  typedef unsigned int WORD;
  typedef unsigned long;
  #define BYTE_DEF
#endif  

#if !defined(LOWBYTE)
  #define LOWBYTE(word)   ((BYTE)( (word)&0xFF) )
  #define HIGHBYTE(word)  (LOWBYTE( (word)>>8 ) )
  #define DIM(x)          (sizeof(x) / sizeof(x[0]))
#endif

//  config[] array holds parameter values which are
//  accessed by various program routines at run time.
//  They are initialized to the values stored in FLASH and
//  can be updated using enter_config() routines.
//
#define  CONFIG_SIZE   64     
_EXTRN_  int xdata config[CONFIG_SIZE];

// Define locations of CONFIG[] array
#define  CFG_DB_RATE            0     /* debug screen refresh rate */
#define  CFG_DB_TERM_TYPE       1     /* debug screen type (0=TV920, 1=ANSI) */
#define  CFG_DB_PRT             2     /* debug printout enable flags */
   #define   DBPRT_TM5_04    0x04       /* 1=show TM5 cmd data */
   #define   DBPRT_HC3_08    0x08       /* 1=show HC3 response data */
#define  CFG_CAN_RX_ID          3     /* ID of CAN RX */
#define  CFG_CAN_RX_MASK        4     /* Mask for RX */
#define  CFG_CAN_TX_ID          5     /* ID to send */
#define  CFG_CAN_TX_RATE        6     /* how often to CAN TX */
#define  CFG_ADC0_OFFS          7     /* ADC0.0 Offset val = (adc * N) / 4096*/
#define  CFG_ADC0_SCALER        8     /* ADC0.0 Scaler */
#define  CFG_CAN_RX3_ID         9     /* ID of CAN RX3 */

/* add new values here */

#define  CFG_VERS              62     /* CFG Default Version # (for autoupdate) */
#define  CFG_SERNO             63     /* unit serial number */


typedef  struct {
    char   desc[50];    /* prompt string */
    BYTE   cfg_addr;    /* config[] addr  */
    int    min_data;    /* low limit */
    int    max_data;    /* high limit */
    BYTE   disp_format; /* 0=unsigned decimal (%6u) */
                        /* 1=signed decimal (% 6d) */
                        /* 2=hex byte (%02X) */
                        /* 3=hex word (%04X) */
    BYTE   action;      /* update action code */
} CFG_DEF;


//
//  Define an array in CODE space, starting at loc. 0 
//
//  This is the ScratchPad Flash sector of the 8051C041.
//  It can then be read as a simple array:
//     val = cfg_dat_rd[i];
//  or written 
//     cfg_dat_wr[i] = val;
//
//  Note special bits in PSCTL reg must be enabled for 
//  access to be allowed.  When enabled, reads
//  are from CODE memory.  When enabled writes are to
//  XDATA memory.   
// 
//  Values can be READ from this sector
#define  cfg_dat_rd ((int code *) 0x0000)
//  Values can be WRITTEN to this sector (PSWE=1)
#define  cfg_dat_wr ((int xdata *) 0x0000)

/*
|-----------------------------------------------------
|  Each config parameter has these values:
|  
|  typedef  struct {
|    char   desc[50];    // prompt string 
|    BYTE   cfg_addr;    // config[] addr  
|    int    min_data;    // low limit 
|    int    max_data;    // high limit 
|    BYTE   disp_format; // 0=unsigned decimal (%6u) 
|                        // 1=signed decimal (% 6d) 
|                        // 2=hex byte (%02X) 
|                        // 3=hex word (%04X) 
|    BYTE   action;      // update action code 
|  } CFG_DEF;
|
|  
|-----------------------------------------------------
*/

_EXTRN_ CFG_DEF code cfg[] 
    #ifdef CFG_C 
    = {



   "CAN TM1 RX ID............................(hex)",
   CFG_CAN_RX_ID,             /* config addr */
   0,                         /* min data */
   0x7FF,                     /* max data */
   3,                         /* disp format: hex word */
   0,                         /* update action: none */

   "CAN TM2 RX ID............................(hex)",
   CFG_CAN_RX3_ID,            /* config addr */
   0,                         /* min data */
   0x7FF,                     /* max data */
   3,                         /* disp format: hex word */
   0,                         /* update action: none */

   "CAN RX MASK..............................(hex)",
   CFG_CAN_RX_MASK,           /* config addr */
   0,                         /* min data */
   0x7FF,                     /* max data */
   3,                         /* disp format: hex word */
   0,                         /* update action: none */

   "CAN TX ID................................(hex)",
   CFG_CAN_TX_ID,             /* config addr */
   0,                         /* min data */
   0x7FF,                     /* max data */
   3,                         /* disp format: hex word */
   0,                         /* update action: none */

   "CAN TX Rate..........................(x10msec)",
   CFG_CAN_TX_RATE,           /* config addr */
   0,                         /* min data */
   255,                       /* max data */
   0,                         /* disp format: unsigned decimal */
   0,                         /* update action: none */

   "Debug Print Enable Flags................(bits)",
   CFG_DB_PRT,                /* config addr */
   0,                         /* min data */
   255,                       /* max data */
   2,                         /* disp format: hex byte */
   0,                         /* update action: none */

   "24V Mon ADC Scaler..................(.1V/4096)",
   CFG_ADC0_SCALER,           /* config addr */ 
   -32768,                    /* min data */
   32767,                     /* max data */
   1,                         /* disp format: signed decimal */
   0,                         /* update action: none */


   "24V Mon ADC Offset.......................(adc)",
   CFG_ADC0_OFFS,             /* config addr */ 
   -32768,                    /* min data */
   32767,                     /* max data */
   1,                         /* disp format: signed decimal */
   0,                         /* update action: none */

    }
    #endif
    ;


/* total number of config parameters */
_EXTRN_ const BYTE code NUM_CFG_DEF
   #ifdef CFG_C
   = sizeof(cfg)/
     sizeof(cfg[0])
   #endif
   ;


/*
|   Array of default values for CONFIG[]
|
|   This values are to be loaded into the config[] array once
|   when system is first initialized.
|
|   Unused locations are 0xFFFF to avoid extra FLASH writes.
*/
_EXTRN_ const int code cfg_def[CONFIG_SIZE]
    #ifdef CFG_C 
     = {

/*  CFG_DB_RATE          0   */     50,     /* debug screen refresh rate */
/*  CFG_DB_TERM_TYPE     1   */      1,     /* 0=VT920 (XTALK), 1=ANSI debug terminal */
/*  CFG_DB_PRT           2   */      0,     /* debug printout enable flags */
/*  CFG_CAN_RX_ID        3   */  0x201,     /* base ID of CAN RX */
/*  CFG_CAN_RX_MASK      4   */  0x7FF,     /* Mask for RX */
/*  CFG_CAN_TX_ID        5   */  0x300,     /* ID to send */
/*  CFG_CAN_TX_RATE      6   */     10,     /* how often to CAN TX, x10msec */
/*  CFG_ADC0_OFFS        7   */      0,     /* ADC0.0 Offset val = (adc * N) / 4096*/
/*  CFG_ADC0_SCALER      8   */    289,     /* ADC0.0 Scaler */
/*  CFG_CAN_RX3_ID       9   */  0x202,     /* ID of CAN RX3 */

/*                      10   */      0,     /* */
/*                      11   */      0,     /* */
/*                      12   */      0,     /* *   
/*                      13   */      0,
/*                      14   */      0,
/*                      15   */      0,
/*                      16   */      0,
/*                      17   */      0,
/*                      18   */      0,
/*                      19   */      0,

/*                      20   */      0,     /* */
/*                      21   */      0,     /* */
/*                      22   */      0,     /* *   
/*                      23   */      0,
/*                      24   */      0,
/*                      25   */      0,
/*                      26   */      0,
/*                      27   */      0,
/*                      28   */      0,
/*                      29   */      0,

/*                      30   */      0,     /* */
/*                      31   */      0,     /* */
/*                      32   */      0,     /* *   
/*                      33   */      0,
/*                      34   */      0,
/*                      35   */      0,
/*                      36   */      0,
/*                      37   */      0,
/*                      38   */      0,
/*                      39   */      0,

/*                      40   */      0,     /* */
/*                      41   */      0,     /* */
/*                      42   */      0,     /* *   
/*                      43   */      0,
/*                      44   */      0,
/*                      45   */      0,
/*                      46   */      0,
/*                      47   */      0,
/*                      48   */      0,
/*                      49   */      0,

/*                      50   */      0,     /* */
/*                      51   */      0,     /* */
/*                      52   */      0,     /* *   
/*                      53   */      0,
/*                      54   */      0,
/*                      55   */      0,
/*                      56   */      0,
/*                      57   */      0,
/*                      58   */      0,
/*                      59   */      0,

/*                      60   */      0,     /* */
/*                      61   */      0,     /* */

/*  CFG_VERS            62   */      1,     /* CFG Default Version # */
/*  CFG_SERNO           63   */      0      /* unit serial number */
	
}
#endif
;

// *** function prototypes ***
void cfg_enter(void);
void cfg_util(void);
void cfg_save(void);
void cfg_init(void);
void cfg_load_def(void);


#undef  _EXTRN_

/* end CFG.H */
