<h1 align="center">stm32-sync-buck-converter</h1>
<p align="center"><b>STM32F103 ile sabit gerilim ve sabit akım kontrollü senkron buck dönüştürücü.</b></p>
<p align="center">
  <a href="README.md">English</a> |
  <b>Türkçe</b>
</p>

![Dizilmiş kart](docs/photo-board.jpg)

> [!WARNING]
> Kartta donanımsal aşırı akım ve aşırı gerilim koruması yok. Sınırlar yazılımda ve milisaniyeler içinde tepki veriyor; sert bir kısa devre MOSFET'leri yakabilir. Verim ve sıcaklık ölçülmedi.

İki IRFZ44N MOSFET ve IR2110S sürücüyle kurulmuş, 12 V girişli bir test kartı. STM32, çıkış gerilimini ve akımını INA226'dan okuyup duty'yi 2 ms'de bir ayarlar. Gerilim ve akım sınırı encoder ile seçilir, ölçümler küçük bir OLED ekranda görünür.

## Özellikler

| | |
|---|---|
| Giriş | 12 V |
| Çıkış | 0-6 V arası ayarlanır. Duty %50 ile sınırlı olduğu için 11 Ω yükte yaklaşık 5,3 V'a ulaşır |
| Denenen akım | Kapalı çevrimde 0,63 A, açık çevrimde yaklaşık 1,1 A |
| Akım sınırı | 0-600 mA, açılışta 300 mA |
| Anahtarlama | 50 kHz, 597 ns ölü zaman |
| Kontrol | Tek integratör; gerilim ve akım hatalarından küçük olanı kullanır. Kesim frekansı yaklaşık 30 Hz |
| Yumuşak başlatma | 2 V/s |
| Yazılım koruması | 700 mA, 7 V ya da INA226 ile bağlantının kopması; yeniden başlatmak için reset gerekir |
| Kart | 100 × 50 mm, tek yüzlü, evde basıldı |

## Şema

![Güç katının şeması](docs/schematic.png)

Sürücü beslemesi doğrudan 12 V girişten gelir. R7, bobin ile çıkış kondansatörü arasındadır.

## Bağlantılar

Mikrodenetleyici, INA226, OLED ve encoder breadboard üzerindedir; KiCad şemasında yer almaz.

| STM32 pini | Bağlandığı yer |
|---|---|
| PA8 | J3, üst MOSFET girişi |
| PB13 | J2, alt MOSFET girişi |
| 3,3 V, GND | J1, J8 |
| PA0, PA1 | Encoder A, B |
| PB0 | Encoder butonu, GND'ye |
| PB6, PB7 | INA226 (adres 0x44) ve SSD1306 128×32 OLED için SCL, SDA |

INA226 girişleri R7'nin iki ucuna 10 Ω'luk iki dirençle bağlanır; IN+ ile IN− arasında 1,4 µF film kondansatör vardır ([fotoğraf](docs/photo-ina226-filter.jpg)). VBUS, VOUT'a gider. IN+ bobin tarafındadır.

![Kapalı çevrim düzeneği](docs/photo-closed-loop-setup.jpg)

## Sonuçlar

Sabit gerilim, çıkışta multimetre okuması:

| Yük | Ayar | Ölçülen | Akım |
|---|---|---|---|
| yok | 5,000 V | 5,001 V | |
| 11 Ω | 5,000 V | 4,994 V | 448 mA |
| 11 Ω | 3,200 V | 3,196 V | 287 mA |
| 11 Ω | 1,000 V | 0,999 V | 90 mA |
| 7,6 Ω | 5,000 V | 4,992 V | 631 mA |
| 7,6 Ω | 2,100 V | 2,096 V | 257 mA |

5 V'a kadar yük altında alınan 23 noktanın 17'sinde fark 8 mV'u geçmiyor. Diğer altısında fark 14 ile 96 mV arasında ve bu ölçümler tekrarlanmadı. Hepsi [CSV dosyasında](measurements/cv-closed-loop.csv).

Sabit akım, 11 Ω yük: 300 mA ayarında çıkış 3,36 V'ta, 390 mA ayarında 4,36 V'ta durdu. Bu değerler INA226'dan okundu.

Açık çevrimde çıkış, yüksüz 5,149 V'tan 22 Ω yükte 4,988 V'a düştü.

| Ölü zaman, 600 ns | Üst MOSFET kapı gerilimi, 9,6 V |
|---|---|
| ![İki sürücü girişi arasındaki ölü zaman](measurements/scope/01-dead-time-600ns.png) | ![Üst MOSFET'in kapı-kaynak gerilimi](measurements/scope/03-q1-vgs-bootstrap.png) |

Diğer görüntüler [measurements](measurements/README.md) klasöründe.

## Kurulum

1. `hardware/buck-test.kicad_pro` dosyasını KiCad 10 ile aç. Malzemeler [bom.csv](hardware/bom.csv) içinde.
2. `hardware/print/toner-transfer-4up-a4.pdf` dosyasını %100 ölçekle yazdır. Aynalanmış hâldedir ve dört kopya içerir. Bir atlama teli gerekir: C5, C6 ve C10'un toprak ucu ayrı bir bakır adada kalır ve ana toprağa bağlanmalıdır.
3. `hardware/ir2110s-adapter` içindeki sürücü adaptörünü de bas. IR2110S 16 bacaklı SOIC kılıftadır ve bacak dizilimi 14 bacaklı DIP sürümüyle aynı değildir.
4. Yazılımı `arm-none-eabi-gcc` ve ST'nin [cmsis-device-f1](https://github.com/STMicroelectronics/cmsis-device-f1) ile [cmsis-core](https://github.com/STMicroelectronics/cmsis-core) dosyalarıyla derle:

   ```
   cd firmware
   make FW=closed-loop CMSIS_DEVICE=yol/cmsis-device-f1 CMSIS_CORE=yol/cmsis-core
   ```

   Makefile yalnızca derleme için denendi; karttaki yazılım STM32CubeIDE ile derlendi.
5. Önce `FW=open-loop` ile, yüksüz ve akım sınırlı bir kaynakla başla. Devam etmeden önce J2 ve J3'te ölü zamanı kontrol et.
6. Kapalı çevrim için `main.c` başındaki `SHUNT_MOHM`, `V_GAIN_PERMILLE` ve `I_GAIN_PERMILLE` değerlerini kendi parçalarına göre ayarla.

| Aşındırılmış bakır | Lehimli yüz |
|---|---|
| ![Aşındırma sonrası bakır yüz](docs/photo-etched-copper.jpg) | ![Bitmiş kartın lehim yüzü](docs/photo-solder-side.jpg) |

## Nasıl yapıldı

KiCad'de çizildi, toner transferiyle evde basıldı. Bobin, 60 µH ölçülen hurda bir toroid. Yazılım Claude ile yazıldı ve kart üzerinde ayarlandı. Bu kart, dört anahtarlı bir buck-boost güç kaynağının ilk aşaması.
