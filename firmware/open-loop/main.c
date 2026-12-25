/*
 * Senkron buck test kartı - açık çevrim PWM (STM32F103C6T6)
 *
 * TIM1 tamamlayıcı çıkışları ve donanım ölü zaman üretecini kullanır:
 *   PA8  = TIM1_CH1   -> J3 (HIN, üst MOSFET)
 *   PB13 = TIM1_CH1N  -> J2 (LIN, alt MOSFET)
 *   PC13 = LED (çalıştığını gösterir)
 *
 * 72 MHz (8 MHz kristal x 9), PWM 50 kHz, ölü zaman 43 tick = 597 ns.
 * Yumuşak başlatma: duty %START_PCT'den %TARGET_PCT'e her 1 ms'de +%1.
 *
 * Sadece CMSIS register erişimi kullanır. STM32CubeIDE'de normal
 * "STM32 Project" sihirbazıyla F103C6Tx projesi aç (CMSIS dosyaları
 * ve include yolları hazır gelir), Src/main.c içeriğini bu dosyayla
 * tamamen değiştir.
 */
#define STM32F103x6
#include "stm32f1xx.h"
void SystemInit(void) { }

/* ---- Test ayarları: değiştirip yeniden yükle ---- */
#define TARGET_PCT   20u   /* hedef duty (%), ilk test için küçük başla */
#define START_PCT    10u   /* yumuşak başlatma başlangıç duty (%) */
#define MAX_PCT      50u   /* güvenlik tavanı */
#define BOOT_DELAY_MS 2000u /* reset sonrası PWM başlamadan bekleme */

/* Encoder ile duty kontrolü: 1 = açık (TARGET_PCT sadece başlangıç hedefi),
   0 = hedef sabit TARGET_PCT. A = PA0, B = PA1 (TIM2), 4x sayım. */
#define ENCODER_DUTY       1
#define ENC_COUNTS_PER_DETENT 4   /* çoğu modül: 1 tık = 4 sayım; 2 ise 2 yaz */
#define ENC_STEP_PCT       1      /* her tık kaç % duty değiştirir */
#define ENC_INITIAL_PCT    0      /* encoder açıkken başlangıç hedefi */

#define TIM_ARR      1439u /* 72 MHz / 1440 = 50 kHz */
#define DEAD_TICKS   43u   /* 43 x 13,89 ns = 597 ns */

#if (TARGET_PCT > MAX_PCT) || (START_PCT > TARGET_PCT) || (ENC_INITIAL_PCT > MAX_PCT)
#error "Duty ayarları tutarsız"
#endif

/* SysTick kesmesiz kullanılır (COUNTFLAG yoklanır), böylece projedeki
   SysTick_Handler ile çakışma olmaz. */
static uint32_t ms_tick;

static uint32_t now(void)
{
    if (SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) {
        ms_tick++;
    }
    return ms_tick;
}

static void clock_72mhz(void)
{
    /* Kristal başlamazsa burada kalır; kapı sürücü girişleri 10k ile
       GND'ye çekili olduğundan MOSFET'ler kapalı kalır. */
    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY)) { }

    FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

    /* AHB 72, APB1 36, APB2 72 MHz */
    RCC->CFGR = RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9 | RCC_CFGR_PPRE1_DIV2;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) { }

    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) { }
}

static void gpio_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN |
                    RCC_APB2ENR_IOPCEN | RCC_APB2ENR_AFIOEN;

    /* PA8: alternatif fonksiyon push-pull, 50 MHz (CRH bit 3:0) */
    GPIOA->CRH = (GPIOA->CRH & ~(0xFu << 0)) | (0xBu << 0);
    /* PB13: alternatif fonksiyon push-pull, 50 MHz (CRH bit 23:20) */
    GPIOB->CRH = (GPIOB->CRH & ~(0xFu << 20)) | (0xBu << 20);
    /* PC13: çıkış push-pull, 2 MHz (LED) */
    GPIOC->CRH = (GPIOC->CRH & ~(0xFu << 20)) | (0x2u << 20);
    GPIOC->BSRR = GPIO_BSRR_BS13; /* LED söner (aktif düşük kart) */

    /* PA0, PA1: encoder girişleri, dahili pull-up (CRL bit 7:0 = 0x88) */
    GPIOA->CRL = (GPIOA->CRL & ~0xFFu) | 0x88u;
    GPIOA->BSRR = GPIO_BSRR_BS0 | GPIO_BSRR_BS1;
}

static inline uint32_t pct_to_ccr(uint32_t pct)
{
    return (pct * (TIM_ARR + 1u)) / 100u;
}

static void tim1_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;

    TIM1->PSC  = 0;
    TIM1->ARR  = TIM_ARR;
    TIM1->CCR1 = pct_to_ccr(START_PCT);

    /* Kanal 1: PWM modu 1, önyükleme (preload) açık */
    TIM1->CCMR1 = (6u << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;

    /* CH1 ve CH1N çıkışları, ikisi de aktif yüksek */
    TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC1NE;

    /* Ölü zaman 43 tick; MOE kapalıyken iki çıkış da düşük (OSSI) */
    TIM1->BDTR = DEAD_TICKS | TIM_BDTR_OSSI | TIM_BDTR_OSSR;

    TIM1->CR1 = TIM_CR1_ARPE;         /* kenar hizalı, yukarı sayım */
    TIM1->EGR = TIM_EGR_UG;           /* değerleri yükle */
}

static void enc_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    TIM2->PSC   = 0;
    TIM2->ARR   = 0xFFFFu;
    /* CC1S = CC2S = 01 (girişler TI1, TI2), giriş filtresi 0x6 */
    TIM2->CCMR1 = TIM_CCMR1_CC1S_0 | TIM_CCMR1_CC2S_0 |
                  (6u << TIM_CCMR1_IC1F_Pos) | (6u << TIM_CCMR1_IC2F_Pos);
    TIM2->SMCR  = 3u;                 /* encoder modu 3: iki kanalda da say */
    TIM2->CCER  = TIM_CCER_CC1E | TIM_CCER_CC2E;
    TIM2->CNT   = 0x8000u;            /* ortadan başla, taşma olmasın */
    TIM2->CR1   = TIM_CR1_CEN;
}

/* Encoder tıklarını okur, hedef duty'yi 0..MAX_PCT aralığında günceller */
static int32_t enc_update(int32_t target)
{
    int32_t delta = ((int32_t)TIM2->CNT - 0x8000) / ENC_COUNTS_PER_DETENT;
    if (delta != 0) {
        TIM2->CNT = (uint16_t)((int32_t)TIM2->CNT - delta * ENC_COUNTS_PER_DETENT);
        target += delta * ENC_STEP_PCT;
        if (target < 0) { target = 0; }
        if (target > (int32_t)MAX_PCT) { target = (int32_t)MAX_PCT; }
    }
    return target;
}

int main(void)
{
    clock_72mhz();
    gpio_init();
    tim1_init();
    enc_init();
    SysTick->LOAD = 72000u - 1u;      /* 1 ms */
    SysTick->VAL  = 0u;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;

    /* Açılış bekleme: LED hızlı yanıp söner, PWM yok */
    uint32_t t0 = now();
    while ((now() - t0) < BOOT_DELAY_MS) {
        GPIOC->ODR ^= GPIO_ODR_ODR13;
        uint32_t t = now();
        while ((now() - t) < 100u) { }
    }

    /* PWM'i başlat (duty START_PCT'de) */
    TIM1->CR1 |= TIM_CR1_CEN;
    TIM1->BDTR |= TIM_BDTR_MOE;

#if ENCODER_DUTY
    uint32_t duty = 0u;
    int32_t target = ENC_INITIAL_PCT;
    TIM1->CCR1 = 0u;
#else
    uint32_t duty = START_PCT;
    int32_t target = TARGET_PCT;
#endif
    uint32_t last_step = now();
    uint32_t last_led = now();

    for (;;) {
        if ((now() - last_step) >= 1u) {
            last_step = now();
#if ENCODER_DUTY
            target = enc_update(target);
#endif
            /* duty hedefe 1 ms'de %1 adımla yaklaşır (hem artış hem azalış) */
            if (duty < (uint32_t)target) {
                duty++;
                TIM1->CCR1 = pct_to_ccr(duty);
            } else if (duty > (uint32_t)target) {
                duty--;
                TIM1->CCR1 = pct_to_ccr(duty);
            }
        }
        if ((now() - last_led) >= 500u) {
            last_led = now();
            GPIOC->ODR ^= GPIO_ODR_ODR13;
        }
    }
}
