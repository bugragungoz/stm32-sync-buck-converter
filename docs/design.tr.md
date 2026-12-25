# Tasarım notları

[English](design.md)

Parçaların nasıl seçildiği ve hesapların ne söylediği. Bu belgede iki tür bilgi birbirinden ayrı tutulur:

- **Seçilme nedeni**, kart Ekim 2026'da tasarlanırken kaydedilen gerekçedir.
- **Kontrol**, bu belge için yeniden yapılan hesaptır. Hesapların hepsini [`analysis/design_calc.py`](../analysis/design_calc.py) üretir; her girdinin kaynağı dosyada yazar.

## 1. Başlangıç noktası

| | |
|---|---|
| Giriş | 12 V LED güç kaynağı |
| Çıkış | 5 V, önce sabit duty, sonra kapalı çevrim |
| Akım | Hedef 2 A, ilk testler 1 A ve altında |
| Anahtarlama frekansı | 50 kHz |
| Amaç | Dört anahtarlı buck-boost kaynağından önce yarım köprüyü, sürücüyü ve kontrolü denemek |

Hedef bilerek düşük tutuldu. Bazı parçalar hurdadan çıktı ve sınırları bilinmiyor.

## 2. Parça seçimleri

| Parça | Seçilme nedeni | Kontrol |
|---|---|---|
| **Q1, Q2: IRFZ44N** | Elde vardı, 12 V'luk hat için 55 V dayanımı yeterli, iletim direnci düşük. Parçaların kökeni belirsiz olduğu için gecikmeler datasheet'ten alınmadı, ölçüldü | 17,5 mΩ ile 1,11 A'de 23 mW iletim kaybı; soğutucu gerekmiyor |
| **U2: IR2110S** | Elde vardı. İki tarafı da sürüyor; HIN ve LIN girişleri ayrı olduğu için ölü zamanı yazılım belirliyor | 597 ns ölü zamana karşı kanallar arası 10 ns fark |
| **D1: UF4007** | Bootstrap için yeterince hızlı (75 ns; IR notu en fazla 100 ns istiyor). FR107 yavaş kalıyordu, Schottky ise ısındığında kondansatörün yükünü geri kaçırıyor | 12 V tutuyor, 1000 V'luk |
| **C3 + C4: 4,7 µF + 100 nF** | İkisi de elde vardı ve delikli tip. Hızlı darbeyi seramik verir, yükü elektrolitik tutar | 73 nF yeterli, bkz. [5. bölüm](#5-bootstrap-beslemesi) |
| **L1: 60 µH toroid** | Hurdadan çıktı; nüvesi uygun görünüyordu, teli kalındı. Endüktansı önce nüveden hesaplandı, sonra ölçüldü | 0,97 A dalgalanma, bkz. [3. bölüm](#3-bobin) |
| **C7: 1000 µF düşük ESR** | Çıkış dalgalanmasını ESR belirliyor. İki adet 1000 µF ölçüldü, ESR'si düşük olan takıldı | 126 mV yerine 49 mV, bkz. [4. bölüm](#4-çıkış-kondansatörü) |
| **C9 + C10: 100 µF + 100 nF** | 1 A'lik başlangıç için yeterli. Hurda parçanın dalgalanma akımı sınırı bilinmediği için 2 A sonraya bırakıldı | 1 A'de 0,49 A, 2 A'de 0,99 A RMS |
| **R3, R4: 22 Ω** | Eldeki 220 Ω ve 330 Ω dirençler anahtarlamayı çok yavaşlatırdı. Gecikmeleri yeniden ölçmemek için ters paralel kapatma diyodu konmadı | Tepe kapı akımı 0,55 A |
| **R5, R6: 10 kΩ** | Sürücü beslenmezken kapıları düşük tutuyor | |
| **R1, R2: 10 kΩ** | Reset ve programlama sırasında STM32 pinleri boşta kalınca sürücü girişlerini düşük tutuyor | |
| **R9, R10: 330 Ω** | PWM pinlerinde görülen salınımı bastırıyor, sürücü girişlerini koruyor | HIN'e yine 3,19 V ulaşıyor |
| **R7: 0,1 Ω** | Bobin akımını osiloskopta görünür kılacak kadar büyük. Eldeki 5 ve 10 mΩ'luk şöntler 1 A'de en fazla 10 mV verirdi | 1,11 A'de 128 mW |
| **R8: 4,7 kΩ** | Giriş kesilince C7'yi boşaltıyor | Zaman sabiti 4,8 s |
| **INA226** | Akımı üst hattan ölçmek toprağı bozmuyor. Ayrık op-amp, ölçülen hattın üstünde bir besleme isterdi. INA226 36 V'a kadar çalışıyor, içindeki ADC çıkış gerilimini de okuyor | Bu şöntle tam ölçek 0,84 A |
| **STM32F103C6T6** | TIM1, donanımsal ölü zamanlı tamamlayıcı çıkış veriyor | |

C1, C5 ve R8'in değerleri ile 50 kHz seçimi için kayıtlı bir gerekçe yok.

<img src="img/power-stage.jpg" width="560" alt="Kart üzerinde bobin, çıkış kondansatörü ve şönt">

## 3. Bobin

<img src="img/inductor-sketch.jpg" width="560" alt="Hurdadan çıkan bobin ve ölçü çizimi: dış çap 17 mm, iç çap 8,8 mm, yükseklik 9,5 mm, 1,5 mm telden 25 tur">

**O gün.** Nüve 17 × 8,8 × 9,5 mm ve üzerinde 25 tur var. Geometriden 56,6 µH hesaplandı, LCR-T4 0,06 mH ölçtü. En yüksek akımın %40'ına kadar dalgalanma kabul edilebilir sayıldı.

**Kontrol.** Sarı-beyaz demir tozu nüvenin geçirgenliğiyle (µr = 75, renge bakılarak varsayıldı) geometri 59 µH veriyor. 12 V giriş ve 5 V çıkışta dalgalanma:

```math
\Delta I_L=\frac{(V_{in}-V_{out})\,D}{L\,f_{sw}}=\frac{(12-5)\cdot 0{,}417}{60\,\mu\text{H}\cdot 50\,\text{kHz}}=0{,}97\ \text{A}
```

Bu, 2 A'in %49'udur ve %40 ölçütünü aşar; ölçüt 73 µH isterdi. 2 A yükte tepe akım 2,49 A olur.

**Ölçüm.** Farklı ölçeklerle alınan iki görüntüde R7 üzerindeki gerilim 61-65 mV salınıyor. Bu yaklaşık 0,65 A demek. En dıştaki tepelere konan imleçler 80 mV, yani 0,8 A gösteriyor. İkisi de hesabın altında. Farkın nedeni bulunmadı; bobinin yük altındaki endüktansı ve girişin tam değeri ölçülmedi.

![Ölçülen ve hesaplanan bobin akımı dalgalanması](img/chart-inductor-ripple.tr.png)

Bobinin doyma akımı bilinmiyor. Denenen en yüksek yük 1,11 A.

## 4. Çıkış kondansatörü

| Takılan: 1014 µF, 0,05 Ω | Kullanılmayan: 880 µF, 0,13 Ω |
|---|---|
| ![Takılan kondansatörün ölçümü](img/capacitor-fitted.jpg) | ![Kullanılmayan kondansatörün ölçümü](img/capacitor-rejected.jpg) |

**Kontrol.** 50 kHz'de belirleyici olan ESR:

```math
\Delta V_{ESR}=\Delta I_L\cdot ESR=0{,}97\cdot 0{,}05=49\ \text{mV}\qquad
\Delta V_C=\frac{\Delta I_L}{8\,f_{sw}\,C}=2{,}4\ \text{mV}
```

**Ölçüm.** Yaklaşık 40 mV, çıkışın %1'inden az. Diğer kondansatörle dalgalanma 126 mV civarında olurdu.

L1 ile C7'nin rezonansı 645 Hz'dedir.

## 5. Bootstrap beslemesi

Q1'in source ucu anahtarlama düğümünü izler. Bu yüzden kapısının 12 V'un yaklaşık 10 V üstüne sürülmesi gerekir. Bu gerilimi C3 ve C4 taşır; Q2 düğümü toprağa çektiğinde D1 üzerinden yeniden dolarlar.

**Kontrol.** Bir periyotta çekilen yük:

```math
Q=Q_g+\frac{I_{QBS}}{f_{sw}}+Q_{ls}=63+4{,}6+5=72{,}6\ \text{nC}
```

Kondansatöre yaklaşık 11 V ulaşıyor, IR2110 en az 10 V istiyor. Yani 1 V'luk düşüşe yer var ve alt sınır 73 nF çıkıyor. IR'nin DT98-2 notundaki yöntem, ×15 payıyla 373 nF veriyor. Takılı 4,8 µF her periyotta 15 mV düşüyor.

**Ölçüm.** Q1'in kapı-source gerilimi 9,6 V. MOSFET'i açmaya yeter, ama sürücü için önerilen 10 V'un biraz altında. Sürücü beslemesi doğrudan 12 V girişten geldiği için daha düşük bir girişe yer yok.

![Q1'in kapı-source gerilimi, 9,6 V](../measurements/scope/03-q1-vgs-bootstrap.png)

## 6. Ölü zaman

İlk yazılımda 400 ns kullanıldı. Aynı tip MOSFET ile yapılan alt taraf testinde drain geriliminin kapanmada PWM kenarından 640 ns sonra yükselmesini bitirdiği, açılmada ise 300 ns sonra düşmeye başladığı görüldü.

![Alt taraf anahtarlama testi](../measurements/scope/08-mosfet-delay-low-side-test.png)

```math
t_{dead}>t_{off}-t_{on}=640-300=340\ \text{ns}
```

Alt sınırın iki katına yakın olan 600 ns seçildi. Zamanlayıcı bunu 13,9 ns'lik 43 adımla, yani 597 ns olarak verir ve 257 ns pay kalır. Bedeli duty'dir: iki boşluk 20 µs'lik periyodun %6'sını alır, 1 A'de gövde diyodu yaklaşık 78 mW ekler.

![Sürücü girişlerinde ölü zaman, 600 ns](../measurements/scope/01-dead-time-600ns.png)

Bunun çıkışta da bir sonucu var. Yük altında boşluk üst darbeden eksilir, bu yüzden 5 V için duty 0,417 değil yaklaşık 0,447 olmalıdır. Yazılımdaki %50 sınırıyla 12 V girişten 5,64 V'un üstüne çıkılamaz. 11 Ω yükte çıkış 5,26 V'ta kaldı.

## 7. Baskı devre

<img src="img/pcb-copper.svg" alt="Bakır katmanı, alttan görünüş">

- Tek yüzlü olduğu için evde basılabiliyor. Pertinaks yerine baskı devre seçildi, çünkü parça değiştirmek daha kolay.
- Bobin akımını taşıyan yol 2 mm genişliğinde. 12 V hattı en geniş yerinde 1 mm, sinyal yolları 0,8 mm.
- Kalan bakırın tamamı toprak.
- C5, C6 ve C10'un toprağı ayrı bir adada. Bir atlama teli bu adayı ana toprağa bağlar. Tel [yerleşimde](img/pcb-layout.svg) kırmızı çizgi olarak, kartta ise D1'in yanında görünür.
- IR2110S 16 bacaklı SOIC kılıfta ve [evde yapılan bir adaptörün](../hardware/ir2110s-adapter) üzerinde.

## 8. Akım ve gerilim ölçümü

R7, bobin ile çıkış kondansatörü arasındadır. Oraya bobin akımını osiloskopta görmek için kondu, sonra INA226 için de kullanıldı. Kararlı durumda ortalama bobin akımı yük akımına eşittir; bu yüzden ortalaması alınan okuma yük akımını verir.

<img src="img/ina226-filter.jpg" width="420" alt="Film kondansatörü ve iki 10 Ω direnciyle INA226 modülü">

**Filtre.** İlk hâlinde iki 10 Ω direnç ve 0,1 µF vardı. Kesim frekansı 80 kHz, yani anahtarlama frekansının üstündeydi ve 50 kHz'lik dalgalanmanın %85'i geçiyordu. 1,427 µF film kondansatör kesimi 5,6 kHz'e indirdi, geriye %11 kaldı. Kondansatör doğrudan modülün padlerine lehimli, ölçüm kabloları birbirine sarılı.

![Ölçüm filtresinin yanıtı](img/chart-sense-filter.tr.png)

**Kalibrasyon.** Büyük kondansatör okumalardaki sapmayı gidermedi, demek ki neden dalgalanma değildi. Gerilim %5,14 yüksek, akım %13,3 düşük okunuyordu; nedeni henüz bilinmiyor. Yazılım bunları 0,951 ve 1,153 katsayılarıyla düzeltiyor. Seri bağlı ampermetre R7 için 0,098 Ω verdi, parça test cihazı 0,11 Ω göstermişti.

![INA226 akımı ve multimetre](img/chart-current-calibration.tr.png)

Buradaki multimetre akımı R7 üzerindeki gerilimden hesaplandı. Bu yüzden grafik 0,098 Ω değerini ayrıca doğrulamaz.

## 9. Kontrol

```mermaid
flowchart LR
    VS["Gerilim ayarı<br>2 V/s rampa"] --> EV(("−")) --> KV["× Kv"] --> MIN{"küçük olan"}
    CS["Akım sınırı"] --> EI(("−")) --> KI["× Ki"] --> MIN
    MIN --> INT["İntegratör<br>duty %0-50"] --> PWM["TIM1<br>50 kHz"] --> STAGE["Güç katı"]
    STAGE --> INA["INA226<br>2 ms'de bir"]
    INA -- Vout --> EV
    INA -- Iout --> EI
```

Yazılım 2 ms'de bir INA226'yı okur, gerilim ve akım hatalarını duty adımına çevirir ve küçük olanı tek bir integratöre ekler. Yük sınırdan az akım çekiyorsa gerilim hatası, çekmiyorsa akım hatası belirleyici olur. İntegratör tek olduğu için geçişte sıçrama olmaz.

**Gerilim çevrimi.** Kazanç, 645 Hz'lik rezonansın on kattan fazla altında kalan 30 Hz kesim frekansına göre ayarlandı:

```math
k=2\pi f_c T_s=2\pi\cdot 30\cdot 0{,}002=0{,}377
```

**Kontrol.** Çevrim 500 Hz ile örnekleniyor ve filtrenin salınımı birkaç milisaniyede sönüyor; bu yüzden güç katı sabit kazanç olarak ele alındı. Bir örnek gecikmeyle kutupların yarıçapı 0,61 oluyor ve çevrimin salınıma girmesi için kazancın 2,65 kat artması gerekiyor. Kazanç giriş gerilimiyle orantılı olduğundan düşük girişte kesim frekansı da düşer. Bu basitleştirilmiş bir modeldir, yük adımı tepkisi ölçülmedi.

**Akım çevrimi.** Şöntten kondansatör akımı da geçiyor ve bu, benzetimde tam kazançla salınıma yol açtı. Kazanç 0,2 katına indirildi; 7,6 Ω'luk tasarım yüküyle çarpılınca yazılımdaki 1,52 katsayısı çıkıyor.

**Çözünürlük.** Zamanlayıcının bir adımı çıkışta 8,3 mV'tur.

**Yumuşak başlatma.** Ayar değeri 2 V/s ile yükselir, C7'nin dolması yalnızca 2 mA kadar akım ister.

## 10. Hesap ve ölçüm

| Büyüklük | Hesap | Ölçüm |
|---|---|---|
| Endüktans | 56,6 µH, nüveden | 0,06 mH |
| Bobin akımı dalgalanması | 0,97 A | 0,65-0,8 A |
| Çıkış dalgalanması | 49 mV | yaklaşık 40 mV |
| Ölü zaman | 597 ns | 600 ns |
| Q1 kapı-source gerilimi | yaklaşık 11 V | 9,6 V |
| Şönt | 0,1 Ω, üzerinde yazan | 0,098 Ω |
| %50 sınırında çıkış | 5,64 V, ideal | 11 Ω yükte 5,26 V |
| Verim | değer verilmiyor | ölçülmedi |

5 V ve 1,11 A'de, bobin hariç kayıp tahmini:

| Kaynak | mW |
|---|---|
| R7 şöntü | 128 |
| Ters toparlanma ve çıkış kapasitesi | 105 |
| Ölü zamanda gövde diyodu | 86 |
| Kapı sürme | 76 |
| Anahtarlama örtüşmesi | 35-82 |
| MOSFET iletimi | 23 |
| **Toplam** | **453-499** |

Bunlar datasheet değerleriyle yapılmış bir tahmindir, ölçüm değildir. Yine de önce nereye bakılacağını gösterir: şöntteki kayıp, iki MOSFET'in iletim kaybından fazladır.

## 11. Henüz açık olanlar

- Verim ile MOSFET, bobin ve şönt sıcaklığı
- Yük adımı ve yumuşak başlatma dalga şekilleri
- Donanımsal aşırı akım ve aşırı gerilim koruması. Yazılım sınırları milisaniyeler içinde tepki veriyor
- Bobinin doyma akımı ve 2 A'de çalışma
- Yük altında giriş gerilimi
- 14-96 mV sapan altı gerilim noktası
- INA226 kazanç hatalarının nedeni

## Kaynaklar

- International Rectifier, *IR2110/IR2113 High and Low Side Driver*, PD60147
- International Rectifier, *IRFZ44N HEXFET Power MOSFET*. Buradaki değerler AUIRFZ44N belgesinden, PD-96378
- International Rectifier, *DT98-2: Bootstrap Component Selection for Control ICs*
- Texas Instruments, *INA226 High-Side or Low-Side Measurement, Bi-Directional Current and Power Monitor*
- STMicroelectronics, *RM0008*, TIM1 ölü zaman üreteci
