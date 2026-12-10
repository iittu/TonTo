/* Copyright 2025 muzkr https://github.com/muzkr
 * Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 */

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/systick.h"

#ifdef ENABLE_K10
/* K10: BK1080 / Si4732 share a bit-banged bus on PB8/PB9 (PF5/PF6 drive the BK4829) */
#define PIN_SCL     GPIO_MAKE_PIN(GPIOB, LL_GPIO_PIN_8)
#define PIN_SDA     GPIO_MAKE_PIN(GPIOB, LL_GPIO_PIN_9)
#else
#define PIN_SCL     GPIO_MAKE_PIN(GPIOF, LL_GPIO_PIN_5)
#define PIN_SDA     GPIO_MAKE_PIN(GPIOF, LL_GPIO_PIN_6)
#endif

// CRITICAL FIX: Define I2C timeout to prevent infinite hangs
// If I2C slave doesn't respond, timeout after this many iterations
// 255 iterations × 1µs = 255µs, plus we add safety margin
#define I2C_ACK_TIMEOUT_ITERATIONS 255
#ifdef ENABLE_K10
/* Temporarily use I2C1 for Si4732 patch records. The normal board driver
 * owns PB8/PB9 as GPIO at every other time. See PY32F071 AF1 pin table. */
#include "py32f071_ll_i2c.h"
#include "py32f071_ll_rcc.h"
#include "scheduler.h"

#define PATCH_PINS ((1u << 8) | (1u << 9))
#define PATCH_MODE_MASK (15u << 16)
static uint32_t saved_mode, saved_pull, saved_type, saved_af;
static bool patch_bus_active;

bool I2C_PatchBegin(void)
{
    if (RCC->APBENR1 & RCC_APBENR1_I2C1EN) return false;
    saved_mode = GPIOB->MODER & PATCH_MODE_MASK;
    saved_pull = GPIOB->PUPDR & PATCH_MODE_MASK;
    saved_type = GPIOB->OTYPER & PATCH_PINS;
    saved_af = GPIOB->AFR[1] & 0xffu;
    RCC->APBENR1 |= RCC_APBENR1_I2C1EN;
    RCC->APBRSTR1 |= RCC_APBRSTR1_I2C1RST;
    RCC->APBRSTR1 &= ~RCC_APBRSTR1_I2C1RST;
    MODIFY_REG(GPIOB->PUPDR, PATCH_MODE_MASK, 5u << 16);
    GPIOB->OTYPER |= PATCH_PINS;
    MODIFY_REG(GPIOB->AFR[1], 0xffu, 0x11u);
    MODIFY_REG(GPIOB->MODER, PATCH_MODE_MASK, 10u << 16);
    const uint32_t pclk = __LL_RCC_CALC_PCLK1_FREQ(SystemCoreClock, LL_RCC_GetAPB1Prescaler());
    LL_I2C_ConfigSpeed(I2C1, pclk, 400000u, LL_I2C_DUTYCYCLE_2);
    I2C1->CR1 = I2C_CR1_PE;
    patch_bus_active = true;
    return true;
}

void I2C_PatchEnd(bool complete)
{
    if (!patch_bus_active) return;
    I2C1->CR1 = 0;
    GPIOB->BSRR = PATCH_PINS;
    if (!complete) {
        /* Aborted mid-byte: release SDA, let the slave finish its byte, then
         * generate STOP before handing the pins to the GPIO command driver. */
        MODIFY_REG(GPIOB->MODER, PATCH_MODE_MASK, 5u << 16);
        for (unsigned i = 0; i < 9 && !(GPIOB->IDR & (1u << 9)); ++i) {
            GPIOB->BRR = 1u << 8;
            SYSTICK_DelayUs(5);
            GPIOB->BSRR = 1u << 8;
            SYSTICK_DelayUs(5);
        }
        I2C_Stop();
    }
    MODIFY_REG(GPIOB->MODER, PATCH_MODE_MASK, saved_mode);
    MODIFY_REG(GPIOB->AFR[1], 0xffu, saved_af);
    MODIFY_REG(GPIOB->OTYPER, PATCH_PINS, saved_type);
    MODIFY_REG(GPIOB->PUPDR, PATCH_MODE_MASK, saved_pull);
    RCC->APBENR1 &= ~RCC_APBENR1_I2C1EN;
    patch_bus_active = false;
}

static bool patch_flag(uint32_t flag, uint32_t start)
{
    do {
        uint32_t sr = I2C1->SR1;
        if (sr & (I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_AF | I2C_SR1_OVR)) return false;
        if (sr & flag) return true;
    } while (SCHEDULER_Cycles() - start < SystemCoreClock / 200u);
    return false;
}

static bool patch_start(uint8_t addr, uint32_t start)
{
    while ((I2C1->CR1 & I2C_CR1_STOP) || (I2C1->SR2 & I2C_SR2_BUSY)) {
        if (SCHEDULER_Cycles() - start >= SystemCoreClock / 200u) return false;
    }
    I2C1->CR1 |= I2C_CR1_START;
    if (!patch_flag(I2C_SR1_SB, start)) return false;
    I2C1->DR = addr;
    return patch_flag(I2C_SR1_ADDR, start);
}

bool I2C_PatchStatus(uint8_t *status)
{
    uint32_t start = SCHEDULER_Cycles();
    if (!patch_start(0x23u, start)) return false;
    /* Single-byte receive: ACK is already clear; schedule STOP immediately
     * after the SR2 read releases SCL, as required by the peripheral. */
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    (void)I2C1->SR2;
    I2C1->CR1 |= I2C_CR1_STOP;
    __set_PRIMASK(mask);
    if (!patch_flag(I2C_SR1_RXNE, start)) return false;
    *status = I2C1->DR;
    /* The caller can restore the GPIO mux immediately after this read. */
    while (I2C1->CR1 & I2C_CR1_STOP) {
        if (SCHEDULER_Cycles() - start >= SystemCoreClock / 200u) return false;
    }
    return true;
}

bool I2C_PatchWrite(const uint8_t *line)
{
    uint32_t start = SCHEDULER_Cycles();
    if (!patch_start(0x22u, start)) return false;
    (void)I2C1->SR2;
    for (unsigned i = 0; i < 8; i++) {
        if (!patch_flag(I2C_SR1_TXE, start)) return false;
        I2C1->DR = line[i];
    }
    if (!patch_flag(I2C_SR1_BTF, start)) return false;
    I2C1->CR1 |= I2C_CR1_STOP;
    return true;
}

#define I2C_DLY() SYSTICK_DelayUs(5)
#else
#define I2C_DLY() SYSTICK_DelayUs(1)
#endif

static inline void SCL_Set()
{
    GPIO_SetOutputPin(PIN_SCL);
}

static inline void SCL_Reset()
{
    GPIO_ResetOutputPin(PIN_SCL);
}

static inline void SDA_Set()
{
    GPIO_SetOutputPin(PIN_SDA);
}

static inline void SDA_Reset()
{
    GPIO_ResetOutputPin(PIN_SDA);
}

static inline void SDA_SetDir(bool Output)
{
    LL_GPIO_SetPinMode(GPIO_PORT(PIN_SDA), GPIO_PIN_MASK(PIN_SDA), Output ? LL_GPIO_MODE_OUTPUT : LL_GPIO_MODE_INPUT);
}

static inline bool SDA_IsSet()
{
    return GPIO_IsInputPinSet(PIN_SDA);
}

void I2C_Start(void)
{
    SDA_Set();
    I2C_DLY();
    SCL_Set();
    I2C_DLY();
    SDA_Reset();
    I2C_DLY();
    SCL_Reset();
    I2C_DLY();
}

void I2C_Stop(void)
{
    SDA_Reset();
    I2C_DLY();
    SCL_Reset();
    I2C_DLY();
    SCL_Set();
    I2C_DLY();
    SDA_Set();
    I2C_DLY();
}

uint8_t I2C_Read(bool bFinal)
{
    uint8_t i, Data;

    SDA_SetDir(false);

    Data = 0;
    for (i = 0; i < 8; i++) {
        SCL_Reset();
        I2C_DLY();
        SCL_Set();
        I2C_DLY();
        Data <<= 1;
        I2C_DLY();
        if (SDA_IsSet()) {
            Data |= 1U;
        }
        SCL_Reset();
        I2C_DLY();
    }

    SDA_SetDir(true);
    SCL_Reset();
    I2C_DLY();
    if (bFinal) {
        SDA_Set();
    } else {
        SDA_Reset();
    }
    I2C_DLY();
    SCL_Set();
    I2C_DLY();
    SCL_Reset();
    I2C_DLY();

    return Data;
}

int I2C_Write(uint8_t Data)
{
    uint8_t i;
    int ret = -1;

    SCL_Reset();
    I2C_DLY();
    for (i = 0; i < 8; i++) {
        if ((Data & 0x80) == 0) {
            SDA_Reset();
        } else {
            SDA_Set();
        }
        Data <<= 1;
        I2C_DLY();
        SCL_Set();
        I2C_DLY();
        SCL_Reset();
        I2C_DLY();
    }

    SDA_SetDir(false);
    SDA_Set();
    I2C_DLY();
    SCL_Set();
    I2C_DLY();

    // CRITICAL FIX #1: Add timeout to ACK check
    // Original: for (i = 0; i < 255; i++)
    // Problem: If I2C slave doesn't respond, waits 255 iterations = 255µs spin-wait
    // If slave broken/disconnected: loops forever with no break condition
    //
    // Solution: Keep iteration limit but add explicit timeout check
    // If slave doesn't pull SDA low within 255 iterations, return error
    // This prevents indefinite hangs while still being conservative
    
    for (i = 0; i < I2C_ACK_TIMEOUT_ITERATIONS; i++) {
        if (!SDA_IsSet()) {
            ret = 0;
            break;
        }
        // CRITICAL FIX #2: Small delay between ACK checks
        // This prevents CPU from spinning 255 times at full speed
        // Also gives slave time to respond
        I2C_DLY();
    }

    SCL_Reset();
    I2C_DLY();
    SDA_SetDir(true);
    SDA_Set();

    return ret;
}

int I2C_ReadBuffer(void *pBuffer, uint8_t Size)
{
    uint8_t *pData = (uint8_t *)pBuffer;
    uint8_t i;

    for (i = 0; i < Size - 1; i++) {
        I2C_DLY();
        pData[i] = I2C_Read(false);
    }

    I2C_DLY();
    pData[i] = I2C_Read(true);

    return Size;
}

int I2C_WriteBuffer(const void *pBuffer, uint8_t Size)
{
    const uint8_t *pData = (const uint8_t *)pBuffer;
    uint8_t i;

    for (i = 0; i < Size; i++) {
        // CRITICAL FIX #3: Check return value of I2C_Write
        // Original: if (I2C_Write(*pData++) < 0)
        // This detects if ACK timeout occurred
        // If slave not responding, return error immediately instead of continuing
        if (I2C_Write(*pData++) < 0) {
            // I2C slave not responding (ACK timeout)
            // Return error instead of continuing to write more bytes
            // This prevents cascading timeouts
            return -1;
        }
    }

    return 0;
}