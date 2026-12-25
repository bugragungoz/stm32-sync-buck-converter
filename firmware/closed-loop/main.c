/*
 * Senkron buck test kartı - kapalı çevrim CV/CC + INA226 ölçüm + 0.91" OLED
 * STM32F103C6T6, sadece CMSIS register erişimi.
 *
 * KULLANIM
 *   Encoder döndürülünce seçili değer değişir, butona (PB0) basınca seçim
 *   VS (gerilim hedefi) ile CS (akım sınırı) arasında geçer. Değişiklik
 *   sırasında ekranın 1. satırı 1.5 s "VS 5.000 V" ya da "CS 0.300 A" gösterir.
 *   Normalde: 1. satır çıkış gerilimi (mV / V), 2. satır çıkış akımı (mA / A).
 *
 *   VS ve CS her zaman birlikte geçerlidir. Yük, akımı CS'in altında tutuyorsa
 *   çıkış VS'e regüle edilir (CV). Yük CS'in üstünde akım çekmeye çalışırsa
 *   gerilim düşürülür ve akım CS'de tutulur (CC); bu durumda 1. satır "CC"
 *   ile başlar. Geçiş otomatiktir.
 *
 * DONANIM
 *   PA8  = TIM1_CH1   -> HIN (üst MOSFET)    PB13 = TIM1_CH1N -> LIN (alt MOSFET)
 *   PA0, PA1 = encoder A, B (TIM2)           PB0  = encoder butonu (GND'ye)
 *   PB6 = I2C1 SCL, PB7 = I2C1 SDA  (INA226 ve SSD1306 aynı hatta)
 *   PC13 = LED, TIM3 = zaman tabanı (pin yok)
 *   72 MHz, PWM 50 kHz, ölü zaman 43 tick = 597 ns.
 *
 * KONTROL
 *   Her LOOP_MS'de INA226 okunur. Gerilim hatası (VS rampalı referansı - Vout)
 *   ve akım hatası (CS - Iout) ayrı kazançlarla duty artışına çevrilir; küçük
 *   olan seçilip tek bir integratöre eklenir (CV/CC seçici). Duty %MAX_PCT'de
 *   sınırlanır (anti-windup).
 *
 * KORUMA (yalnızca yazılım, mikrosaniye hızında DEĞİL)
 *   INA226 okunamazsa, akım OCP_MA'yı ya da gerilim OVP_MV'yi TRIP_COUNT
 *   ardışık örnekte aşarsa PWM kapanır ve reset'e kadar kapalı kalır.
 *   Donanım korumasız sert kısa devre/ani yük bağlama OCP'yi tetikler.
 */
#define STM32F103x6
#include "stm32f1xx.h"
void SystemInit(void) { }

/* ====================================================================== */
/*  AYARLAR                                                               */
/* ====================================================================== */

/* --- Güç katı --- */
#define TIM_ARR          1439u    /* 72 MHz / 1440 = 50 kHz */
#define DEAD_TICKS       43u      /* 43 x 13,89 ns = 597 ns */
#define MAX_PCT          50u      /* duty tavanı (%) */
#define BOOT_DELAY_MS    2000u    /* reset sonrası PWM başlamadan bekleme */

/* --- Hedefler (VS = gerilim hedefi, CS = akım sınırı) --- */
#define VS_MAX_MV        6000     /* VS tavanı (mV) */
#define CS_MAX_MA        600      /* CS tavanı (mA); INA226 shunt aralığı sınırlar */
#define CS_DEFAULT_MA    300      /* açılışta CS (mA) */
#define VS_SLEW_MV_S     2000     /* referansın VS'e yaklaşma hızı (mV/s) */

/* --- Encoder / buton --- */
#define ENC_COUNTS_PER_DETENT 2   /* 1 tık = 2 sayım (bu encoder); 4 ise 4 yaz */
#define ENC_STEP_VS_MV   100      /* VS seçiliyken tık başına mV */
#define ENC_STEP_CS_MA   10       /* CS seçiliyken tık başına mA */
#define UI_SHOW_MS       1500u    /* değişiklikte hedef değerin ekranda kalma süresi */

/* --- Kontrol çevrimi --- */
#define CV_BW_HZ         30       /* gerilim çevrimi kesim frekansı (Hz) */
#define VIN_NOM_MV       12000    /* tasarım giriş gerilimi (mV) */
#define CC_GAIN_FACTOR   1.52f    /* akım çevrimi: 7.6 ohm tasarım yükü x 0.2 güvenlik */

/* --- Koruma --- */
#define OCP_MA           700      /* bu akımı aşarsa PWM kapanır (mA) */
#define OVP_MV           7000     /* bu gerilimi aşarsa PWM kapanır (mV) */
#define TRIP_COUNT       3        /* kaç ardışık örnekte görülünce kapansın */
#define INA_FAIL_COUNT   5        /* kaç ardışık okuma hatasında kapansın */

/* --- Ölçüm kalibrasyonu: gösterilen = (okunan - OFFSET) * GAIN / 1000 --- */
#define SHUNT_MOHM       98       /* R7 gerçek değeri ~0.098 ohm. 10 mohm takarsan 10 yaz */
#define I_OFFSET_UA      0
#define I_GAIN_PERMILLE  1153
#define V_OFFSET_MV      0
#define V_GAIN_PERMILLE  951

/* --- I2C, INA226, OLED --- */
#define I2C_FAST         1        /* 1 = 400 kHz (döngü 2 ms), 0 = 100 kHz (döngü 4 ms) */
#define I2C_TMO          60000u   /* yoklama zaman aşımı (döngü sayısı) */
#define INA_ADDR         0x44u    /* bu modülde A1 VCC, A0 GND */
#define INA_CONFIG       0x4097u  /* ortalama yok, 332 us (bus ve shunt), sürekli mod */
#define OLED_FLIP        0        /* ekran ters görünürse 1 yap */
#define I2C_SCAN         0        /* 1 = sadece I2C taraması: bulunan adresler ve INA kimliği ekranda */

/* ====================================================================== */
/*  TÜRETİLMİŞ SABİTLER (değiştirmeyin)                                   */
/* ====================================================================== */
#define LOOP_MS          (I2C_FAST ? 2u : 4u)
/* Gerilim integratörü: hata (mV) başına her adımda eklenen duty (CCR x 65536) */
#define KI_V_Q16   ((int32_t)(6.2832f * CV_BW_HZ * (LOOP_MS / 1000.0f) * (TIM_ARR + 1u) * 65536.0f / (float)VIN_NOM_MV))
/* Akım integratörü: hata (mA) başına */
#define KI_I_Q16   ((int32_t)((float)KI_V_Q16 * CC_GAIN_FACTOR))
#define DUTY_MAX_Q16 ((int32_t)(((MAX_PCT * (TIM_ARR + 1u)) / 100u) << 16))

enum { FAULT_NONE = 0, FAULT_INA, FAULT_I2C, FAULT_OCP, FAULT_OVP };

/* ====================================================================== */
/*  ZAMAN (TIM3, 10 kHz sayaç)                                            */
/* ====================================================================== */
static void time_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    TIM3->PSC = 7199u;                /* APB1 zamanlayıcı saati 72 MHz -> 10 kHz */
    TIM3->ARR = 0xFFFFu;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->CR1 = TIM_CR1_CEN;
}

/* ms döndürür. 16 bit sayaç taşması korumalı; en az 6 saniyede bir çağrılmalı
   (ana döngüde sürekli çağrılıyor). */
static uint32_t now(void)
{
    static uint16_t last;
    static uint32_t hi;
    uint16_t c = (uint16_t)TIM3->CNT;
    if (c < last) { hi += 0x10000u; }
    last = c;
    return (hi | c) / 10u;
}

/* ====================================================================== */
/*  SAAT, GPIO                                                            */
/* ====================================================================== */
static void clock_72mhz(void)
{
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
    GPIOA->CRH = (GPIOA->CRH & ~(0xFu << 0)) | (0xBu << 0);     /* PA8  AF push-pull */
    GPIOB->CRH = (GPIOB->CRH & ~(0xFu << 20)) | (0xBu << 20);   /* PB13 AF push-pull */
    GPIOC->CRH = (GPIOC->CRH & ~(0xFu << 20)) | (0x2u << 20);   /* PC13 LED çıkış */
    GPIOC->BSRR = GPIO_BSRR_BS13;                               /* LED söner */
    GPIOA->CRL = (GPIOA->CRL & ~0xFFu) | 0x88u;                 /* PA0, PA1 giriş (pull) */
    GPIOA->BSRR = GPIO_BSRR_BS0 | GPIO_BSRR_BS1;                /* pull-up */
    GPIOB->CRL = (GPIOB->CRL & ~0xFu) | 0x8u;                   /* PB0 buton giriş (pull) */
    GPIOB->BSRR = GPIO_BSRR_BS0;                                /* pull-up */
}

/* ====================================================================== */
/*  TIM1 PWM                                                              */
/* ====================================================================== */
static void tim1_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;
    TIM1->PSC  = 0;
    TIM1->ARR  = TIM_ARR;
    TIM1->CCR1 = 0;
    TIM1->CCMR1 = (6u << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;   /* PWM modu 1 */
    TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC1NE;
    TIM1->BDTR = DEAD_TICKS | TIM_BDTR_OSSI | TIM_BDTR_OSSR;      /* MOE kapalı */
    TIM1->CR1 = TIM_CR1_ARPE;
    TIM1->EGR = TIM_EGR_UG;
}

/* ====================================================================== */
/*  ENCODER (TIM2) VE BUTON                                               */
/* ====================================================================== */
static void enc_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    TIM2->PSC   = 0;
    TIM2->ARR   = 0xFFFFu;
    TIM2->CCMR1 = TIM_CCMR1_CC1S_0 | TIM_CCMR1_CC2S_0 |
                  (6u << TIM_CCMR1_IC1F_Pos) | (6u << TIM_CCMR1_IC2F_Pos);
    TIM2->SMCR  = 3u;                                 /* iki kanalda da say */
    TIM2->CCER  = TIM_CCER_CC1E | TIM_CCER_CC2E;
    TIM2->CNT   = 0x8000u;                            /* ortadan başla */
    TIM2->CR1   = TIM_CR1_CEN;
}

/* target'ı tık başına step kadar değiştirir, 0..maxv aralığında tutar.
   Değişim olduysa *changed = 1 yapar. */
static int32_t enc_update(int32_t target, int32_t step, int32_t maxv, int *changed)
{
    int32_t delta = ((int32_t)TIM2->CNT - 0x8000) / ENC_COUNTS_PER_DETENT;
    if (delta != 0) {
        TIM2->CNT = (uint16_t)((int32_t)TIM2->CNT - delta * ENC_COUNTS_PER_DETENT);
        target += delta * step;
        if (target < 0)    { target = 0; }
        if (target > maxv) { target = maxv; }
        *changed = 1;
    }
    return target;
}

/* ====================================================================== */
/*  I2C1 (PB6 SCL, PB7 SDA): yoklamalı, zaman aşımlı                      */
/* ====================================================================== */
static void i2c_config(void)
{
    I2C1->CR1 = 0;
    I2C1->CR2 = 36u;                  /* APB1 = 36 MHz */
#if I2C_FAST
    I2C1->CCR   = I2C_CCR_FS | 30u;   /* 36 MHz / (3 x 400 kHz) */
    I2C1->TRISE = 12u;
#else
    I2C1->CCR   = 180u;               /* 36 MHz / (2 x 100 kHz) */
    I2C1->TRISE = 37u;
#endif
    I2C1->CR1 = I2C_CR1_PE;
}

static void i2c_reset(void)
{
    I2C1->CR1 |= I2C_CR1_SWRST;
    I2C1->CR1 &= ~I2C_CR1_SWRST;
    i2c_config();
}

static void short_delay(void)
{
    for (volatile uint32_t i = 0; i < 300u; i++) { }
}

static void i2c_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;

    /* Hat kurtarma: bir cihaz SDA'yı düşük tutuyorsa 9 saat darbesi gönder */
    GPIOB->BSRR = GPIO_BSRR_BS6 | GPIO_BSRR_BS7;
    GPIOB->CRL = (GPIOB->CRL & 0x00FFFFFFu) | 0x77000000u;   /* açık drain çıkış */
    for (int i = 0; i < 9; i++) {
        GPIOB->BRR = GPIO_BRR_BR6;   short_delay();
        GPIOB->BSRR = GPIO_BSRR_BS6; short_delay();
    }
    GPIOB->BRR = GPIO_BRR_BR7;       short_delay();          /* STOP koşulu */
    GPIOB->BSRR = GPIO_BSRR_BS7;     short_delay();
    GPIOB->CRL = (GPIOB->CRL & 0x00FFFFFFu) | 0xFF000000u;   /* AF açık drain */

    I2C1->CR1 |= I2C_CR1_SWRST;
    I2C1->CR1 &= ~I2C_CR1_SWRST;
    i2c_config();
}

static int i2c_wait(uint32_t flag)
{
    uint32_t t = I2C_TMO;
    while (!(I2C1->SR1 & flag)) {
        if (I2C1->SR1 & I2C_SR1_AF) {
            I2C1->SR1 &= ~I2C_SR1_AF;
            I2C1->CR1 |= I2C_CR1_STOP;
            return -1;
        }
        if (--t == 0u) {
            I2C1->CR1 |= I2C_CR1_STOP;
            return -1;
        }
    }
    return 0;
}

static int i2c_wait_stop_done(void)
{
    uint32_t t = I2C_TMO;
    while (I2C1->CR1 & I2C_CR1_STOP) {
        if (--t == 0u) { return -1; }
    }
    return 0;
}

static int i2c_write(uint8_t addr, const uint8_t *d, uint32_t n)
{
    uint32_t t = I2C_TMO;
    while (I2C1->SR2 & I2C_SR2_BUSY) {
        if (--t == 0u) { i2c_reset(); return -1; }
    }
    I2C1->CR1 |= I2C_CR1_START;
    if (i2c_wait(I2C_SR1_SB))   { i2c_reset(); return -1; }
    I2C1->DR = (uint8_t)(addr << 1);
    if (i2c_wait(I2C_SR1_ADDR)) { i2c_reset(); return -1; }
    (void)I2C1->SR2;                                  /* ADDR bayrağını temizle */
    for (uint32_t i = 0; i < n; i++) {
        if (i2c_wait(I2C_SR1_TXE)) { i2c_reset(); return -1; }
        I2C1->DR = d[i];
    }
    if (i2c_wait(I2C_SR1_BTF)) { i2c_reset(); return -1; }
    I2C1->CR1 |= I2C_CR1_STOP;
    if (i2c_wait_stop_done()) { i2c_reset(); return -1; }
    return 0;
}

/* Kaydı seç, sonra 2 bayt oku (büyük bayt önce) */
static int i2c_read16(uint8_t addr, uint8_t reg, uint16_t *out)
{
    if (i2c_write(addr, &reg, 1)) { return -1; }
    I2C1->CR1 |= I2C_CR1_ACK | I2C_CR1_POS;
    I2C1->CR1 |= I2C_CR1_START;
    if (i2c_wait(I2C_SR1_SB))   { i2c_reset(); return -1; }
    I2C1->DR = (uint8_t)((addr << 1) | 1u);
    if (i2c_wait(I2C_SR1_ADDR)) { i2c_reset(); return -1; }
    (void)I2C1->SR2;
    I2C1->CR1 &= ~I2C_CR1_ACK;
    if (i2c_wait(I2C_SR1_BTF))  { i2c_reset(); return -1; }
    I2C1->CR1 |= I2C_CR1_STOP;
    uint8_t hi = (uint8_t)I2C1->DR;
    uint8_t lo = (uint8_t)I2C1->DR;
    I2C1->CR1 &= ~I2C_CR1_POS;
    if (i2c_wait_stop_done()) { i2c_reset(); return -1; }
    *out = (uint16_t)(((uint16_t)hi << 8) | lo);
    return 0;
}

/* ====================================================================== */
/*  INA226                                                                */
/* ====================================================================== */
static int ina_write16(uint8_t reg, uint16_t v)
{
    uint8_t b[3] = { reg, (uint8_t)(v >> 8), (uint8_t)v };
    return i2c_write(INA_ADDR, b, 3);
}

/* Üretici kimliğini (0x5449) doğrular, sonra yapılandırır */
static int ina_init(void)
{
    uint16_t id = 0;
    for (int k = 0; k < 3; k++) {
        if (i2c_read16(INA_ADDR, 0xFE, &id) == 0 && id == 0x5449u) {
            return ina_write16(0x00, INA_CONFIG);
        }
        uint32_t t = now();
        while ((now() - t) < 10u) { }
    }
    return -1;
}

static int32_t scale_permille(int32_t x, int32_t g)
{
    return (x / 1000) * g + ((x % 1000) * g) / 1000;
}

/* Kalibre edilmiş gerilim (mV) ve akım (uA) */
static int ina_measure(int32_t *v_mv, int32_t *i_ua)
{
    uint16_t rv, rs;
    if (i2c_read16(INA_ADDR, 0x02, &rv)) { return -1; }   /* bus gerilimi */
    if (i2c_read16(INA_ADDR, 0x01, &rs)) { return -1; }   /* shunt gerilimi */
    int32_t v  = ((int32_t)rv * 5) / 4;                      /* 1.25 mV / LSB */
    int32_t ua = ((int32_t)(int16_t)rs * 2500) / SHUNT_MOHM; /* 2.5 uV / LSB */
    *v_mv = scale_permille(v - V_OFFSET_MV, V_GAIN_PERMILLE);
    *i_ua = scale_permille(ua - I_OFFSET_UA, I_GAIN_PERMILLE);
    return 0;
}

/* ====================================================================== */
/*  YAZI TİPİ, ÇERÇEVE TAMPONU, BİÇİMLENDİRME (donanımdan bağımsız)       */
/* ====================================================================== */
typedef struct { char c; uint8_t g[5]; } glyph_t;

static const glyph_t font[] = {
    {' ', {0x00,0x00,0x00,0x00,0x00}}, {'!', {0x00,0x00,0x5F,0x00,0x00}},
    {'%', {0x23,0x13,0x08,0x64,0x62}}, {'-', {0x08,0x08,0x08,0x08,0x08}},
    {'.', {0x00,0x60,0x60,0x00,0x00}}, {'?', {0x02,0x01,0x51,0x09,0x06}},
    {'0', {0x3E,0x51,0x49,0x45,0x3E}}, {'1', {0x00,0x42,0x7F,0x40,0x00}},
    {'2', {0x42,0x61,0x51,0x49,0x46}}, {'3', {0x21,0x41,0x45,0x4B,0x31}},
    {'4', {0x18,0x14,0x12,0x7F,0x10}}, {'5', {0x27,0x45,0x45,0x45,0x39}},
    {'6', {0x3C,0x4A,0x49,0x49,0x30}}, {'7', {0x01,0x71,0x09,0x05,0x03}},
    {'8', {0x36,0x49,0x49,0x49,0x36}}, {'9', {0x06,0x49,0x49,0x29,0x1E}},
    {'A', {0x7E,0x11,0x11,0x11,0x7E}}, {'B', {0x7F,0x49,0x49,0x49,0x36}},
    {'C', {0x3E,0x41,0x41,0x41,0x22}}, {'D', {0x7F,0x41,0x41,0x22,0x1C}},
    {'E', {0x7F,0x49,0x49,0x49,0x41}}, {'F', {0x7F,0x09,0x09,0x09,0x01}},
    {'I', {0x00,0x41,0x7F,0x41,0x00}}, {'K', {0x7F,0x08,0x14,0x22,0x41}},
    {'L', {0x7F,0x40,0x40,0x40,0x40}}, {'N', {0x7F,0x04,0x08,0x10,0x7F}},
    {'O', {0x3E,0x41,0x41,0x41,0x3E}}, {'P', {0x7F,0x09,0x09,0x09,0x06}},
    {'R', {0x7F,0x09,0x19,0x29,0x46}}, {'S', {0x46,0x49,0x49,0x49,0x31}},
    {'T', {0x01,0x01,0x7F,0x01,0x01}}, {'V', {0x1F,0x20,0x40,0x20,0x1F}},
    {'m', {0x7C,0x04,0x18,0x04,0x78}},
};

static const uint8_t *glyph(char c)
{
    for (unsigned i = 0; i < sizeof(font) / sizeof(font[0]); i++) {
        if (font[i].c == c) { return font[i].g; }
    }
    return font[0].g;                                 /* bilinmeyen karakter: boşluk */
}

static uint8_t fb[4][128];                            /* 128x32: 4 sayfa x 128 sütun */

__attribute__((optimize("no-tree-loop-distribute-patterns")))
static void fb_clear(void)
{
    for (int p = 0; p < 4; p++) {
        for (int x = 0; x < 128; x++) { fb[p][x] = 0; }
    }
}

static void fb_px(int x, int y)
{
    if (x < 0 || x >= 128 || y < 0 || y >= 32) { return; }
    fb[y >> 3][x] |= (uint8_t)(1u << (y & 7));
}

static void fb_char(int x, int y, char c, int s)
{
    const uint8_t *g = glyph(c);
    for (int col = 0; col < 5; col++) {
        for (int row = 0; row < 7; row++) {
            if (g[col] & (1u << row)) {
                for (int dx = 0; dx < s; dx++) {
                    for (int dy = 0; dy < s; dy++) {
                        fb_px(x + col * s + dx, y + row * s + dy);
                    }
                }
            }
        }
    }
}

static void fb_text(int x, int y, const char *t, int s)
{
    while (*t) { fb_char(x, y, *t++, s); x += 6 * s; }
}

/* ---- Sayı biçimlendirme: hepsi b'ye yazar, sonuna 0 koyar, bitiş işaretçisini döndürür ---- */
static char *put_u(char *p, uint32_t v, int digits)
{
    char tmp[10];
    int n = 0;
    do { tmp[n++] = (char)('0' + v % 10u); v /= 10u; } while (v || n < digits);
    while (n) { *p++ = tmp[--n]; }
    return p;
}

static char *put_str(char *p, const char *s)
{
    while (*s) { *p++ = *s++; }
    return p;
}

/* "5.012" biçimi: v_milli = binde bir birim (mV -> V, mA -> A) */
static char *put_milli(char *p, uint32_t v_milli)
{
    p = put_u(p, v_milli / 1000u, 1);
    *p++ = '.';
    return put_u(p, v_milli % 1000u, 3);
}

/* Ölçülen gerilim: 1 V altında "850 mV", üstünde "5.012 V" */
static void fmt_volt(char *b, int32_t mv)
{
    if (mv < 0) { mv = 0; }
    if (mv < 1000) {
        b = put_u(b, (uint32_t)mv, 1);
        b = put_str(b, " mV");
    } else {
        b = put_milli(b, (uint32_t)mv);
        b = put_str(b, " V");
    }
    *b = 0;
}

/* Ölçülen akım: 1 A altında "-220.4 mA", üstünde "1.250 A" */
static void fmt_curr(char *b, int32_t ua)
{
    int neg = (ua < 0);
    uint32_t a = (uint32_t)(neg ? -ua : ua);
    uint32_t d = (a + 50u) / 100u;                    /* 0.1 mA birimi */
    if (d < 10000u) {
        if (neg && d) { *b++ = '-'; }
        b = put_u(b, d / 10u, 1);
        *b++ = '.';
        b = put_u(b, d % 10u, 1);
        b = put_str(b, " mA");
    } else {
        uint32_t ma = (a + 500u) / 1000u;
        if (neg) { *b++ = '-'; }
        b = put_milli(b, ma);
        b = put_str(b, " A");
    }
    *b = 0;
}

/* Hedef değerler: her zaman "VS 5.000 V" ve "CS 0.300 A" */
static void fmt_vs(char *b, int32_t mv)
{
    b = put_str(b, "VS ");
    b = put_milli(b, (uint32_t)(mv < 0 ? 0 : mv));
    b = put_str(b, " V");
    *b = 0;
}

static void fmt_cs(char *b, int32_t ma)
{
    b = put_str(b, "CS ");
    b = put_milli(b, (uint32_t)(ma < 0 ? 0 : ma));
    b = put_str(b, " A");
    *b = 0;
}

enum { SHOW_NONE = 0, SHOW_VS, SHOW_CS };

/* Ekranı hazırlar. show: hangi hedef değer gösterilsin (1. satırda), target:
   o değerin kendisi (VS için mV, CS için mA). cc = 1 ise 1. satır "CC" ile başlar. */
static void compose(int fault, int32_t v_mv, int32_t i_ua, int show, int32_t target, int cc)
{
    char b[16];
    fb_clear();
    if (fault) {
        const char *why = "I2C ERR";
        if (fault == FAULT_INA) { why = "INA ?"; }
        if (fault == FAULT_OCP) { why = "OCP"; }
        if (fault == FAULT_OVP) { why = "OVP"; }
        fb_text(1, 1, "STOP", 2);
        fb_text(1, 17, why, 2);
        return;
    }
    if (show == SHOW_VS)      { fmt_vs(b, target); }
    else if (show == SHOW_CS) { fmt_cs(b, target); }
    else if (cc)              { b[0] = 'C'; b[1] = 'C'; b[2] = ' '; fmt_volt(b + 3, v_mv); }
    else                      { fmt_volt(b, v_mv); }
    fb_text(1, 1, b, 2);
    fmt_curr(b, i_ua);
    fb_text(1, 17, b, 2);
}

/* ====================================================================== */
/*  SSD1306 128x32 (I2C)                                                  */
/* ====================================================================== */
static uint8_t oled_addr = 0x3Cu;                     /* 0x3C ya da 0x3D */

__attribute__((optimize("no-tree-loop-distribute-patterns")))
static int oled_cmds(const uint8_t *c, uint32_t n)
{
    uint8_t b[32];
    if (n > 31u) { return -1; }
    b[0] = 0x00;                                      /* komut */
    for (uint32_t i = 0; i < n; i++) { b[i + 1] = c[i]; }
    return i2c_write(oled_addr, b, n + 1u);
}

static int oled_init(void)
{
    static const uint8_t seq[] = {
        0xAE, 0xD5, 0x80, 0xA8, 0x1F, 0xD3, 0x00, 0x40, 0x8D, 0x14,
        0x20, 0x00,
#if OLED_FLIP
        0xA0, 0xC0,
#else
        0xA1, 0xC8,
#endif
        0xDA, 0x02, 0x81, 0x8F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF
    };
    return oled_cmds(seq, sizeof(seq));
}

/* Çerçeve 32 parçada gönderilir; her çağrıda bir parça (kontrol döngüsünü bloklamaz) */
static int frame_idx = -1;                            /* -1 = boşta */

static void oled_start_frame(void)
{
    static const uint8_t win[] = { 0x21, 0, 127, 0x22, 0, 3 };
    if (frame_idx >= 0) { return; }
    if (oled_cmds(win, sizeof(win)) == 0) { frame_idx = 0; }
}

__attribute__((optimize("no-tree-loop-distribute-patterns")))
static void oled_pump(void)
{
    uint8_t b[17];
    if (frame_idx < 0) { return; }
    const uint8_t *src = &fb[0][0] + frame_idx * 16;
    b[0] = 0x40;                                      /* veri */
    for (int i = 0; i < 16; i++) { b[i + 1] = src[i]; }
    if (i2c_write(oled_addr, b, 17) != 0) { frame_idx = -1; return; }
    if (++frame_idx >= 32) { frame_idx = -1; }
}

/* ====================================================================== */
/*  İSTEĞE BAĞLI: I2C TARAMASI (I2C_SCAN 1)                               */
/* ====================================================================== */
#if I2C_SCAN
static int i2c_probe(uint8_t addr)
{
    uint32_t t = I2C_TMO;
    while (I2C1->SR2 & I2C_SR2_BUSY) {
        if (--t == 0u) { i2c_reset(); return -2; }
    }
    I2C1->CR1 |= I2C_CR1_START;
    if (i2c_wait(I2C_SR1_SB))   { i2c_reset(); return -1; }
    I2C1->DR = (uint8_t)(addr << 1);
    if (i2c_wait(I2C_SR1_ADDR)) { i2c_reset(); return -1; }
    (void)I2C1->SR2;
    I2C1->CR1 |= I2C_CR1_STOP;
    (void)i2c_wait_stop_done();
    return 0;
}

static char *put_hex(char *p, uint32_t v, int digits)
{
    for (int i = digits - 1; i >= 0; i--) {
        uint32_t d = (v >> (4 * i)) & 0xFu;
        *p++ = (char)(d < 10u ? '0' + d : 'A' + (d - 10u));
    }
    return p;
}

/* 1. satır: bulunan adresler (en çok 3), 2. satır: INA226 kimliği (doğrusu 5449) */
static void i2c_scan_main(void)
{
    int ok = (oled_init() == 0);
    if (!ok) { oled_addr = 0x3Du; ok = (oled_init() == 0); }

    uint8_t found[8];
    int n = 0;
    for (uint8_t a = 0x08; a < 0x78; a++) {
        if (i2c_probe(a) == 0 && n < 8) { found[n++] = a; }
    }
    uint16_t id = 0;
    int r = i2c_read16(INA_ADDR, 0xFE, &id);

    char l1[16], l2[16];
    char *p = l1;
    for (int i = 0; i < n && i < 3; i++) { p = put_hex(p, found[i], 2); *p++ = ' '; }
    if (n == 0) { p = put_str(p, "NONE"); }
    *p = 0;
    p = put_str(l2, "ID ");
    if (r == 0) { p = put_hex(p, id, 4); } else { p = put_str(p, "ERR"); }
    *p = 0;

    uint32_t last = now();
    for (;;) {
        uint32_t t = now();
        if (ok) {
            if (frame_idx < 0 && (t - last) >= 500u) {
                last = t;
                GPIOC->ODR ^= GPIO_ODR_ODR13;
                fb_clear();
                fb_text(1, 1, l1, 2);
                fb_text(1, 17, l2, 2);
                oled_start_frame();
            }
            oled_pump();
        }
    }
}
#endif

/* ====================================================================== */
/*  DURUM DEĞİŞKENLERİ                                                    */
/* ====================================================================== */
static int     fault;                 /* FAULT_xxx */
static int     pwm_on;
static int32_t meas_v_mv, meas_i_ua;  /* son ölçüm (kalibre) */
static int32_t disp_v_acc, disp_i_acc;/* ekran süzgeci, değerin 16 katı */
static int32_t vs_mv;                 /* VS: gerilim hedefi */
static int32_t cs_ma = CS_DEFAULT_MA; /* CS: akım sınırı */
static int32_t vref_mv;               /* VS'e rampayla yaklaşan referans */
static int32_t duty_q16;              /* integratör durumu (CCR x 65536) */
static int     cc_on;                 /* 1 = şu an akım sınırı etkin */
static int     edit_cs;               /* 0 = encoder VS'i, 1 = CS'i değiştirir */
static uint32_t t_ui;                 /* son encoder/buton etkinliği (ms) */

static void fault_stop(int f)
{
    fault = f;
    TIM1->CCR1 = 0;
    TIM1->BDTR &= ~TIM_BDTR_MOE;                      /* iki çıkış da düşük */
}

/* ====================================================================== */
/*  KULLANICI ARAYÜZÜ: encoder ve buton                                   */
/* ====================================================================== */
static void ui_update(uint32_t t)
{
    static int btn_prev = 1;
    static uint32_t last_btn;
    int changed = 0;

    if (edit_cs) { cs_ma = enc_update(cs_ma, ENC_STEP_CS_MA, CS_MAX_MA, &changed); }
    else         { vs_mv = enc_update(vs_mv, ENC_STEP_VS_MV, VS_MAX_MV, &changed); }
    if (changed) { t_ui = t; }

    if ((t - last_btn) >= 20u) {                      /* buton: 20 ms'de bir yokla */
        last_btn = t;
        int btn = (GPIOB->IDR & GPIO_IDR_IDR0) ? 1 : 0;
        if (!btn && btn_prev) { edit_cs = !edit_cs; t_ui = t; }
        btn_prev = btn;
    }
}

/* ====================================================================== */
/*  KONTROL ADIMI                                                         */
/* ====================================================================== */
/* INA226'yı okur, korumaları denetler, duty'yi günceller. Okuma hatasında -1. */
static int control_step(void)
{
    static int ocp_cnt, ovp_cnt;

    if (ina_measure(&meas_v_mv, &meas_i_ua)) { return -1; }

    /* koruma */
    int32_t ai = (meas_i_ua < 0) ? -meas_i_ua : meas_i_ua;
    ocp_cnt = (ai > (int32_t)OCP_MA * 1000) ? ocp_cnt + 1 : 0;
    ovp_cnt = (meas_v_mv > OVP_MV)          ? ovp_cnt + 1 : 0;
    if (ocp_cnt >= TRIP_COUNT)      { fault_stop(FAULT_OCP); }
    else if (ovp_cnt >= TRIP_COUNT) { fault_stop(FAULT_OVP); }

    /* ekran süzgeci */
    disp_v_acc += meas_v_mv - disp_v_acc / 16;
    disp_i_acc += meas_i_ua - disp_i_acc / 16;

    if (fault != FAULT_NONE || !pwm_on) { return 0; }

    /* referans VS'e yumuşak yaklaşır */
    int32_t step = (int32_t)((VS_SLEW_MV_S * LOOP_MS) / 1000u);
    if (vref_mv < vs_mv)      { vref_mv += step; if (vref_mv > vs_mv) { vref_mv = vs_mv; } }
    else if (vref_mv > vs_mv) { vref_mv -= step; if (vref_mv < vs_mv) { vref_mv = vs_mv; } }

    /* CV/CC seçici: gerilim ve akım hatalarından küçük olan duty'yi sürer */
    int32_t inc_v = KI_V_Q16 * (vref_mv - meas_v_mv);
    int32_t inc_i = KI_I_Q16 * (cs_ma - meas_i_ua / 1000);
    cc_on = (inc_i < inc_v);
    duty_q16 += cc_on ? inc_i : inc_v;
    if (duty_q16 < 0)            { duty_q16 = 0; }
    if (duty_q16 > DUTY_MAX_Q16) { duty_q16 = DUTY_MAX_Q16; }
    TIM1->CCR1 = (uint32_t)duty_q16 >> 16;
    return 0;
}

/* ====================================================================== */
/*  ANA PROGRAM                                                           */
/* ====================================================================== */
int main(void)
{
    clock_72mhz();
    time_init();
    gpio_init();
    tim1_init();
    enc_init();
    {   /* modüllerin açılması için 100 ms bekle */
        uint32_t t0 = now();
        while ((now() - t0) < 100u) { }
    }
    i2c_init();
#if I2C_SCAN
    i2c_scan_main();
#endif

    int oled_ok = (oled_init() == 0);
    if (ina_init() != 0) { fault = FAULT_INA; }

    uint32_t t_boot = now();
    uint32_t last_ctl = t_boot, last_led = t_boot, last_frame = t_boot;
    int ina_fail = 0;
    t_ui = t_boot - 10000u;                           /* açılışta hedef değer gösterilmesin */

    for (;;) {
        uint32_t t = now();

        /* PWM, bekleme bitince ve hata yoksa duty 0'dan başlar */
        if (!pwm_on && fault == FAULT_NONE && (t - t_boot) >= BOOT_DELAY_MS) {
            TIM1->CCR1 = 0;
            TIM1->CR1 |= TIM_CR1_CEN;
            TIM1->BDTR |= TIM_BDTR_MOE;
            pwm_on = 1;
        }

        if (fault == FAULT_NONE) { ui_update(t); }

        /* kontrol adımı, ardından ekrandan bir parça */
        if ((t - last_ctl) >= LOOP_MS && fault != FAULT_INA) {
            last_ctl = t;
            if (control_step() == 0) { ina_fail = 0; }
            else if (++ina_fail >= INA_FAIL_COUNT) { fault_stop(FAULT_I2C); }
            if (oled_ok) { oled_pump(); }
        }

        /* ekran: 250 ms'de bir yeni kare */
        if (oled_ok && frame_idx < 0 && (t - last_frame) >= 250u) {
            last_frame = t;
            int show = ((t - t_ui) < UI_SHOW_MS) ? (edit_cs ? SHOW_CS : SHOW_VS) : SHOW_NONE;
            compose(fault, disp_v_acc / 16, disp_i_acc / 16, show,
                    edit_cs ? cs_ma : vs_mv, cc_on);
            oled_start_frame();
        }

        /* LED: normalde 500 ms, hatada 100 ms */
        if ((t - last_led) >= (fault ? 100u : 500u)) {
            last_led = t;
            GPIOC->ODR ^= GPIO_ODR_ODR13;
        }
    }
}
