/*
  system_gd32f30x_irc8m.c - SystemInit for boards WITHOUT a crystal (HQPI V1.4)

  Adapted by OpenLaser from GigaDevice's system_gd32f30x.c (GD32F30x SPL,
  via CommunityGD32Cores gd32-pio-spl-package 431ebde). That file is under the
  license below, which is retained as required.

  Why this exists: the SPL file hard-codes __SYSTEM_CLOCK_120M_PLL_HXTAL, which
  waits for an 8 MHz crystal and spins in while(1) forever if there isn't one.
  The HQPI V1.4 has no crystal (PD0/PD1 verified unconnected). This file:
    1. calls openlaser_early_init() FIRST, to force outputs to safe levels;
    2. runs the SPL's own 120 MHz-from-IRC8M sequence (IRC8M/2 x 30).
  Resulting clocks: CK_SYS = AHB = APB2 = 120 MHz, APB1 = 60 MHz (same as the
  HXTAL configuration the driver was written against). IRC8M accuracy is about
  +/-1-2 %, which is fine for UART and stepper timing.

  Defining SystemInit, SystemCoreClock and SystemCoreClockUpdate here means the
  framework archive's system_gd32f30x.o is never linked in.

  -------------------------------------------------------------------------
  Copyright (c) 2012 ARM LIMITED

  All rights reserved.
  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions are met:
  - Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
  - Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.
  - Neither the name of ARM nor the names of its contributors may be used
    to endorse or promote products derived from this software without
    specific prior written permission.

  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
  AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
  IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
  ARE DISCLAIMED. IN NO EVENT SHALL COPYRIGHT HOLDERS AND CONTRIBUTORS BE
  LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
  CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
  SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
  INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
  CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
  ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
  POSSIBILITY OF SUCH DAMAGE.
*/

#include "gd32f30x.h"

#define SEL_IRC8M       0x00U
#define SEL_HXTAL       0x01U
#define SEL_PLL         0x02U

uint32_t SystemCoreClock = 120000000U;

/* Board hook: forces outputs to safe levels. Weak no-op if a board has none. */
void openlaser_early_init(void) __attribute__((weak));
void openlaser_early_init(void) {}

static void system_clock_120m_irc8m(void);

void SystemInit(void)
{
    /* 1. Safety first, at the 8 MHz reset clock. */
    openlaser_early_init();

    /* FPU settings */
#if (__FPU_PRESENT == 1) && (__FPU_USED == 1)
    SCB->CPACR |= ((3UL << 10*2)|(3UL << 11*2));
#endif
    /* Reset the RCU clock configuration to the default reset state (as SPL). */
    RCU_CTL |= RCU_CTL_IRC8MEN;
    {
        volatile uint32_t i;
        RCU_CFG0 |= RCU_AHB_CKSYS_DIV2;
        for(i = 0; i < 20000; i++);
    }
    RCU_CFG0 = 0x00000000U;
    RCU_CFG1 = 0x00000000U;
    RCU_CTL &= ~(RCU_CTL_PLLEN | RCU_CTL_CKMEN | RCU_CTL_HXTALEN);
    RCU_INT = 0x009f0000U;
    RCU_CTL &= ~(RCU_CTL_HXTALBPS);

    /* 2. 120 MHz from IRC8M. */
    system_clock_120m_irc8m();
}

/* Verbatim from the SPL (__SYSTEM_CLOCK_120M_PLL_IRC8M branch). */
static void system_clock_120m_irc8m(void)
{
    uint32_t timeout = 0U;
    uint32_t stab_flag = 0U;

    RCU_CTL |= RCU_CTL_IRC8MEN;
    do{
        timeout++;
        stab_flag = (RCU_CTL & RCU_CTL_IRC8MSTB);
    }while((0U == stab_flag) && (IRC8M_STARTUP_TIMEOUT != timeout));

    if(0U == (RCU_CTL & RCU_CTL_IRC8MSTB)){
        while(1){
        }
    }

    RCU_APB1EN |= RCU_APB1EN_PMUEN;
    PMU_CTL |= PMU_CTL_LDOVS;

    RCU_CFG0 |= RCU_AHB_CKSYS_DIV1;     /* AHB  = SYSCLK  */
    RCU_CFG0 |= RCU_APB2_CKAHB_DIV1;    /* APB2 = AHB/1   */
    RCU_CFG0 |= RCU_APB1_CKAHB_DIV2;    /* APB1 = AHB/2   */

    /* CK_PLL = (CK_IRC8M/2) * 30 = 120 MHz */
    RCU_CFG0 &= ~(RCU_CFG0_PLLMF | RCU_CFG0_PLLMF_4 | RCU_CFG0_PLLMF_5);
    RCU_CFG0 |= RCU_PLL_MUL30;

    RCU_CTL |= RCU_CTL_PLLEN;
    while(0U == (RCU_CTL & RCU_CTL_PLLSTB)){
    }

    PMU_CTL |= PMU_CTL_HDEN;
    while(0U == (PMU_CS & PMU_CS_HDRF)){
    }
    PMU_CTL |= PMU_CTL_HDS;
    while(0U == (PMU_CS & PMU_CS_HDSRF)){
    }

    RCU_CFG0 &= ~RCU_CFG0_SCS;
    RCU_CFG0 |= RCU_CKSYSSRC_PLL;
    while(0U == (RCU_CFG0 & RCU_SCSS_PLL)){
    }
}

/* From the SPL, reduced to the HD-series paths used here. */
void SystemCoreClockUpdate(void)
{
    uint32_t sws, pllsel, pllpresel, predv0sel, pllmf, ck_src, idx, clk_exp;
    const uint8_t ahb_exp[16] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9};

    sws = GET_BITS(RCU_CFG0, 2, 3);
    switch(sws){
    case SEL_IRC8M:
        SystemCoreClock = IRC8M_VALUE;
        break;
    case SEL_HXTAL:
        SystemCoreClock = HXTAL_VALUE;
        break;
    case SEL_PLL:
        pllsel = (RCU_CFG0 & RCU_CFG0_PLLSEL);
        if(RCU_PLLSRC_HXTAL_IRC48M == pllsel){
            pllpresel = (RCU_CFG1 & RCU_CFG1_PLLPRESEL);
            ck_src = (RCU_PLLPRESRC_HXTAL == pllpresel) ? HXTAL_VALUE : IRC48M_VALUE;
            predv0sel = (RCU_CFG0 & RCU_CFG0_PREDV0);
            if(RCU_CFG0_PREDV0 == predv0sel){
                ck_src = HXTAL_VALUE / 2U;
            }
        }else{
            ck_src = IRC8M_VALUE / 2U;
        }
        pllmf = GET_BITS(RCU_CFG0, 18, 21);
        if((RCU_CFG0 & RCU_CFG0_PLLMF_4)){
            pllmf |= 0x10U;
        }
        if((RCU_CFG0 & RCU_CFG0_PLLMF_5)){
            pllmf |= 0x20U;
        }
        if(pllmf >= 15U){
            pllmf += 1U;
        }else{
            pllmf += 2U;
        }
        if(pllmf > 61U){
            pllmf = 63U;
        }
        SystemCoreClock = ck_src * pllmf;
        break;
    default:
        SystemCoreClock = IRC8M_VALUE;
        break;
    }

    idx = GET_BITS(RCU_CFG0, 4, 7);
    clk_exp = ahb_exp[idx];
    SystemCoreClock = SystemCoreClock >> clk_exp;
}
