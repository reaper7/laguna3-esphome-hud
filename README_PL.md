# Renault Laguna III (X91) 2.0 16V M4R — Kokpit telemetryczny CAN-Bus na ESP32-S3

🌐 **Język:** [🇬🇧 English (README.md)](README.md) | **Polski**

Dedykowany, wysokokontrastowy cyfrowy kokpit samochodowy oraz konsola diagnostyczna CAN-Bus zaprojektowana dla **Renault Laguna III (X91) 2.0 16V M4R** (6-biegowa manualna skrzynia TL4, reflektory halogenowe H7, tylny asystent parkowania UPA). Projekt oparto na **ESPHome** oraz **LVGL 9** dla modułu **Guition JC3248W535C** (pojemnościowy ekran dotykowy IPS 480×320 px), podłączonego bezpośrednio do samochodowej magistrali **CAN-HS 500 kbps** za pomocą zewnętrznego transceivera CAN.

---

## Główne założenia projektowe

* **Zerowe obciążenie magistrali podczas jazdy:** Pasywny nasłuch CAN (`canbus`) dekoduje telemetrię pojazdu w czasie rzeczywistym bez wysyłania ani jednej ramki diagnostycznej w trakcie ruchu pojazdu (`vehicle_speed > 0`).
* **Inteligentna diagnostyka aktywna (wyłącznie na postoju / na biegu wstecznym):**
  * **OBD2 Mode `0x01` (`0x7DF` → `0x7E8`):** Odpytywanie uruchamiane wyłącznie na postoju przy pracującym silniku (`vehicle_speed == 0 && engine_rpm > 300`) oraz podczas wyświetlania ekranu silnika.
  * **Tylny asystent parkowania UPA (`0x74E` → `0x76E`):** Otwiera sesję diagnostyczną (`02 10 C0` z cyklicznym podtrzymaniem) i odpytuje czujniki (`02 21 02`) wyłącznie po potwierdzeniu biegu wstecznego przez co najmniej `1000 ms` (`5 × 200 ms`). Filtruje dalekie echa wykraczające poza realny zasięg wykrywania czujników (`150 cm` środkowe, `80 cm` skrajne narożne).
  * **Odczyt błędów ECU UDS (`0x7E0` → `0x7E8`):** Wykonywany jednorazowo po uruchomieniu oraz po zgaszeniu silnika (`19 02 3B`), wyświetlający okno modalne (`IGNORE ERR` / `CLEAN ERR`), które zamyka się automatycznie po odpaleniu silnika (`engine_rpm > 300`).
* **Dwuetapowe zarządzanie zasilaniem:**
  * **Etap 1 (15 s po zaniku ruchu na magistrali CAN):** Wyłączenie podświetlenia ekranu oraz wstrzymanie renderowania LVGL.
  * **Etap 2 (300 s po zaniku ruchu na magistrali CAN):** Przejście ESP32-S3 w tryb Deep Sleep ze sprzętowym wybudzaniem po pojawieniu się aktywności na linii RX CAN (`GPIO18`).
* **Scentralizowana baza CAN (`laguna_can_dbc.h`):** Wszystkie identyfikatory ramek CAN, mnożniki, przesunięcia oraz maski bitowe zweryfikowane z bazą `canv_v91.04` oraz definicjami sterownika `UPA_CAN_Sound` zostały skompilowane jako bezkosztowe funkcje `inline` w C++.

---

## Sprzęt i podłączenie

* **Moduł wyświetlacza:** Guition **JC3248W535C**
  * **MCU:** ESP32-S3 (Dual-Core 240 MHz, 16 MB Flash, 8 MB OPI PSRAM)
  * **Wyświetlacz:** 3.5" IPS 480×320 px, interfejs QSPI **AXS15231B**
  * **Dotyk:** Pojemnościowy kontroler I2C **AXS15231**
* **Transceiver CAN:** Zewnętrzny transceiver CAN 3.3 V (np. SN65HVD230 / TJA1051T/3) podłączony do pinów `GPIO17` (TX) i `GPIO18` (RX) oraz samochodowej magistrali **High-Speed CAN 500 kbps** (piny 6 i 14 złącza OBD2).

---

### Schemat połączeń (`JC3248W535C` ↔ `Transceiver CAN` ↔ `Złącze OBD2`)

```text
+--------------------------+       +-------------------------+       +-----------------------+
|   Guition JC3248W535C    |       |  3.3V CAN Transceiver   |       |  Laguna III OBD2 Port |
|        (ESP32-S3)        |       | (SN65HVD230 / TJA1051)  |       |   (500 kbps CAN-HS)   |
+--------------------------+       +-------------------------+       +-----------------------+
|                          |       |                         |       |                       |
|  3.3V  ------------------+------>| VCC (3.3V)              |       |                       |
|  GND   ------------------+------>| GND                     |<----->| Pin 4 / 5  (GND)      |
|                          |       |                         |       |                       |
|  GPIO17 (CAN TX) --------+------>| CTX / TXD          CANH |<=====>| Pin 6      (CAN-H)    |
|  GPIO18 (CAN RX) <-------+-------| CRX / RXD          CANL |<=====>| Pin 14     (CAN-L)    |
|                          |       |                         |       |                       |
|  5V / USB-C <------------+-------+-------------------------+-------| Pin 16 (+12V -> 5V*)  |
+--------------------------+       +-------------------------+       +-----------------------+
                                                                      *przetwornica 12V -> 5V DC-DC
```

| Pin JC3248W535C | Pin Transceivera CAN | Złącze OBD2 (J1962) | Uwagi |
| :--- | :--- | :--- | :--- |
| **`3.3V`** | `VCC` / `3V3` | — | Użyj transceivera kompatybilnego z **3.3 V** (`SN65HVD230` lub `TJA1051T/3` z `VIO`). |
| **`GND`** | `GND` | **Pin 4** lub **Pin 5** | Wspólna masa między wyświetlaczem, transceiverem a nadwoziem pojazdu. |
| **`GPIO17`** | `TXD` / `CTX` | — | Linia nadawcza ESP32-S3 TWAI (`tx_pin: GPIO17`). |
| **`GPIO18`** | `RXD` / `CRX` | — | Linia odbiorcza ESP32-S3 TWAI (`rx_pin: GPIO18`, źródło wybudzania z Deep Sleep). |
| — | `CANH` | **Pin 6** | High-Speed CAN High (`500 kbps`) — zalecana skrętka dwużyłowa. |
| — | `CANL` | **Pin 14** | High-Speed CAN Low (`500 kbps`) — zalecana skrętka dwużyłowa. |
| **`5V` (USB-C / JST)** | — | **Pin 16** (`+12V BAT`) | Zasilanie przez przetwornicę obniżającą **12V → 5V DC-DC** (lub z obwodu po zapłonie ACC). |

> **Uwaga dotycząca rezystora terminującego:** Samochodowa magistrala CAN-HS jest już zakończona rezystorami `120 Ω` wewnątrz fabrycznych sterowników ECU. Nie należy zwierać dodatkowego rezystora `120 Ω` na module transceivera CAN, chyba że testujesz układ na biurku poza samochodem.

---

## Obsługa dotykiem i gestami

* **Przesunięcie poziome (`W lewo` / `W prawo`, próg `135 px`):** Płynne przełączanie pomiędzy 4 głównymi ekranami telemetrycznymi:
  1. `Kokpit główny` ↔ 2. `Dynamika jazdy` ↔ 3. `Silnik i OBD2` ↔ 4. `Nadwozie i oświetlenie`
* **Dolny pasek kropek nawigacyjnych:** Wizualny wskaźnik aktywnej strony na dole głównych ekranów (`y: 311`).
* **Interaktywne kafelki i okna wyskakujące:**
  * Dotknięcie kafelka **Paliwo (`FUEL`)** na ekranie głównym przełącza 4 tryby wskazań paliwa i podróży.
  * **Długie przytrzymanie** centralnej **tarczy prędkościomierza** (`center_speed_dial`) na ekranie głównym otwiera konsolę **CAN Sniffer**.
  * Włączenie **biegu wstecznego (`≥ 1000 ms`)** automatycznie wyświetla wyskakujące okno **radaru cofania** na ekranie głównym oraz aktywuje segmenty pod zderzakiem na ekranie nadwozia.

---

## Przegląd ekranów

### 1. Kokpit główny (`main_page`)

![Main Cockpit](doc/cockpit.jpg) ![Nakładka radaru cofania](doc/park_radar.jpg)

Podstawowy ekran jazdy zaprojektowany w wysokokontrastowym ciemnym motywie z adaptacyjną jasnością dzień/noc (`0x5EE`).

| Widżet / Strefa | Źródło CAN | Zakres / Stany | Opis |
| :--- | :--- | :--- | :--- |
| **Obrotomierz analogowo-cyfrowy** | `0x186` | `0 – 7000 RPM` (czerwone pole `≥ 6000`) | Wskazówka analogowa + centralny 7-segmentowy prędkościomierz (`0 – 300 km/h` z `0x354`) + podpowiedź zmiany biegu FreeShift (`0x66A`). |
| **Znak ograniczenia prędkości (`speed_limit_sign`)** | `0x354` (wyliczany) | `50` (`50–59 km/h`), `90` (`90–99 km/h`), ukryty | Okrągły znak `34×34 px` (`border_width: 4`, czcionka `font_sign` 16 px, domyślnie `hidden: true`) wyśrodkowany pod `rpm_meter` i wyrównany dolną krawędzią z dolnym rzędem ikon. Pojawia się automatycznie w zakresach `50–59 km/h` oraz `90–99 km/h`. |
| **Wskaźnik biegu** | `0x186`, `0x354`, `0x212`, `0x35C` | `R`, `N`, `1 – 6` | Obliczany w czasie rzeczywistym ze stosunku obrotów do prędkości dla 6-biegowej skrzyni TL4 oraz sprzętowych czujników luzu i wstecznego. |
| **Łuki gazu i obciążenia silnika** | `0x186` | `0 – 100%` | Zewnętrzne łuki LVGL o grubości `8 px` okalające `rpm_meter` (symetryczne kąty `139–221°` i `319–41°`; `T` = wciśnięcie pedału przyspieszenia, `L` = efektywny moment obrotowy w % względem maksimum 195 Nm). |
| **Ikony oświetlenia zewnętrznego** | `0x5DE` | Wył. / Pozycyjne / Mijania / Drogowe / Przeciwmgielne P+T | Dopasowane do reflektorów **halogenowych H7** (ikona mijania przełącza się na bursztynową ikonę pozycyjnych przy włączonych długich). Obramowanie świateł mijania **pulsuje na zielono co 1 s** podczas jazdy (`speed > 0`) bez włączonych świateł mijania lub drogowych. |
| **Kontrolki stanu** | `0x5DE`, `0x66A`, `0x35C`, `0x66F`, `0x212`, `0x653` | Aktywny / Nieaktywny / Ostrzeżenie | Otwarte drzwi/klapa, stan tempomatu / ogranicznika prędkości, hamulec nożny, elektryczny hamulec postojowy (APB), sprzęgło sprężarki klimatyzacji oraz niezapięte pasy. |
| **Kafelek temperatury zewnętrznej** | `0x534` | `-40 °C do +85 °C` | Podświetla się na niebiesko (`ICE RISK`) przy temperaturze `≤ 3 °C`. |
| **Kafelek temperatury płynu** | `0x5DA` | `-40 °C do +150 °C` | Etykiety stanu: `COLD` (`< 70 °C`), `OK` (`70 – 104 °C`), `HIGH` (`≥ 105 °C`). |
| **Kafelek napięcia akumulatora** | `0x6F8` | `8.0 V – 18.0 V` | Ostrzega przy `< 11.8 V` (`LOW BATT`) lub przeładowaniu (`> 15.4 V` na zimnym / `> 15.0 V` na rozgrzanym silniku). |
| **Wielotrybowy kafelek paliwa** | `0x6FB`, `0x66A` | Dotknij, aby przełączyć 4 tryby | **1. `FUEL`:** Poziom paliwa w zbiorniku (`0 – 66 L`)<br>**2. `INST`:** Spalanie chwilowe (`L/100km` lub `L/h` na postoju z 2-sekundowego okna kroczącego)<br>**3. `AVG`:** Średnie spalanie (`L/100km`)<br>**4. `RANGE`:** Szacowany zasięg (`km`) |
| **Nakładka radaru cofania** | `0x74E` → `0x76E` | `0 – 150 cm` (środek)<br>`0 – 80 cm` (boki) | Inteligentne okno wyskakujące na środku obrotomierza po przytrzymaniu wstecznego `≥ 1000 ms` **oraz** wykryciu przeszkody w realnym zasięgu (`≤ 150 cm` środek / `≤ 80 cm` boki); znika automatycznie, gdy droga jest wolna. Pokazuje najbliższy dystans (`cm`) oraz 4-stopniowe słupki stref (`ROL`, `RIL`, `RIR`, `ROR`). |
| **Okno modalne błędów ECU** | `0x7E0` → `0x7E8` | UDS `0x19 0x02` / `0x14` | Wyświetla aktywne/zapisane kody błędów DTC wraz z opisami; przyciski `IGNORE ERR` i `CLEAN ERR` (z blokadą przy pracującym silniku) oraz automatyczne zamknięcie po starcie silnika (`> 300 RPM`). |

---

### 2. Dynamika jazdy (`dynamics_page`)

![Vehicle Dynamics](doc/dynamics.jpg)

Telemetria podwozia w czasie rzeczywistym, prędkości poszczególnych kół, położenie pedałów oraz sygnalizacja interwencji systemów kontroli trakcji.

| Widżet / Strefa | Źródło CAN | Zakres / Jednostki | Opis |
| :--- | :--- | :--- | :--- |
| **Wskaźnik przeciążeń 2D G-Force** | `0x12E` | `-1.0 G do +1.0 G` (poprzeczne / wzdłużne) | Wskaźnik punktowy obrazujący przeciążenia boczne w zakrętach i wzdłużne przy przyspieszaniu/hamowaniu oraz prędkość odchylenia Yaw Rate (`deg/s`). |
| **Diody kontroli trakcji** | `0x242`, `0x666` | `ABS`, `ASR`, `ESP`, `MSR` | Kontrolki aktywnej regulacji z **podtrzymaniem wizualnym `350 ms`**, dzięki czemu krótkie interwencje na śliskiej nawierzchni są dobrze widoczne. |
| **Prędkości 4 kół** | `0x29A`, `0x29C` | `0.0 – 300.0 km/h` | Indywidualne prędkości kół (`FL`, `FR`, `RL`, `RR`) pozwalające na błyskawiczną ocenę uślizgu. |
| **Wskaźnik kąta skrętu kierownicy** | `0x0C6` | `-540° do +540°` | Aktualny kąt obrotu kierownicy (`deg`) oraz prędkość kątowa obrotu (`deg/s`). |
| **Telemetria 3 pedałów** | `0x2F8`, `0x35C`, `0x352`, `0x186` | `0 – 100%` / `0 – 127.5 bar` | **Sprzęgło:** Hybrydowy potencjometr (`0x2F8`) lub płynnie animowany (`100 ms`) 3-stopniowy skok (`0% / 50% / 100%`) z krańcówek `min`/`max` (`0x35C`).<br>**Hamulec:** Ciśnienie hydrauliczne w układzie (`bar`) + dioda włącznika stopu.<br>**Gaz:** Położenie pedału przyspieszenia (`%`). |

---

### 3. Silnik i diagnostyka OBD2 (`engine_page`)

![Engine and OBD2](doc/engine.jpg)

Ekran diagnostyczny łączący pasywną telemetrię momentu obrotowego i alternatora z odpytywaniem OBD2 Mode `0x01` na postoju (`0x7DF` → `0x7E8`, 7 zweryfikowanych PID-ów dla M4R).

| Widżet / Strefa | Źródło / PID | Norma na biegu jałowym (M4R) | Opis |
| :--- | :--- | :--- | :--- |
| **Wykres wyprzedzenia zapłonu** | OBD2 `01 0E` | `0° do +22°` (skala `-10°..+50°`) | Wykres przebiegu z subtelnym zacieniowaniem stref poza normą (`< 0°` oraz `> +25°`). |
| **Wykres sondy lambda B1S1** | OBD2 `01 14` | Oscylacja `0.10 V – 0.85 V` | Napięcie wąskopasmowej sondy przed katalizatorem (`0.00 – 1.00 V`) z linią odniesienia `0.45 V`. |
| **Korekty paliwowe (`STFT` / `LTFT`)** | OBD2 `01 06`, `01 07` | `-8% do +8%` (skala `-25%..+25%`) | Symetryczne paski ze strefami ostrzegawczymi powyżej `±10%` (zmieniają kolor na czerwony przy \` |
| **Kafelki czujników (`MAF`, `IAT`, `TPS`)** | OBD2 `01 10`, `01 0F`, `01 11` | `MAF`: `1.8–5.5 g/s`<br>`IAT`: `zewn. -6..+40 °C`<br>`TPS`: `1–6%` | Kontekstowe podświetlanie anomalii na rozgrzanym biegu jałowym (`płyn ≥ 70 °C`, `pedał gazu == 0%`). |
| **Kafelek momentu i mocy** | CAN `0x186` | `0 – 195 Nm` / `HP` | Pasywny odczyt efektywnego momentu obrotowego i wyliczonej mocy w KM (działa również podczas jazdy). |
| **Kafelek obciążenia alternatora** | CAN `0x212` | `0 – 100%` / `W` | Pasywne wypełnienie sterowania alternatorem oraz pobór mocy mechanicznej w Watach (działa również podczas jazdy). |

---

### 4. Nadwozie i oświetlenie (`body_page`)

![Body and Lighting](doc/body.jpg)

Rzut z góry nadwozia Grandtour połączony ze schematem przedniego i tylnego oświetlenia zewnętrznego.

| Widżet / Strefa | Źródło CAN | Stany | Opis |
| :--- | :--- | :--- | :--- |
| **Rzut z góry Grandtour** | `0x5DE` | Otwarte / Zamknięte | Animacja otwierania wszystkich 4 drzwi (`FL`, `FR`, `RL`, `RR`), tylnej klapy oraz migające lusterka boczne. |
| **Segmenty czujników cofania** | `0x74E` → `0x76E` | 4 kolorowe segmenty | Pojawiają się pod tylnym zderzakiem po potwierdzeniu biegu wstecznego (`≥ 1000 ms`), pokazując strefy zieloną/bursztynową/czerwoną dla `ROL`, `RIL`, `RIR`, `ROR`. |
| **Widok oświetlenia przedniego** | `0x5DE` | Wył. / Aktywne | Wizualizacja świateł pozycyjnych, mijania H7, drogowych, przeciwmgielnych przednich oraz kierunkowskazów. |
| **Widok oświetlenia tylnego** | `0x5DE`, `0x35C`, `0x212` | Wył. / Aktywne | Wizualizacja świateł pozycyjnych, 3 świateł stopu (w tym trzeciego światła w spoilerze), przeciwmgielnego tylnego, wstecznego oraz kierunkowskazów. |

---

### 5. Sniffer magistrali CAN (`sniffer_page`)

![CAN Bus Sniffer](doc/sniffer.jpg)

6-kanałowy analizator ramek CAN na żywo z zapisem w pamięci NVS oraz dwukolorową mapą cieplną zmian bajtów.

* **6 konfigurowalnych slotów:** Każdy slot posiada listę rozwijaną wypełnianą automatycznie wszystkimi unikalnymi 11-bitowymi ID ramek CAN wykrytymi od uruchomienia urządzenia, zapisywanymi w pamięci nieulotnej (`NVS`).
* **Dwuwierszowa siatka mapy cieplnej (`2 × 8` bajtów):** Górny wiersz pokazuje bieżące bajty w formacie hex (zielone podświetlenie przy zmianie); dolny wiersz pokazuje poprzednie wartości bajtów (czerwona mapa zanikania zmian).
* **Przyciski sterujące:** Indywidualne przyciski `CLR` dla każdego slotu, powrót `< COCKPIT`, `CLR DIFF` (reset historii zmian), `RST IDS` (z oknem potwierdzenia) oraz skrót `DEV`.

---

### 6. Konsola deweloperska i inżynierska (`dev_page`)

![Developer Console](doc/dev.jpg)

Wbudowany pakiet diagnostyczno-walidacyjny z uruchamianym na żądanie punktem dostępowym **Wi-Fi SoftAP (`Laguna-Cockpit-Dev`)** oraz chronionym mutexem **serwerem zrzutów ekranu BMP** (`192.168.4.1:8080/screenshot.bmp`, zwracającym `503 Service Unavailable`, gdy przechwytywanie już trwa). Zapisy do NVS/Flash ograniczają `flash_write_interval: 60min`, porównanie masek PID przed nadpisaniem oraz celowe `restore_value: true` dla `dtc_pending_nvs`.

* **`DEV [1/6]` Skanowanie PID ECU M4R:** Odpytuje maski bitowe obsługiwanych PID-ów OBD2 (`01 00` oraz `01 20`) i zapisuje wyniki w pamięci NVS.
* **`DEV [2/6]` Pedały i przełączniki:** Weryfikacja na żywo hamulca (`0x35C`), sprzęgła (`0x35C`), biegu wstecznego (`0x212`) oraz świateł drogowych (`0x5DE`).
* **`DEV [3/6]` Surowe ramki paliwa i alternatora:** Podgląd hex licznika impulsów paliwa (`0x66A`), obciążenia alternatora (`0x212`) oraz napięcia akumulatora (`0x6F8`).
* **`DEV [4/6]` Test uśpienia ekranu:** Testuje 1. etap wygaszania podświetlenia i usypiania LVGL (`4 s`).
* **`DEV [5/6]` Aktywne ID na magistrali CAN:** Przewijana lista wszystkich aktywnych ID ramek CAN wykrytych od startu (z możliwością wyczyszczenia i ponownego skanowania).
* **`DEV [6/6]` Tylny radar UPA:** Test diagnostyczny na żywo modułu asystenta parkowania (`0x74E` → `0x76E`, `cmd 21 02`).

---

## Specyfikacja ramek i sygnałów CAN-HS

Pełna specyfikacja wszystkich ramek **CAN-HS 500 kbps** (11-bitowe standardowe ID, kolejność bajtów Big-Endian / Motorola) oraz adresów diagnostycznych zaimplementowanych w pliku `laguna_can_dbc.h`.

* **Zweryfikowane źródła:** `canv_v91.04.json` (baza CAN-HS Renault X91) oraz `UPA_CAN_Sound_V1.1 / V1.5` (sterownik czujników parkowania).
* **Indeksowanie bajtów:** `B0..B7` oznacza indeksy bajtów liczone od zera wewnątrz 8-bajtowej ramki CAN (`x[0]..x[7]`).

### 1. Pasywne ramki rozgłoszeniowe CAN (telemetria tylko do odczytu)

| CAN ID (Hex) | Nazwa ramki (`canv_v91.04`) | Moduł źródłowy | Pozycja bajtu / bitu | Wzór / Maska bitowa | Jednostka / Stany | Używane na ekranach |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **`0x0C6`** | `SWA_CANHS_RNr_01` | Czujnik kąta skrętu (SWA) | `B0..B1` (16-bit)<br>`B2..B3` (16-bit) | `(raw * 0.1) - 3276.7`<br>`(raw * 0.1) - 3276.7` | `deg` (Kąt skrętu kierownicy)<br>`deg/s` (Prędkość obrotu) | `dynamics_page` |
| **`0x12E`** | `BRAKE_CANHS_RNr_04` | ABS / ESP | `B0` (8-bit)<br>`B1..B2` (16-bit)<br>`B3..B4[7:4]` (12-bit) | `((B0 * 0.05) - 10.0) / 9.80665`<br>`((raw * 0.004) - 131.068) / 9.80665`<br>`(raw * 0.1) - 204.7` | `G` (Przyspieszenie wzdłużne)<br>`G` (Przyspieszenie poprzeczne)<br>`deg/s` (Prędkość odchylenia) | `dynamics_page` |
| **`0x186`** | `TORQUE_ECM_CANHS_RNr_01` | Sterownik silnika (ECM) | `B0..B1` (16-bit)<br>`B2..B3[7:4]` (12-bit)<br>`B5..B6[7:6]` (10-bit) | `raw * 0.125`<br>`(raw * 0.5) - 400.0`<br>`raw * 0.125` (zakres `0..100`) | `RPM` (Obroty silnika)<br>`Nm` (Efektywny moment obr.)<br>`%` (Pedał przyspieszenia) | `main_page`, `dynamics_page`, `engine_page` |
| **`0x212`** | `USM_CANHS_RNr_01` | Moduł komory silnika (USM) | `B0` (8-bit)<br>`B1[5:4]` (2-bit)<br>`B1[3:2]` (2-bit)<br>`B2[2]` (1-bit)<br>`B4` (8-bit) | `B0 * 0.390625`<br>`((B1 >> 4) & 0x03) == 2`<br>`((B1 >> 2) & 0x03) == 2`<br>`(B2 & 0x04) != 0`<br>`B4 * 40.0` | `%` (Obciążenie alternatora)<br>`bool` (Bieg wsteczny)<br>`bool` (Bieg jałowy / luz)<br>`bool` (Sprzęgło klimatyzacji)<br>`W` (Moc alternatora) | `main_page`, `engine_page`, `body_page`, `dev_page` |
| **`0x242`** | `BRAKE_CANHS_RNr_01` | ABS / ESP | `B0[7]` (1-bit)<br>`B0[5]` (1-bit)<br>`B0[2]` (1-bit)<br>`B0[0]` (1-bit) | `(B0 & 0x80) != 0`<br>`(B0 & 0x20) != 0`<br>`(B0 & 0x04) != 0`<br>`(B0 & 0x01) != 0` | `bool` (Aktywny ABS)<br>`bool` (Aktywny ASR)<br>`bool` (Aktywny AYC/ESP)<br>`bool` (Aktywny MSR) | `dynamics_page` |
| **`0x29A`** | `BRAKE_CANHS_RNr_02` | ABS / ESP | `B0..B1` (16-bit)<br>`B2..B3` (16-bit) | `raw * 0.0417`<br>`raw * 0.0417` | `km/h` (Koło przednie prawe)<br>`km/h` (Koło przednie lewe) | `dynamics_page` |
| **`0x29C`** | `BRAKE_CANHS_RNr_03` | ABS / ESP | `B0..B1` (16-bit)<br>`B2..B3` (16-bit) | `raw * 0.0417`<br>`raw * 0.0417` | `km/h` (Koło tylne lewe)<br>`km/h` (Koło tylne prawe) | `dynamics_page` |
| **`0x2F8`** | `APB_CANHS_R_02` | Elektryczny hamulec postojowy | `B3` (8-bit) | `(B3 * 100.0) / 253.0` (`≥ 0xFE` = niedostępne) | `%` (Położenie sprzęgła) | `dynamics_page` |
| **`0x352`** | `BRAKE_CANHS_R_02` | ABS / ESP | `B3` (8-bit) | `B3 * 0.5` | `bar` (Ciśnienie hamowania) | `dynamics_page` |
| **`0x354`** | `Brake_GeneralData` | ABS / ESP | `B0..B1` (16-bit) | `raw * 0.01` | `km/h` (Prędkość pojazdu) | `main_page` (globalnie) |
| **`0x35C`** | `BCM_CANHS_RNr_01` | Moduł nadwozia (BCM) | `B5[7:5]` (3-bit)<br>`B5[4:3]` (2-bit)<br>`B5[2:1]` (2-bit) | `st == 2 \|\| st == 4`<br>`((B5 >> 3) & 0x03) == 2`<br>`((B5 >> 1) & 0x03) == 2` | `bool` (Włącznik stopu)<br>`bool` (Sprzęgło max skok)<br>`bool` (Sprzęgło min skok) | `main_page`, `dynamics_page`, `body_page`, `dev_page` |
| **`0x534`** | `DDCM_CANLSFT_R_01` | Moduł drzwi kierowcy | `B4` (8-bit) | `B4 - 40` | `°C` (Temperatura zewnętrzna) | `main_page`, `engine_page` |
| **`0x5DA`** | `ECM_CANHS_RNr_02` | Sterownik silnika (ECM) | `B0` (8-bit) | `B0 - 40` | `°C` (Temperatura płynu chłodz.) | `main_page`, `engine_page` |
| **`0x5DE`** | `MMI_BCM_CANHS_R_01` | Moduł nadwozia (BCM) | `B0[7:5]` (3-bit)<br>`B0[4]` / `B0[3]`<br>`B0[2]` / `B0[1]` / `B0[0]`<br>`B1[4:3]` / `B1[6:5]`<br>`B2[1:0]` / `B2[3:2]`<br>`B7[3:2]` | `1=L, 2=P, 3=Awaryjne`<br>`0x10` P.mgielne T / `0x08` P<br>`0x04` Poz / `0x02` Mij / `0x01` Drog<br>Otwarte drzwi `FL` / `FR`<br>Otwarte drzwi `RL` / `RR`<br>Otwarta klapa bagażnika | Oświetlenie zewnętrzne, kierunkowskazy, drzwi i klapa | `main_page`, `body_page`, `dev_page` |
| **`0x5EE`** | `BCM_CANHS_RNr_02` | Moduł nadwozia (BCM) | `B5[7]` (1-bit) | `(B5 & 0x80) != 0` | `bool` (`0`=Dzień, `1`=Noc) | Globalne podświetlenie |
| **`0x653`** | `AIRBAG_CANHS_R_01` | Sterownik Airbag / SRS | `B1[7:6]` / `B1[5:4]` | `drv == 1..2 \|\| pas == 1..2` | `bool` (Niezapięte pasy) | `main_page` |
| **`0x666`** | `MMI_BRAKE_CANHS_RNr_01` | ABS / ESP | `B0[7]` (1-bit) | `(B0 & 0x80) != 0` | `bool` (Kontrolka poślizgu ESP) | `dynamics_page` |
| **`0x66A`** | `MMI_ECM_CANHS_RNr_01` | Sterownik silnika (ECM) | `B0[2:0]` (3-bit)<br>`B3` (8-bit)<br>`B5[7:6]` (2-bit) | `1..2`=Ogranicznik, `4..5`=Tempomat<br>`delta * 80 mm³` (`0.00008 L/impuls`)<br>`1`=Bieg w górę, `2`=Bieg w dół | Stan tempomatu / ogranicznika<br>`L/100km` / `L/h` (okno 2s)<br>Podpowiedź zmiany biegu | `main_page`, `dev_page` |
| **`0x66F`** | `MMI_APB_CANHS_R_01` | Elektryczny hamulec postojowy | `B0[5:4]` (2-bit) | `st == 1 \|\| st == 3` | `bool` (Hamulec postojowy zaciągnięty) | `main_page` |
| **`0x6F8`** | `USM_CANHS_RNr_02` | Moduł komory silnika (USM) | `B2` (8-bit) | `B2 * 0.0625` | `V` (Napięcie akumulatora) | `main_page`, `dev_page` |
| **`0x6FB`** | `CLUSTER_CANHS_R_01` | Zestaw wskaźników | `B0[2]` (1-bit)<br>`B1[1:0]..B2` (10-bit)<br>`B3[7:1]` (7-bit)<br>`B5` (8-bit) | `(B0 & 0x04) != 0`<br>`(((B1 & 0x03) << 8) \| B2)`<br>`(B3 >> 1) & 0x7F`<br>`B5 * 0.2` | `bool` (Rezerwa paliwa)<br>`km` (Zasięg na paliwie)<br>`L` (Poziom paliwa `0..66 L`)<br>`L/100km` (Średnie spalanie) | `main_page` |

### 2. Aktywne adresy diagnostyczne CAN (OBD2 / UDS / ISO-TP)

| ID zapytania | ID odpowiedzi | Docelowy sterownik | Protokół / Ramka | Warunek wyzwolenia | Dekodowane parametry |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **`0x7DF`** | **`0x7E8`** | Sterownik silnika (Broadcast OBD2) | `02 01 <PID>`<br>(`0E`, `14`, `06`, `07`, `10`, `0F`, `11`) | `active_page == 2` ORAZ `vehicle_speed == 0` ORAZ `engine_rpm > 300` | Kąt wyprzedzenia zapłonu (`°`), Sonda O2 B1S1 (`V`), STFT (`%`), LTFT (`%`), MAF (`g/s`), IAT (`°C`), TPS (`%`) |
| **`0x7DF`** | **`0x7E8`** | Sterownik silnika (Skanowanie PID) | `02 01 00` oraz `02 01 20` | Ręczne uruchomienie w `DEV [1/6]` | 32-bitowe maski obsługiwanych PID-ów OBD2 (zapisywane w NVS) |
| **`0x7E0`** | **`0x7E8`** | Sterownik silnika (Fizyczny UDS) | `03 19 02 3B` (Odczyt DTC)<br>`04 14 FF FF FF` (Kasowanie DTC) | Raz przy starcie i raz po zgaszeniu silnika (`vehicle_speed == 0`) | Aktywne / oczekujące / zapisane kody błędów DTC wraz z opisami |
| **`0x74E`** | **`0x76E`** | Tylny asystent parkowania (`UPA`) | `02 21 02` + ISO-TP Flow Control `30 00 00` | `gear_reverse == true` utrzymane przez `≥ 1000 ms` (`active_page == 0` lub `3`) | Odległości z 4 czujników `ROL`, `RIL`, `RIR`, `ROR` (`cm`) + przeliczony przez ECU najbliższy dystans (`cm`) |

---

## Struktura plików projektu

```text
    ├── laguna-jc3248w535.yaml                 # Główna konfiguracja ESPHome (ESP32-S3, AXS15231B QSPI, TWAI CAN, czcionki, Wi-Fi)
    ├── laguna-jc3248w535_build.bat            # Przenośny skrypt CLI dla Windows do kompilacji i wgrywania firmware
    ├── fonts/                                 # Lokalne czcionki TTF/OTF (DSEG7Classic-Bold, materialdesignicons-webfont)
    └── laguna-jc3248w535/
        ├── default_settings.h                   # Wspólna geometria UI, zakresy jasności i kolor jednostek
        ├── laguna_can_dbc.h                   # Scentralizowane ID ramek CAN i dekodery inline (canv_v91.04 i UPA)
        ├── can_analyzer.h                     # Baza ramek Sniffera CAN oraz silnik mapy cieplnej LVGL
        ├── screenshot_bmp.h                   # Chroniony mutexem serwer HTTP zrzutów ekranu BMP (port 8080)
        └── packages/
            ├── nav_manager.yaml               # Obsługa gestów przesuwania, pasek kropek nawigacyjnych, modal RST IDS
            ├── power_manager.yaml             # Dwuetapowe usypianie (wygaszenie po 15 s, Deep Sleep po 300 s)
            ├── cockpit_ui.yaml                # Układ ekranu głównego, nakładka radaru cofania, okno modalne DTC
            ├── cockpit_logic.yaml             # Dekodery CAN ekranu głównego, okno 2s spalania INST, światła H7, poller UPA
            ├── cockpit_sensors.yaml           # Zmienne globalne telemetrii, obliczanie biegów TL4, skrypty UDS 0x19/0x14
            ├── dynamics_ui.yaml               # Układ ekranu dynamiki (przeciążenia G, koła, kierownica, 3 pedały)
            ├── dynamics_logic.yaml            # Odświeżanie dynamiki 20 Hz, podtrzymanie 350 ms TC, hybrydowe sprzęgło
            ├── engine_ui.yaml                 # Układ ekranu silnika i OBD2 ze strefami normy na wykresach
            ├── engine_logic.yaml              # Poller OBD2 wyłącznie na postoju (7 PID-ów) i alerty biegu jałowego
            ├── body_ui.yaml                   # Schemat nadwozia Grandtour, oświetlenia przód/tył oraz paski UPA
            ├── body_logic.yaml                # Aktualizacja stanu drzwi, klapy i oświetlenia w czasie rzeczywistym
            ├── sniffer_ui.yaml                # Interfejs 6-kanałowego Sniffera CAN
            ├── sniffer_logic.yaml             # Zapis wybranych ID w NVS oraz wykrywanie nowych ID w tle
            ├── dev_ui.yaml                    # Interfejs konsoli deweloperskiej
            └── dev_logic.yaml                 # 6 testów walidacyjnych sprzętu/CAN oraz przełącznik Wi-Fi i serwera BMP
```

---

## Kompilacja i wgrywanie firmware

Projekt można skompilować i wgrać przy użyciu interfejsu graficznego **ESPHome Device Builder**, dołączonego przenośnego skryptu dla Windows lub standardowego **ESPHome CLI**.

### Opcja 1: Przenośny skrypt CLI dla Windows (`laguna-jc3248w535_build.bat`)

Umieść pliki repozytorium w swoim katalogu roboczym (np. `C:\Users\<użytkownik>\esphome\`) i uruchom **`laguna-jc3248w535_build.bat`**. Skrypt automatycznie wykrywa lokalne środowisko Pythona ESPHome / ESPHome Device Builder i wyświetla interaktywne menu:

* **`[1] COMPILE ONLY`:** Buduje obraz binarny firmware (`.esphome/build/laguna-jc3248w535/.pioenvs/laguna-jc3248w535/firmware.bin`) bez konieczności podłączania płytki ESP32-S3.
* **`[2] COMPILE & FLASH`:** Kompiluje projekt, automatycznie wykrywa port COM podłączonego modułu **JC3248W535C**, wgrywa firmware i otwiera podgląd logów na żywo.
* **`[3] CLEAN BUILD FILES`:** Czyści pamięć podręczną kompilacji `.esphome` (przydatne po zmianach w `sdkconfig_options` lub plikach nagłówkowych C++).

### Opcja 2: ESPHome Device Builder (Desktop / Home Assistant)

1. Skopiuj plik `laguna-jc3248w535.yaml`, katalog `fonts/` oraz katalog `laguna-jc3248w535/` do swojego katalogu konfiguracyjnego ESPHome.
2. Open **ESPHome Device Builder**, wybierz **Laguna JC3248W535** i kliknij **Install** → **Plug into this computer** (pierwsze wgranie przez USB-C) lub **Manual download** (format Modern `.bin` do wgrania przez [ESPHome Web](https://esphome.io)).

### Opcja 3: Standardowy wiersz poleceń (Linux / macOS / Windows)

```bash
# Tylko kompilacja
esphome compile laguna-jc3248w535.yaml

# Kompilacja, wgranie po USB i podgląd logów
esphome run laguna-jc3248w535.yaml
```

---

## Licencja i zastrzeżenia prawne

Projekt jest udostępniany na licencji **MIT License** — szczegóły znajdują się w pliku [LICENSE](LICENSE).

> **Zastrzeżenie (Disclaimer):** Niniejsze oprogramowanie oraz konfiguracja sprzętowa są przeznaczone wyłącznie do celów edukacyjnych i osobistej diagnostyki. Używasz ich na własne ryzyko. Podłączanie własnych urządzeń do samochodowego złącza OBD2 / magistrali CAN-Bus może zakłócić pracę systemów pojazdu w przypadku nieprawidłowego okablowania lub konfiguracji. Autor nie ponosi żadnej odpowiedzialności za ewentualne uszkodzenia pojazdu, usterki ani zagrożenia bezpieczeństwa wynikające z korzystania z tego projektu. Zawsze przestrzegaj lokalnych przepisów ruchu drogowego i nigdy nie obsługuj ekranu dotykowego podczas prowadzenia pojazdu.

**Czcionki:** `DSEG7Classic-Bold.ttf` autorstwa Keshikan (SIL OFL 1.1) oraz `materialdesignicons-webfont.ttf` autorstwa Pictogrammers (Apache 2.0 / SIL OFL 1.1).