<h1 align="center">stm32-sync-buck-converter</h1>
<p align="center"><b>STM32F103 ile sabit gerilim ve sabit akım denetimli senkron buck dönüştürücü.</b></p>
<p align="center">
  <a href="README.md">English</a> |
  <b>Türkçe</b>
</p>

> [!IMPORTANT]
> **Geliştirme aşamasında.** Testler ve ayarlar bitmedi. Verim, sıcaklık ve yük adımı tepkisi henüz ölçülmedi; bu depodaki değerler değişebilir.

![Dizilmiş kart](docs/img/board-top.jpg)

İki IRFZ44N MOSFET ve IR2110S sürücüyle kurulmuş, 12 V girişli bir test kartı. STM32F103, çıkış gerilimini ve akımını 2 ms'de bir INA226'dan okuyup duty'yi ayarlar. Kart, dört anahtarlı buck-boost güç kaynağının ilk aşamasıdır. Şema, tek yüzlü baskı devre ve ölçümler bu depodadır; her parçanın neden seçildiği [tasarım notlarında](docs/design.tr.md) anlatılır.

> [!WARNING]
> Donanımsal aşırı akım ve aşırı gerilim koruması yoktur. Yazılımdaki sınırlar milisaniyeler içinde tepki verir, bu yüzden sert bir kısa devre MOSFET'leri yakabilir.

## Çizimden karta

![Aynı kartın KiCad yerleşimi, toneri, asitlenmiş bakırı, lehim yüzü ve dizilmiş hâli](docs/img/design-to-board.tr.gif)

## Özellikler

| | |
|---|---|
| Giriş | 12 V |
| Çıkış | 0-6 V arası ayarlanır. Duty %50 ile sınırlı olduğu için 11 Ω yükte 5,26 V'a ulaşır |
| Denenen akım | Kapalı çevrimde 0,63 A, açık çevrimde yaklaşık 1,1 A |
| Akım sınırı | 0-600 mA, açılışta 300 mA |
| Anahtarlama | 50 kHz, 597 ns ölü zaman |
| Kontrol | Gerilim ve akım hatası tek integratörü paylaşır, kesim frekansı yaklaşık 30 Hz |
| Yazılım koruması | 700 mA, 7 V ya da INA226 bağlantısının kopması. Yeniden başlatmak için reset gerekir |
| Kart | 100 × 50 mm, tek yüzlü, evde basıldı |

## Nasıl çalışır

![Bir anahtarlama periyodu: akım yolu, kapı sinyalleri, anahtarlama düğümü ve bobin akımı](docs/img/switching-cycle.tr.gif)

Q1 bobini girişe bağlar. Q1 kapalıyken bobin akımı Q2 üzerinden akar. İkisi aynı anda iletime geçmemelidir; bu yüzden her geçişte 597 ns boyunca ikisi de kapalı kalır. Animasyondaki dalga şekilleri hesaplanmıştır.

## Şema

![Güç katının şeması](docs/img/schematic.svg)

R7, bobin ile çıkış kondansatörü arasındadır ve bobin akımını gösterir. Sürücü beslemesi doğrudan 12 V girişten gelir.

## Baskı devre

![Kart yerleşimi, üstten görünüş](docs/img/pcb-layout.svg)

Bütün yollar alt katmandadır. Kısa kırmızı çizgi, C5, C6 ve C10'un toprağını ana toprağa bağlayan atlama telidir.

| Lehim yüzü | Arkadan ışıkla |
|---|---|
| ![Kalaylanmış lehim yüzü](docs/img/solder-side.jpg) | ![Arkasından ışık verilmiş lehim yüzü](docs/img/solder-side-backlit.jpg) |

## Tasarım kararları

| Parça | Asıl neden | Arkasındaki sayı |
|---|---|---|
| IRFZ44N | Elde vardı, 55 V, düşük iletim direnci | 1,11 A'de 23 mW iletim kaybı |
| IR2110S | Üst ve alt girişleri ayrı, ölü zamanı yazılım belirliyor | Kanallar arası 10 ns fark |
| 60 µH toroid | Hurdadan çıktı; değeri önce nüveden hesaplandı, sonra ölçüldü | Hesaplanan dalgalanma 0,97 A |
| 1000 µF düşük ESR | Ölçülen iki parçadan ESR'si düşük olanı | 126 mV yerine 49 mV dalgalanma |
| 4,7 µF + 100 nF bootstrap | Elde vardı, alt sınırın çok üstünde | 73 nF yeterli |
| 0,1 Ω şönt | Bobin akımını osiloskopta görünür kılıyor | 1,11 A'de 128 mW |
| INA226 | Üst hattan ölçüm, ADC'si içinde | 36 V ortak mod |
| 597 ns ölü zaman | Ölçülen MOSFET gecikmelerine göre seçildi | Alt sınır 340 ns |

Hesaplar, o gün kaydedilen gerekçeler ve kartın hesaptan ayrıldığı noktalar [tasarım notlarındadır](docs/design.tr.md).

![Bobin, çıkış kondansatörü ve şönt](docs/img/power-stage.jpg)

## Sonuçlar

### Sabit gerilim

![Çıkış geriliminin ayar değerinden sapması](docs/img/chart-cv-error.tr.png)

| Yük | Ayar | Ölçülen | Akım |
|---|---|---|---|
| yok | 5,000 V | 5,001 V | |
| 11 Ω | 5,000 V | 4,994 V | 448 mA |
| 11 Ω | 1,000 V | 0,999 V | 90 mA |
| 7,6 Ω | 5,000 V | 4,992 V | 631 mA |

5 V'a kadar yük altında alınan 23 noktanın 17'sinde sapma 8 mV'u geçmiyor. Kalan altı nokta 14-96 mV sapıyor ve henüz yeniden ölçülmedi. Hepsi [CSV dosyasındadır](measurements/cv-closed-loop.csv).

### Sabit akım

| Yük | Sınır | R7 gerilimi | R7'den hesaplanan akım | Çıkış |
|---|---|---|---|---|
| 11 Ω | 300 mA | 29,5 mV | 301 mA | 3,36 V |
| 11 Ω | 390 mA | 38,3 mV | 391 mA | 4,36 V |
| 7,6 Ω | 500 mA | 49,1 mV | 501 mA | 3,96 V |

### Bobin akımı

![Ölçülen ve hesaplanan bobin akımı dalgalanması](docs/img/chart-inductor-ripple.tr.png)

Ölçülen dalgalanma yaklaşık 0,65 A, hesaplanan 0,97 A. Aradaki fark [tasarım notlarında](docs/design.tr.md#3-bobin) ele alınıyor.

### Kapı sinyalleri

| Ölü zaman, 600 ns | Üst MOSFET kapı gerilimi, 9,6 V |
|---|---|
| ![Sürücü girişleri arasındaki ölü zaman](measurements/scope/01-dead-time-600ns.png) | ![Üst MOSFET'in kapı-source gerilimi](measurements/scope/03-q1-vgs-bootstrap.png) |

Diğer görüntüler [measurements](measurements/README.md) klasöründedir.

## Test masası

| Kapalı çevrim | Açık çevrim, 5,000 V |
|---|---|
| ![STM32, INA226, OLED ve encoder ile kapalı çevrim düzeneği](docs/img/closed-loop-bench.jpg) | ![Multimetre ve osiloskopla açık çevrim testi](docs/img/open-loop-bench.jpg) |

Mikrodenetleyici, INA226, OLED ve encoder breadboard üzerindedir; KiCad şemasında yer almaz.

| STM32 pini | Bağlandığı yer |
|---|---|
| PA8 | J3, üst MOSFET girişi |
| PB13 | J2, alt MOSFET girişi |
| 3,3 V, GND | J1, J8 |
| PA0, PA1 | Encoder A, B |
| PB0 | Encoder butonu, GND'ye |
| PB6, PB7 | INA226 (adres 0x44) ve SSD1306 128×32 OLED için SCL, SDA |

INA226 girişleri R7'nin iki ucuna 10 Ω'luk iki dirençle bağlanır, aralarında 1,4 µF film kondansatör vardır ([fotoğraf](docs/img/ina226-filter.jpg)). IN+ bobin tarafındadır, VBUS ise VOUT'a gider.

## Sıradaki adımlar

- Verimi ve sıcaklığı ölçmek
- Yük adımını ve yumuşak başlatmayı osiloskopla kaydetmek
- Sapan altı gerilim noktasını yeniden ölçmek
- Donanımsal aşırı akım ve aşırı gerilim koruması eklemek
- Bobinin doyma akımını bulup ardından 2 A'de denemek

## Nasıl yapıldı

KiCad'de çizildi, toner transferiyle evde basıldı. Yazılım Claude ile yazıldı ve kart üzerinde ayarlandı. [Donanım dosyaları](hardware/README.md) ve [yazılım](firmware/README.md) hakkındaki notlar kendi klasörlerindedir.
