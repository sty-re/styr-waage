# Modul: ESP32-S31-WROOM-3-N16R16V

Stand 2026-12-18. Dieses Dokument sammelt, was die Platine der Waage über
das Funkmodul wissen muss: Pins, Versorgung, Land Pattern, Antenne,
Display-Anbindung, Firmware-Unterstützung und Testboards. Jede Angabe hat
eine Quelle mit Seite. Was nur aus Analogie zum ESP32-S3 käme, steht als
offen da.

## Quellen

Alle Dateien liegen in `platine/datasheets/`. Seitenangaben sind die
gedruckten Seitenzahlen der Dokumente.

| Kürzel | Dokument | Fassung | Datum | Datei |
|---|---|---|---|---|
| [M] | ESP32-S31-WROOM-3 & WROOM-3U Datasheet | Pre-release v0.7 | 2026-09-03 | `espressif_esp32-s31-wroom-3_datasheet_v0.7.pdf` |
| [C] | ESP32-S31 Series Datasheet | Pre-release v0.6 | 2026-11-20 | `espressif_esp32-s31_datasheet_v0.6.pdf` |
| [H] | ESP32-S31 Hardware Design Guidelines | v0.4 (Release master) | 2026-12-14 | `espressif_esp32-s31_hardware_design_guidelines_v0.4.pdf` |
| [M1] | ESP32-S31-WROOM-1 & WROOM-1U Datasheet | Pre-release v0.5 | 2026-09-18 | `espressif_esp32-s31-wroom-1_datasheet_v0.5.pdf` |

Bezugswege:

- Alle vier von documentation.espressif.com und docs.espressif.com. Die
  Adresse des alten WROOM-3-Datenblatts v0.5 leitet dort inzwischen auf
  v0.7 um.
- Mouser liefert seine PDF-Kopien (WROOM-3 v0.5, WROOM-1 v0.1) an
  Skripte nur als Bot-Sperrseite aus. Nicht geholt; die Espressif-Fassungen
  sind neuer.
- LCSC: `fetch_datasheets.py C55371223` meldet "no datasheet URL". LCSC
  hat für das Modul kein Datenblatt hinterlegt.
- Das Technical Reference Manual (Pre-release v0.2) ist nicht geholt.
  Laut ESP-IDF-Issue #19681 fehlt dort das Kapitel zu USB-OTG noch.

## Das Modul in Kürze

| | Wert | Quelle |
|---|---|---|
| Chip | ESP32-S31NRV16, RISC-V 2 Kerne bis 320 MHz, LP-Kern bis 40 MHz | [M] S. 3, [C] S. 2 |
| Flash | 16 MB Quad SPI, 3,3 V, im Modul | [M] S. 3, S. 60 |
| PSRAM | 16 MB Octal SPI, 1,8 V, im Chipgehäuse | [M] S. 3, [C] S. 16 |
| Quarz | 40 MHz im Modul | [M] S. 3 |
| GPIOs am Modul | 54 | [M] S. 1 |
| Pads | 99 (LGA, 0,85 mm Raster, Thermalpad) | [M] S. 14, S. 67 |
| Maße | 22,0 x 30,0 x 3,5 mm | [M] S. 3, S. 64 |
| Versorgung | nur 3,3 V (3,0 bis 3,6 V) | [M] S. 44 |
| Temperatur | -40 bis 85 °C | [M] S. 3 |
| JLCPCB/LCSC | C55371223, 87 Stück, 9,1154 $ (abgefragt 2026-12-18) | jlc_search |

Das "V" in R16V heißt 1,8-V-Octal-PSRAM ([C] S. 16, Bild 1-1). Es ist
keine zweite Versorgung für die Platine. Das Modul erzeugt 1,8 V für das
PSRAM selbst (VDD_LDO_1P8 an VDD_PSRAM_1P8, Modulschaltplan [M] S. 60) und
versorgt den Flash über VDD_SPI mit 3,3 V. Dafür zieht ein 10-kΩ-Widerstand
im Modul GPIO36 hoch ([M] S. 15 Fußnote 2, S. 60 R10, S. 21 Tabelle 4-4).

## Pins

### Lage der Pads

Draufsicht, Antenne oben ([M] S. 12, Bild 3-1):

- Links, von oben nach unten: Pad 1 bis 25 (GND, GND, 3V3, 3V3, EN, IO2,
  IO3, IO0, IO1, IO4 bis IO19).
- Unten, von links nach rechts: Pad 26 bis 47 (GND, SD_D0 bis SD_CMD, 7 x
  NC, USB_DP, USB_DM, IO33 bis IO37, GND).
- Rechts, von unten nach oben: Pad 48 bis 72 (GND, IO38 bis IO40, IO42 bis
  IO57, TX0, RX0, IO60, IO61, GND).
- Oben, unter der Antennenkante, von rechts nach links: Pad 73 bis 94, alle
  GND bis auf Pad 91 (NC; beim WROOM-3U ist das ANT2).
- Ecken: Pad 96 (unten links), 97 (unten rechts), 98 (oben rechts), 99 (oben
  links), alle GND. Pad 95 ist das Thermalpad, GND.

GND-Pads: 1, 2, 26, 47, 48, 72 bis 90, 92 bis 99 ([M] S. 14).

### Pin-Tabelle

Funktionen aus [M] S. 14-15 (Tabelle 3-1), ergänzt um LP-, Analog- und
DAC-Funktionen aus [C] S. 23-28. "LP" heißt LP-GPIO: nur diese Pins
lassen sich im Deep Sleep steuern und als Wecker nutzen ([H] S. 14, [C]
S. 26, S. 47-48). "Vorschlag" verweist auf die Zuordnung weiter unten.

| Pad | Name | GPIO | Funktionen | Hinweise | Vorschlag |
|---|---|---|---|---|---|
| 3, 4 | 3V3 | | Versorgung | | 3V3 |
| 5 | EN | | Chip an/aus (CHIP_PU) | nie offen lassen ([M] S. 14) | RC, Reset-Taste |
| 6 | IO2 | 2 | LP_GPIO2, LP_UART_DTRN, LP_SPI_CK, LCD_DATA19 | LP | ENC_SW |
| 7 | IO3 | 3 | LP_GPIO3, LP_UART_DSRN, LP_SPI_CS, LCD_DATA20 | LP | ENC_A |
| 8 | IO0 | 0 | LP_GPIO0, XTAL_32K_N | LP, Platz für 32-kHz-Quarz ([M] S. 62) | frei |
| 9 | IO1 | 1 | LP_GPIO1, XTAL_32K_P | LP, Platz für 32-kHz-Quarz | frei |
| 10 | IO4 | 4 | LP_GPIO4, DAC_CH0, LP_SPI_D, LCD_DATA21 | LP | ENC_B |
| 11 | IO5 | 5 | LP_GPIO5, DAC_CH1, LP_SPI_Q, LCD_DATA22 | LP | PWR_HOLD |
| 12 | IO6 | 6 | LP_GPIO6, TOUCH_CH0, LP_UART_TXD, LP_I2C_SCL | LP | CHG_STAT |
| 13 | IO7 | 7 | LP_GPIO7, TOUCH_CH1, LP_UART_RXD, LP_I2C_SDA, LCD_DATA23 | LP | frei |
| 14 | IO8 | 8 | TOUCH_CH2, GMAC_PHY_TXD0, LCD_DATA0 | | LCD B3 |
| 15 | IO9 | 9 | TOUCH_CH3, GMAC_PHY_TXD1, LCD_DATA1, SPI2_HOLD | | LCD B4 |
| 16 | IO10 | 10 | TOUCH_CH4, GMAC_PHY_TXD2, LCD_DATA2, SPI2_CS | | LCD B5 |
| 17 | IO11 | 11 | TOUCH_CH5, GMAC_PHY_TXD3, LCD_DATA3, SPI2_D | | LCD B6 |
| 18 | IO12 | 12 | TOUCH_CH6, GMAC_PHY_TXEN, LCD_DATA4, SPI2_CK | | LCD B7 |
| 19 | IO13 | 13 | TOUCH_CH7, GMAC_RMII_CLK, LCD_DATA5, SPI2_Q | 13 bis 19 fest an EMAC, wenn dessen Direktführung an ist ([H] S. 19) | LCD G2 |
| 20 | IO14 | 14 | TOUCH_CH8, GMAC_RX_CLK, LCD_DATA6, SPI2_WP | | LCD G3 |
| 21 | IO15 | 15 | TOUCH_CH9, GMAC_PHY_RXDV, LCD_DATA7, SPI2_IO4 | | LCD G4 |
| 22 | IO16 | 16 | TOUCH_CH10, GMAC_PHY_RXD3, LCD_DATA8, SPI2_IO5 | | LCD G5 |
| 23 | IO17 | 17 | TOUCH_CH11, GMAC_PHY_RXD2, LCD_DATA9, SPI2_IO6 | | LCD G6 |
| 24 | IO18 | 18 | TOUCH_CH12, GMAC_PHY_RXD1, LCD_DATA10, SPI2_IO7 | | LCD G7 |
| 25 | IO19 | 19 | TOUCH_CH13, GMAC_PHY_RXD0, LCD_DATA11, SPI2_DQS | | LCD R3 |
| 27 | SD_D0 | 20 | SDIO_DATA0, SPI2_CK | Domäne VDDPST_SD, 3,3 V ab Reset, per Register auf 1,8 V schaltbar ([C] S. 20) | TP_SDA |
| 28 | SD_D1 | 21 | SDIO_DATA1, SPI2_D | wie Pad 27 | TP_SCL |
| 29 | SD_D2 | 22 | SDIO_DATA2, SPI2_Q | wie Pad 27 | TP_INT |
| 30 | SD_D3 | 23 | SDIO_DATA3, SPI2_CS | wie Pad 27 | TP_RST |
| 31 | SD_CLK | 24 | SDIO_CLK, SPI2_HOLD | wie Pad 27 | LCD_DISP |
| 32 | SD_CMD | 25 | SDIO_CMD, SPI2_WP | wie Pad 27 | BL_PWM |
| 33 bis 39 | NC | | | nicht verbinden | |
| 40 | USB_DP | | USB 2.0 High-Speed OTG D+ | eigener PHY, kein GPIO ([H] S. 17) | frei |
| 41 | USB_DM | | USB 2.0 High-Speed OTG D- | | frei |
| 42 | IO33 | 33 | USB1P1_N0 (USB-Serial-JTAG D-), LCD_DATA12 | ab Reset USB, 40 mA Treiber ([C] S. 20) | USB D- |
| 43 | IO34 | 34 | USB1P1_P0 (USB-Serial-JTAG D+), LCD_DATA13 | wie Pad 42 | USB D+ |
| 44 | IO35 | 35 | REF_GMAC_CLK, LCD_DATA14, SD2_CDATA0 | | LCD R6 |
| 45 | IO36 | 36 | LCD_DATA15, SD2_CDATA1 | Strapping VDD_SPI, im Modul hochgezogen | frei lassen |
| 46 | IO37 | 37 | LCD_DATA16, SD2_CDATA2, PAD_COMP0 | Strapping JTAG-Quelle, ohne Pull ([M] S. 22) | LCD R7 |
| 49 | IO38 | 38 | LCD_DATA17, SD2_CDATA3, PAD_COMP1 | | LCD R4 |
| 50 | IO39 | 39 | LCD_DATA18, SD2_CCLK, PAD_COMP2 | | LCD R5 |
| 51 | IO40 | 40 | LCD_PCLK, SD2_CCMD, PAD_COMP3 | | LCD PCLK |
| 52 | IO42 | 42 | ADC1_CH0_N | | frei |
| 53 | IO43 | 43 | ADC1_CH0_P, LCD_H_ENABLE | | LCD DE |
| 54 | IO44 | 44 | ADC1_CH1_N, LCD_H_SYNC | | LCD HSYNC |
| 55 | IO45 | 45 | ADC1_CH1_P, LCD_V_SYNC | | LCD VSYNC |
| 56 | IO46 | 46 | ADC1_CH2_N, CAM_DATA0 | | frei |
| 57 | IO47 | 47 | ADC1_CH2_P, CAM_DATA1 | | LED |
| 58 | IO48 | 48 | ADC1_CH3_N, CAM_DATA2 | | VBAT_ADC |
| 59 | IO49 | 49 | ADC1_CH3_P, CAM_DATA3 | | frei |
| 60 | IO50 | 50 | ADC2_CH0_N, CAM_DATA4 | | WZ_DOUT / WZ_SDA |
| 61 | IO51 | 51 | ADC2_CH0_P, CAM_DATA5 | | WZ_SCLK / WZ_SCL |
| 62 | IO52 | 52 | ADC2_CH1_N, CAM_DATA6, SPI2_CS | | WZ_DRDY |
| 63 | IO53 | 53 | ADC2_CH1_P, CAM_DATA7, SPI2_CK | | frei |
| 64 | IO54 | 54 | MTDO, ADC2_CH2_N, CAM_PCLK, SPI2_D | JTAG ([C] S. 30) | Testpunkt |
| 65 | IO55 | 55 | MTCK, ADC2_CH2_P, CAM_XCLK, SPI2_Q | JTAG | Testpunkt |
| 66 | IO56 | 56 | MTDI, ADC2_CH3_N, CAM_V_SYNC, SPI2_HOLD | JTAG | Testpunkt |
| 67 | IO57 | 57 | MTMS, ADC2_CH3_P, CAM_H_SYNC, SPI2_WP | JTAG | Testpunkt |
| 68 | TX0 | 58 | UART0_TXD | ROM-Ausgabe beim Start | Testpunkt TX |
| 69 | RX0 | 59 | UART0_RXD | | Testpunkt RX |
| 70 | IO60 | 60 | GPIO60 | Strapping, schwacher Pull-up | frei lassen |
| 71 | IO61 | 61 | GPIO61 | Strapping Boot-Modus, schwacher Pull-up | BOOT |
| 91 | NC | | | | |

GPIO26 bis 28 und 30 bis 32 sind die Flash-Leitungen (SPICS, SPIQ, SPIWP,
SPIHD, SPICLK, SPID) und liegen nicht auf Pads ([C] S. 23-24, S. 35;
Modulschaltplan [M] S. 60). GPIO29 und GPIO41 gibt es nicht (ESP-IDF
v6.1.1, `docs/en/api-reference/peripherals/gpio/esp32s31.inc`). Das PSRAM
hat keine nach außen geführten Pins ([C] S. 35). Der 40-MHz-Quarz hängt an
eigenen Chip-Pins XTAL_P/N ([C] S. 32).

### Strapping-Pins

| Pin | Ruhepegel | Entscheidet beim Reset | Quelle |
|---|---|---|---|
| GPIO61 | schwacher Pull-up, 1 | 1: SPI-Boot (normal). 0 (mit GPIO60 = 1): Joint Download Boot über UART0, USB-Serial-JTAG, USB-OTG oder GPSPI | [M] S. 18, 20 |
| GPIO60 | schwacher Pull-up, 1 | bei GPIO61 = 1 egal. GPIO61 = 0 und GPIO60 = 0 ist verboten. Steuert zusammen mit eFuse die ROM-Ausgabe auf UART0 (ab Werk: an) | [M] S. 20, 21 |
| GPIO36 | im Chip offen, im Modul 10 kΩ nach 3V3 | 1: VDD_SPI = 3,3 V für den Flash. 0 würde 1,8 V wählen; der Flash im Modul ist 3,3 V | [M] S. 15, 21; [H] S. 6 |
| GPIO37 | keine Pull-Widerstände | JTAG-Quelle, aber nur wenn EFUSE_JTAG_SEL_ENABLE gebrannt ist. Ab Werk ignoriert | [M] S. 22 |

Haltezeit: Die Pegel müssen 3 ms nach dem Anheben von EN stabil bleiben
([M] S. 19, Tabelle 4-2). [H] S. 14: Pull-up an GPIO61 vorsehen, keinen
großen Kondensator daran. [H] S. 12 nennt nur GPIO37, 60 und 61 als
Strapping-Pins; GPIO36 steht in [M] S. 18 und [C] S. 30 dabei.

Folgerung für die Waage: An GPIO60, GPIO61 und GPIO36 hängt nichts, was
beim Start zieht. GPIO36 bleibt frei, weil ein Panel, dessen Logik noch
nicht versorgt ist, den Pin über seine Schutzdioden nach unten ziehen kann.
Dann wählte der Chip 1,8 V für den 3,3-V-Flash. Das ist eine Folgerung aus
Tabelle 4-4, kein Fall aus dem Datenblatt.

### USB

Der S31 hat zwei getrennte USB-Anschlüsse ([H] S. 17, [C] S. 31 Fußnote 1):

- **USB-Serial-JTAG**, Full Speed (12 Mbit/s), auf GPIO33 (D-) und GPIO34
  (D+), Pads 42 und 43 ([M] S. 34, [C] S. 27). Flashen, serielle Konsole und
  JTAG-Debugging ohne eigenen USB-Stack in der Firmware. Automatischer
  Sprung in den Download-Modus über DTR/RTS (beschrieben in Issue #19681).
- **USB 2.0 High-Speed OTG** auf den eigenen Pads 40 (USB_DP) und 41
  (USB_DM). Zum Flashen braucht es heute den Joint Download Boot über
  GPIO61; einen automatischen Weg gibt es laut offenem Issue #19665 nicht.

[H] S. 17: 22 bis 33 Ω in Serie und Kondensatoren nach GND (zunächst
unbestückt) nahe am Chip vorsehen. [H] S. 29: 90 Ω differenziell, Masse
darunter durchgehend.

### UART0

TX0 = GPIO58 (Pad 68), RX0 = GPIO59 (Pad 69) ([M] S. 15). [H] S. 12:
499 Ω in Serie in TX gegen Oberwellen. [H] S. 33: UART-Download behalten,
die RF-Testfirmware läuft nur über UART.

### ADC

16 Kanäle auf GPIO42 bis 57, als Paare _N/_P für Differenzmessung
([H] S. 16, [C] S. 28). Jeder Pin ist auch einzeln nutzbar ("single-ended
and differential inputs", [C] S. 81). ADC2 läuft laut [C] S. 81 auch
neben WLAN. [H] S. 16: 0,1 µF vom ADC-Pin nach GND. VREF_ADC hat im Modul
seinen Kondensator ([M] S. 60, C12).

Offen: wie ESP-IDF einen einzelnen Pin eines Paares als Kanal adressiert.
Vor dem Schaltplan im `adc_oneshot`-Treiber von v6.1 nachsehen.

### Wecken aus dem Deep Sleep

Im Deep Sleep läuft nur das LP-System ([C] S. 51). Steuern und wecken
können dann nur GPIO0 bis GPIO7 ([H] S. 14, [C] S. 26 und S. 47-48). ESP-IDF
v6.1.1 meldet 8 RTC-Pins und Flankenweckung auf LP-Pins
(`SOC_RTCIO_PIN_COUNT 8`, `SOC_RTCIO_WAKE_SUPPORTED`). Aus dem Light Sleep
wecken auch die HP-GPIOs ("HP GPIO Wakeup", [C] S. 48).

### Pins mit Einschränkungen

- GPIO33/34: ab Reset USB mit Pull-up auf D+ und 40 mA Treiber
  ([C] S. 20). Als GPIO erst nach Umkonfigurieren.
- GPIO36: im Modul hochgezogen, Strapping für VDD_SPI.
- GPIO37: Strapping ohne Pull-Widerstände; unbenutzt in der Firmware
  einen internen Pull setzen ([H] S. 14).
- GPIO54 bis 57: JTAG-Pins ([C] S. 30, Priorität P3).
- GPIO58/59: UART0 mit ROM-Ausgabe beim Start.
- GPIO13 bis 19: werden ganz an den EMAC gebunden, wenn dessen
  Direktführung an ist ([H] S. 19). Die Waage nutzt kein Ethernet.
- GPIO20 bis 25: eigene IO-Domäne VDDPST_SD, ab Reset 3,3 V, per Register
  auf 1,8 V umschaltbar ([C] S. 20). Die Firmware darf das nicht tun,
  solange dort 3,3-V-Teile hängen.
- GPIO0/1: Platz für einen 32,768-kHz-Quarz (im Referenzschaltbild
  unbestückt, [M] S. 62).
- Unbenutzte hochohmige Pins ohne Pull: Pull setzen, sonst fließt Strom
  ([H] S. 14).

## Versorgung

| Größe | Wert | Quelle |
|---|---|---|
| Spannung | 3,0 bis 3,6 V, typisch 3,3 V; absolut max. 3,6 V | [M] S. 44, Tab. 6-1, 6-2 |
| Netzteil | mindestens 0,6 A | [M] S. 44, [H] S. 5 |
| Spitze WLAN-Senden | 375 mA (802.11b, 20 dBm); 295 mA (OFDM 17 dBm); 270 mA (802.11ax MCS9) | [M] S. 45, Tab. 6-4 |
| WLAN-Empfang | 110 bis 120 mA | [M] S. 45 |
| Modem-Sleep, 320 MHz, beide Kerne warten | 25 mA (Takte der Peripherie aus), 75 mA (an) | [M] S. 46, Tab. 6-8 |
| Modem-Sleep, 320 MHz, CoreMark auf beiden Kernen | 91 mA / 147 mA | [M] S. 46 |
| Light Sleep | 1 mA (alle Versorgungen an); 0,05 mA (Peripherie aus); PSRAM an: +0,17 mA plus Eigenbedarf des PSRAM | [M] S. 47, Tab. 6-9 |
| Deep Sleep | 12 µA (LP-Timer und LP-Speicher an) | [M] S. 47 |
| Aus (EN low) | 1 µA | [M] S. 47 |

Einen Mittelwert für den Betrieb der Waage nennt kein Datenblatt. Er
hängt am Display und an der WLAN-Nutzung und muss am ersten Board gemessen
werden. Das Chip-Datenblatt v0.6 hat die Spalte "Takte an" für Modem-Sleep
gestrichen ([C] S. 110); das Moduldatenblatt v0.7 führt sie noch.

Kondensatoren und EN:

- Am Modul: 22 µF und 0,1 µF an 3V3 ([M] S. 62, C1, C2).
- Am Eingang der Versorgung: mindestens 10 µF und eine ESD-Diode
  ([H] S. 5). Alles Weitere sitzt im Modul (Modulschaltplan [M] S. 60).
- EN: 10 kΩ nach 3V3 und 1 µF nach GND ([H] S. 8). Das Referenzschaltbild
  des Moduls lässt die Werte offen ("TBD", [M] S. 62); dort liegen eine
  Reset-Taste und 0,1 µF parallel.
- Zeiten: Versorgung 1 ms stabil, bevor EN steigt; Reset mindestens 1 ms
  unter 0,15 x VDD ([M] S. 23, S. 45).
- Akku: Bei langsam steigender oder fallender Spannung (Laden) reicht das RC
  nicht. [H] S. 8 empfiehlt dann einen Spannungswächter auf EN mit etwa
  3,0 V Schwelle. Das gilt für die Waage mit LiPo und Selbsthaltung.

## Mechanik

### Maße

Modul 22,0 x 30,0 mm (±0,2), Höhe 3,5 mm (±0,15). Davon sind 6 mm oben
der Antennenbereich, die Abschirmung ist 21 x 23 mm ([M] S. 64, Bild 10-1).

### Land Pattern

Ursprung: Mitte des Padfelds, x nach rechts, y nach oben zur Antenne
(Draufsicht). Werte aus [M] S. 67 (Bild 11-1), nachgerechnet gegen beide
Footprints unten.

| Element | Maß |
|---|---|
| Signal- und GND-Pads 1 bis 94 | 94 Stück, 0,4 mm entlang der Kante x 0,8 mm quer, Raster 0,85 mm |
| Reihe links (Pad 1 bis 25) | x = -10,3; y von +10,2 (Pad 1) bis -10,2 (Pad 25) |
| Reihe unten (Pad 26 bis 47) | y = -11,3; x von -8,925 (Pad 26) bis +8,925 (Pad 47) |
| Reihe rechts (Pad 48 bis 72) | x = +10,3; y von -10,2 (Pad 48) bis +10,2 (Pad 72) |
| Reihe oben (Pad 73 bis 94) | y = +11,3; x von +8,925 (Pad 73) bis -8,925 (Pad 94) |
| Eckpads 96 bis 99 | 0,8 x 0,8 mm bei (±10,3; ±11,3) |
| Thermalpad 95 | 9 Quadrate 1,8 x 1,8 mm, um 45° gedreht, 0,55 mm Spalt, Raster 1,662 mm in x und y, Gesamtmaß 6,5 mm entlang der Diagonalen, mittig |
| Padmitte zur Modulkante | 0,7 mm (Pads stehen 0,3 mm innerhalb der Kante) |
| Modulumriss | x = ±11; y von -12 bis +18 |
| Antennenbereich | y von +12 bis +18, volle Breite 22 mm |

Das Bild zeigt Vias im Thermalpad, nennt aber weder Zahl noch Bohrung
([M] S. 67). Offen.

### Vergleich der Footprints

| | Datenblatt [M] S. 67 | JLCPCB (`easyeda_fp.py C55371223`, Stand 2026-10-17) | Espressif KiCad-Bibliothek 4.0.0 (2026-11-16) |
|---|---|---|---|
| Pads 1 bis 94 | 0,4 x 0,8 | gleich, gleiche Lagen | gleich |
| Eckpads | 0,8 x 0,8 | **0,7 x 0,7** | 0,8 x 0,8 |
| Thermalpad | 9 x 1,8 mm, 45° | gleich, Mitten bis 0,001 mm gleich | gleich |
| Ursprung | | Padfeldmitte, y nach oben | Padfeldmitte, y nach unten (KiCad) |
| Antennen-Keep-out | Antennenbereich | keiner | 22 x 6 mm auf F.Cu, In1.Cu, B.Cu; **In2.Cu fehlt** |

Pad 1 liegt in allen drei oben links an der Antennenseite. Die Lage für
die CPL ist damit gleich; die Eckpads nach Datenblatt (0,8 mm) bauen und
beim 4-Lagen-Board den Keep-out um In2.Cu ergänzen.

KiCad 10.0.6 bringt weder Symbol noch Footprint für einen ESP32-S31 mit
(geprüft in `C:\Program Files\KiCad\10.0\share\kicad`, RF_Module hat nur
ESP32-S3-MINI/WROOM). Espressifs eigene Bibliothek
(github.com/espressif/kicad-libraries, Release 4.0.0) hat Symbole für
ESP32-S31, WROOM-1, WROOM-1U und WROOM-3 (`symbols/Espressif.kicad_sym`),
Footprints für WROOM-1, WROOM-1U und WROOM-3 und STEP-Modelle. Das Symbol
vor der Übernahme gegen die Pin-Tabelle oben prüfen.

### Antenne

Aus [H] S. 27-28 (Bild 22 und 23):

1. **Über die Kante** (empfohlen): Der Antennenbereich (die oberen 6 mm)
   ragt über die Platinenkante, der Speisepunkt liegt nahe an der Ecke.
   Bild 22 zeigt das Modul dafür in einer Ecke (Position 1 oder 5), die
   Speiseseite zur Ecke hin.
2. **Ausschnitt**: Geht das nicht, die Platine unter der Antenne und zu
   beiden Seiten wegschneiden. Bild 23 gibt mindestens 15 mm Freiraum neben
   der Antenne zur Platinenmitte hin an, das Modul sitzt dabei an der Ecke.
   Kein Ausschnitt mit Platine auf allen vier Seiten. Viel Masse und dichte
   Masse-Vias neben der Antenne.
3. **Nur kupferfreie Zone**: Für den S31 nennen [M] und [H] dafür keine
   Maße. Offen; nicht aus dem S3-Leitfaden übernehmen.

Im Gehäuse mindestens 15 mm Abstand in alle Richtungen ([H] S. 28). Die
Bilder sind für ein Modul "mit Speisepunkt links" gezeichnet. Ob das beim
WROOM-3 so ist, steht in [M] nicht; Bild 22 zeigt den Speisepunkt auf der
Seite des Pin-1-Punkts. Vor dem Layout am Modul oder an Espressifs
Referenzlayout nachsehen.

### WROOM-1 zum Vergleich

| | WROOM-3 | WROOM-1 |
|---|---|---|
| Maße | 22 x 30 x 3,5 mm | 18 x 25,5 x 3,1 mm ([M1] S. 3) |
| Pads | 99 | 61 ([M1] S. 13) |
| GPIOs | 54 | 54, dazu USB_DP/DM |
| JLCPCB-Bestand | C55371223: 87 | C55371224 (N16R16V): 0 |

Der WROOM-1 wäre kleiner, ist aber heute bei JLCPCB nicht zu haben.

## Display, Grafik, Firmware

### LCD_CAM und RGB-Pins

LCD_CAM gibt 8, 16 oder 24 Bit parallel aus, im RGB-, I8080- oder
MOTO6800-Format, und holt die Daten per GDMA aus internem RAM oder PSRAM
([M] S. 27-28, [C] S. 66).

Pins: Jedes LCD-Signal geht über die GPIO-Matrix an jeden GPIO ([C] S. 31
Fußnote 2, [H] S. 19). Für hohe Takte empfiehlt [H] S. 19-20 die festen
IO-MUX-Pins:

| Signal | IO-MUX-GPIO ([H] S. 20, Tabelle 11) |
|---|---|
| DATA0 bis 7 (RGB565: B3 bis B7, G2 bis G4) | 8, 9, 10, 11, 12, 13, 14, 15 |
| DATA8 bis 15 (RGB565: G5 bis G7, R3 bis R7) | 16, 17, 18, 19, 33, 34, 35, 36 |
| DATA16 bis 23 | 37, 38, 39, 2, 3, 4, 5, 7 |
| PCLK, DE, HSYNC, VSYNC | 40, 43, 44, 45 |

Der ESP-IDF-Treiber nimmt den IO-MUX-Weg nur, wenn **alle** Signale auf
diesen Pins liegen. Weicht eines ab, laufen alle über die GPIO-Matrix
(ESP-IDF v6.1.1, `docs/en/api-reference/peripherals/lcd/rgb_lcd.rst`,
Abschnitt "GPIO Matrix and IOMUX Pins"). Der IO-MUX-Satz belegt GPIO33/34,
also die USB-Serial-JTAG-Leitungen, und GPIO36.

Höchster Pixeltakt: Weder [M], [C], [H] noch die ESP-IDF-Doku nennen eine
Zahl. Offen. Bekannte Werte: Espressifs Korvo-1 betreibt sein 800x480-Panel
mit 18 MHz (esp-bsp, `esp32_s31_korvo_1.h`, Porches 40/40/48 und 23/32/13),
das ergibt 35,4 Hz Bildwiederholung. Ein Fehlerbericht (Issue #19675) nennt
15 MHz auf dem Waveshare-Board.

### Bildspeicher im PSRAM

800 x 480 x 2 Byte = 768 000 Byte je Bild, zwei Bilder 1,5 MB. Der
RGB-Treiber legt sie mit `fb_in_psram` ins PSRAM und liest sie per EDMA
ohne Cache. CPU und EDMA teilen sich die PSRAM-Bandbreite; bei zu hohem
Pixeltakt verhungert das LCD. Alternativen: Bounce-Buffer im internen RAM
(mehr CPU-Last, fällt aus, wenn der Cache beim Flash-Schreiben aus ist) oder
`CONFIG_SPIRAM_XIP_FROM_PSRAM`, damit der Cache beim Flash-Schreiben (OTA,
NVS) an bleibt (rgb_lcd.rst, Abschnitte zu PSRAM und Bounce-Buffer).
`esp_lcd_rgb_panel_enable_dma2d()` kopiert Bitmaps mit dem 2D-DMA.

PSRAM-Takt: [C] S. 5 nennt "250 MHz 8-bit DDR PSRAM", die Speichertabellen
nennen 200 MHz als Takt ([C] S. 93, [M] S. 48). ESP-IDF v6.1.1 bietet 40,
100, 200 (Vorgabe) und 250 MHz an; das RGB-Beispiel für den S31 stellt 250
MHz ein. Widerspruch in den Unterlagen, offen.

### PPA, 2D-DMA, JPEG

- **PPA** ([M] S. 25-26): Drehen um 0/90/180/270°, Skalieren (4 Bit
  ganzzahlig, 8 Bit Bruch), Spiegeln; Mischen zweier gleich großer Ebenen
  per Alpha, Füllen, Farbschlüssel. Formate ARGB8888, RGB888, RGB565,
  YUV422/420, GRAY, dazu L4/L8/A4/A8 für den Vordergrund.
- **2D-DMA** ([C] S. 44): DMA für Bilddaten, Speicher zu Speicher mit
  Farbraumwandlung und Makroblock-Umordnung, füttert PPA und JPEG.
- **JPEG** ([M] S. 24-25): Kodieren und Dekodieren nach Baseline,
  Standbilder bis 4K, Bewegtbild bis 720p mit 30 fps. Dekodierte Bilder
  werden auf Vielfache von 8 oder 16 aufgerundet.

### LVGL

- LVGL v9.6.1 (2026-12-16) hat eine PPA-Zeicheneinheit
  (`src/draw/espressif/ppa`, `LV_USE_PPA`). Der Code fragt kein Ziel ab und
  nutzt `esp_driver_ppa`, den es für den S31 gibt. Die LVGL-Doku nennt aber
  nur den ESP32-P4 als unterstützt und den Renderer "experimental". Für den
  S31 nicht getestet: offen.
- esp_lvgl_port 2.9.3: `LVGL_PORT_ENABLE_PPA` (Drehen per PPA) hängt an
  `SOC_PPA_SUPPORTED` und ist damit auf dem S31 wählbar.
- esp_lvgl_adapter (esp-iot-solution) führt einen Patch "Temporary fix for
  the PPA hang issue" mit. Hinweis auf ein offenes PPA-Problem.

### ESP-IDF

Der S31 ist seit ESP-IDF **v6.1** offiziell unterstützt (Chip-Tabelle im
README, `chip-support.svg`). Aktuell: v6.1.1 vom 2026-11-16, dazu v6.2-beta1.
Eine eigene Tabelle "chip support status" mit Einzelfunktionen gibt es im
Repo für den S31 nicht. Die Fähigkeiten stehen in
`components/soc/esp32s31/include/soc/Kconfig.soc_caps.in` (Tag v6.1.1):

| Funktion | v6.1.1 | Beleg |
|---|---|---|
| RGB-LCD (esp_lcd) | ja | `SOC_LCD_RGB_SUPPORTED`; Beispiel `lcd/rgb_panel` nennt S31 |
| PPA | ja | `SOC_PPA_SUPPORTED`; Beispiel `ppa/ppa_rgb_lcd` nennt S31 |
| 2D-DMA | ja | `SOC_DMA2D_SUPPORTED` |
| JPEG Kodieren/Dekodieren | ja | `SOC_JPEG_DECODE_SUPPORTED`, `..._ENCODE_...`; Beispiel `jpeg/jpeg_decode` |
| WLAN | ja | `SOC_WIFI_SUPPORTED` |
| Flash-Verschlüsselung | ja | `SOC_FLASH_ENC_SUPPORTED` |
| NVS-Verschlüsselung (HMAC-Verfahren) | Grundlage da | `SOC_HMAC_SUPPORTED`; Key Manager `n` |
| OTA | allgemein | kein eigenes Flag; Recovery-Bootloader und Anti-Rollback `y` |
| Light Sleep, Deep Sleep, Power Management | ja | `SOC_LIGHT_SLEEP_SUPPORTED`, `SOC_DEEP_SLEEP_SUPPORTED`, `SOC_PM_SUPPORTED` |
| USB-Serial-JTAG, USB-OTG | ja | `SOC_USB_SERIAL_JTAG_SUPPORTED`, `SOC_USB_OTG_SUPPORTED` |
| LP-Kern | ja | `SOC_LP_CORE_SUPPORTED` |

Offene ESP-IDF-Issues, die die Waage treffen können:

- #19508: `esp_restart()` friert den Chip manchmal ein, ohne Watchdog-Reset;
  der RTC-Watchdog zählt im Light Sleep nicht.
- #19675: Bounce-Buffer des RGB-Treibers stürzt beim Lesen aus
  verschlüsseltem PSRAM ab (800x480, 15 MHz, Secure Boot und
  Flash-Verschlüsselung an).
- #19665: Flashen über USB-OTG nur mit GPIO61-Strapping.
- #19550: WLAN-Promiscuous- und Vendor-IE-Rückrufe kommen außerhalb eines
  Scans nicht.

### Gemessene Bildraten

Espressifs LCD Application Note (ESP-Techpedia, "Overview", Stand des
Repos 5776614) misst mit esp_lvgl_adapter und dem Benchmark von LVGL
v9.4.0:

| Chip | Schnittstelle | Auflösung | Farbe | fps | SRAM | PSRAM |
|---|---|---|---|---|---|---|
| ESP32-S31 | RGB | 800 x 480 | RGB565 | 52 | 80 KB | 2,3 MB |
| ESP32-S31 | RGB | 800 x 480 | RGB888 | 42 | 120 KB | 3,4 MB |
| ESP32-S3 | RGB | 800 x 480 | RGB565 | 25 | 80 KB | 2,3 MB |

Pixeltakt, Puffermodus, PSRAM-Takt, PPA-Nutzung und Board nennt die Seite
nicht. Der Wert ist die Zeichenrate des Benchmarks, nicht die
Bildwiederholung des Panels.

## Pin-Zuordnung für die Waage

Idee: Die RGB-Leitungen verlassen das Modul an der Unterkante, der
FPC-Stecker sitzt unter dem Modul. Die Pins dafür liegen an der linken
Seite unten (Pad 14 bis 25), an der Unterkante (Pad 27 bis 46) und rechts
unten (Pad 49 bis 55). Der Wandler der Wiegezelle sitzt rechts oben (Pad
60 bis 62), diagonal gegenüber, unterhalb der Antennenkante. Wecker und
Selbsthaltung brauchen LP-GPIOs und liegen links oben.

### Entscheidung USB gegen IO-MUX

Der volle IO-MUX-Satz für RGB565 belegt GPIO33/34. Dann bliebe für USB-C
nur der OTG-Port, und Flashen ginge nur mit BOOT-Taste (Issue #19665).
Vorschlag: USB-C an USB-Serial-JTAG (GPIO33/34), Flashen und Konsole ohne
Taste. R4, R5 und R7 wandern auf GPIO38, 39 und 37, GPIO36 bleibt frei.
Damit läuft das LCD über die GPIO-Matrix. Beim ESP32-S3 läuft RGB immer
über die Matrix (rgb_lcd.rst), und dort sind 800x480 bei 16 bis 21 MHz
üblich; für den S31 ist das nicht gemessen. Die Lage der Leitungen bleibt
so, dass ein späterer Wechsel auf IO-MUX nur R4, R5, R7 und USB umlegt.

### Tabelle

| Funktion | GPIO | Pad | Seite | Begründung |
|---|---|---|---|---|
| LCD B3 bis B7 | 8 bis 12 | 14 bis 18 | links unten | IO-MUX-Lage |
| LCD G2 bis G7 | 13 bis 18 | 19 bis 24 | links unten | IO-MUX-Lage |
| LCD R3 | 19 | 25 | links unten | IO-MUX-Lage |
| LCD R4 | 38 | 49 | rechts unten | statt GPIO33 (USB) |
| LCD R5 | 39 | 50 | rechts unten | statt GPIO34 (USB) |
| LCD R6 | 35 | 44 | unten | IO-MUX-Lage |
| LCD R7 | 37 | 46 | unten | statt GPIO36 (Strapping VDD_SPI); GPIO37 ist ab Werk kein wirksamer Strapping-Pin |
| LCD PCLK | 40 | 51 | rechts unten | IO-MUX-Lage |
| LCD DE | 43 | 53 | rechts unten | IO-MUX-Lage |
| LCD HSYNC | 44 | 54 | rechts unten | IO-MUX-Lage |
| LCD VSYNC | 45 | 55 | rechts unten | IO-MUX-Lage |
| Touch SDA | 20 | 27 | unten | nahe am FPC; I2C0 |
| Touch SCL | 21 | 28 | unten | |
| Touch INT | 22 | 29 | unten | weckt aus dem Light Sleep |
| Touch RST | 23 | 30 | unten | |
| Display DISP/Reset | 24 | 31 | unten | |
| Hintergrundlicht PWM | 25 | 32 | unten | LEDC über die Matrix |
| USB D- / D+ | 33 / 34 | 42 / 43 | unten | USB-Serial-JTAG, fest |
| Drehgeber Taster | 2 | 6 | links oben | LP-GPIO, weckt aus dem Deep Sleep |
| Drehgeber A | 3 | 7 | links oben | LP-GPIO, PCNT über die Matrix, Drehen kann auch wecken |
| Drehgeber B | 4 | 10 | links oben | LP-GPIO |
| Selbsthaltung | 5 | 11 | links oben | LP-GPIO, bleibt im Deep Sleep gehalten (`SOC_RTCIO_HOLD_SUPPORTED`) |
| Ladestatus | 6 | 12 | links oben | LP-GPIO, Anstecken des Ladekabels kann wecken |
| Wandler, Variante 2 Leitungen: DOUT | 50 | 60 | rechts oben | |
| Wandler, Variante 2 Leitungen: SCLK | 51 | 61 | rechts oben | |
| Wandler, Variante I2C: SDA / SCL | 50 / 51 | 60 / 61 | rechts oben | eigener Bus I2C1 |
| Wandler, Variante I2C: DRDY | 52 | 62 | rechts oben | |
| Akkuspannung | 48 | 58 | rechts | ADC1, Teiler plus 0,1 µF ([H] S. 16) |
| Status-LED | 47 | 57 | rechts | gegen 3V3, aktiv low |
| UART0 TX / RX | 58 / 59 | 68 / 69 | rechts oben | Testpunkte, 499 Ω in TX ([H] S. 12) |
| BOOT | 61 | 71 | rechts oben | 10 kΩ nach 3V3, Testpunkt nach GND |
| JTAG | 54 bis 57 | 64 bis 67 | rechts oben | optional Testpunkte |
| frei | 0, 1, 7, 42, 46, 49, 53 | 8, 9, 13, 52, 56, 59, 63 | | 0/1 für einen 32-kHz-Quarz |
| nicht beschalten | 36, 60 | 45, 70 | | Strapping |

Anmerkungen:

- Wandler am selben Bus wie der Touch geht auch (GPIO20/21 plus DRDY auf
  GPIO52). Dann läuft der I2C-Bus aber von der Unterkante bis rechts oben
  um das Modul. Ein eigener Bus hält die Leitungen kurz.
- Die unteren Farbbits des Panels (R0 bis R2, G0 bis G1, B0 bis B2) auf GND.
- Die Logikversorgung des Panels nicht schalten, nur das Hintergrundlicht.
  Ein unversorgtes Panel belastet die Datenleitungen über seine
  Schutzdioden.
- Selbsthaltung und Taster: Der Taster muss die Versorgung einschalten und
  zugleich auf GPIO2 lesbar sein. Wie das entkoppelt wird, klärt der
  Schaltplan.
- Der Wandler darf nicht in den Antennen-Freiraum (15 mm, [H] S. 28).
- USB-Buchse und FPC-Stecker liegen beide an der Unterkante des Moduls. Ob
  die Buchse dort in das Gehäuse passt, klärt die Mechanik.
- Vor dem Schaltplan: die Zuordnung in einer Wegwerf-Firmware mit ESP-IDF
  v6.1.1 und `esp_lcd_new_rgb_panel()` bauen. Das zeigt, ob der Treiber die
  Pins annimmt.

## Testboard vor der eigenen Platine

### Empfehlung: Waveshare ESP32-S31-Touch-LCD-4.3C

- Modul ESP32-S31-WROOM-3-N16R16, 4,3 Zoll IPS 800 x 480, RGB565, Treiber
  ST7262, Touch GT911 (Produktseite waveshare.com/esp32-s31-touch-lcd-4.3c.htm;
  die Vergleichstabelle dort schreibt 800 x 400, der Rest 800 x 480).
- Preis: 45,99 bis 54,99 $ im Waveshare-Shop (Spanne, ohne Zuordnung zu den
  Varianten), 71,99 $ bei Amazon mit Gehäuse. SKUs 36107 (Board), 36105
  (BOX), 36106 (BOX-EN). Nur die BOX-Variante hat laut Produktseite einen
  Akku dabei.
- LCD auf genau den IO-MUX-Pins (GPIO8 bis 19, 33 bis 36, PCLK 40, DE 43,
  HSYNC 44, VSYNC 45). Touch: I2C auf GPIO0/1, INT GPIO2, RESET GPIO46.
  Hintergrundlicht GPIO47 (docs.waveshare.com/ESP32-S31-Touch-LCD-4.3C).
- USB-C geht über einen CH343P an UART0, der OTG-Port an einen eigenen
  MX1.25-Stecker (USB-Host). USB-Serial-JTAG ist nicht herausgeführt.
- Akku: 3,7-V-LiPo an MX1.25, Laden, Ladezustand über BQ27220.
- **Frei**: GPIO48 bis 53 auf der Leiste H4 (Pin 11 bis 16), dazu ein
  pegelgewandelter I2C auf H4 Pin 5/6.
  - 2-Leitungs-Wandler (DOUT, SCLK) und Drehgeber (A, B, Taster) brauchen 5
    der 6 Pins.
  - Ein I2C-Wandler kann an den I2C von H4, DRDY und der Drehgeber an
    GPIO48 bis 53.
- Grenze: GPIO48 bis 53 sind keine LP-GPIOs. Wecken mit dem Drehgeber-Taster
  geht auf diesem Board nur aus dem Light Sleep, nicht aus dem Deep Sleep.
- ESP-IDF-Beispiele des Herstellers zielen auf v6.1
  (github.com/waveshareteam/ESP32-S31-Touch-LCD-4.3C).

### Andere S31-Boards

- **ESP32-S31-Korvo-1** mit 4,3-Zoll-Subboard (ESP32-S3-LCD-EV-Board-SUB3,
  800 x 480, RGB565, Touch GT1151 laut esp-bsp). Mouser 62,34 $, DigiKey
  63,07 $, beide ohne Bestand (Mouser erwartet Lieferungen im Januar und
  Februar 2027). Viele Pins gehen an Audio und Kamera, eine Liste freier
  Pins gibt es nicht. Für die Waage zweite Wahl.
- **ESP32-S31-Function-CoreBoard-1** (das DevKit): Mouser 19,73 $, DigiKey
  20,33 $, ohne Bestand; laut CNX Software bei AliExpress für 19,70 $. Die
  Leiste J2 führt 26 GPIOs heraus, aber nicht GPIO8 bis 19 (Ethernet) und
  nicht 33/34 (USB). RGB565 bräuchte 20 Pins über die Matrix; für Touch,
  Drehgeber und Wandler blieben 2 Pins. Eine Adapterplatine auf ein
  40-poliges Panel lohnt sich damit nicht.

### Rückfall: ESP32-S3-Board mit 800 x 480

- **Sunton ESP32-8048S043C**: 4,3 Zoll 800 x 480, ST7262, GT911 (laut
  esp3d.io und espboards.dev, nicht vom Hersteller). Frei sind GPIO17 und
  18 (Leisten P3/P4) und der Touch-I2C GPIO19/20 auf P3. Ohne SD-Karte
  kommen GPIO11 bis 13 von P2 dazu. Das reicht für Drehgeber und Wandler.
  Preis nicht geprüft.
- Waveshare ESP32-S3-Touch-LCD-4.3C (39,99 bis 47,99 $) hat praktisch keine
  freien GPIOs, nur den I2C-Bus.
- Dieselbe Firmware mit anderem Board-Profil geht, weil `esp_lcd_rgb_panel`
  auf S3 und S31 dieselbe API hat. Anders sind nur Pins, PSRAM-Takt und das
  Fehlen von PPA und JPEG-Hardware auf dem S3. Espressif misst dort 25 statt
  52 fps (Tabelle oben).

## Risiken

- **Vorabdatenblätter.** Modul v0.7 und Chip v0.6 sind "Pre-release", die
  elektrischen Werte "preliminary and may change" ([M] S. 44, [C] S. 89).
  Das TRM ist v0.2, das OTG-Kapitel fehlt noch. Werte wie RC an EN stehen im
  Referenzschaltbild noch als "TBD" ([M] S. 62).
- **Junger Chip.** Serie seit Juli 2026, ESP-IDF-Unterstützung seit v6.1.
  Offene Issues zu Neustart-Einfrieren (#19508), RGB-Bounce-Buffer mit
  verschlüsseltem PSRAM (#19675) und OTG-Flashen (#19665). PPA in LVGL ist
  nur für den P4 als unterstützt geführt.
- **Eine einzige Variante im Bestand.** Bei JLCPCB hat nur C55371223
  (WROOM-3-N16R16V) Ware: 87 Stück, 9,1154 $ (2026-12-18). Alle anderen
  S31-Module und -Chips stehen auf 0, auch der kleinere WROOM-1. Am Bestelltag
  neu prüfen; bei Bedarf beim Lieferanten vorbestellen lassen.
- **Testboards knapp.** Korvo-1 und CoreBoard sind bei Mouser und DigiKey
  ausverkauft.
- **Widersprüche in den Unterlagen.** PSRAM 250 MHz ([C] S. 5) gegen 200 MHz
  ([C] S. 93, [M] S. 48). Strapping-Liste mit oder ohne GPIO36 ([H] S. 12
  gegen [M] S. 18).
- **Pixeltakt unbekannt.** Kein Dokument nennt das Maximum, und der
  Vorschlag oben führt das LCD über die GPIO-Matrix. Am Testboard mit
  Matrix-Pins messen, bevor die Platine bestellt wird.
- **Footprint.** Kein KiCad-Standardteil. JLCPCBs Eckpads (0,7 mm) weichen
  vom Datenblatt (0,8 mm) ab; Espressifs Keep-out lässt In2.Cu aus; Vias
  im Thermalpad ohne Maße.
- **Lötbild.** LGA mit 99 Pads und Thermalpad aus 9 Feldern: von Hand nicht
  zu löten oder nachzuarbeiten, Lötstellen nur per Röntgen prüfbar.
- **Größe.** 22 x 30 mm plus Antennenfreiraum, deutlich mehr als der S3-
  WROOM-1 (18 x 25,5 mm). Das Gehäuse muss das tragen.
- **Antenne.** Seite des Speisepunkts beim WROOM-3 nicht ausdrücklich
  dokumentiert; Maße für die Variante "nur kupferfreie Zone" fehlen.
- **Funkzulassung** (CE/RED) des WROOM-3 nicht geprüft.
- **Akku und Reset.** Mit LiPo und langsamen Flanken empfiehlt Espressif
  einen Spannungswächter auf EN ([H] S. 8).
