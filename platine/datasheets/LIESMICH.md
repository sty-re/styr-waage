# Datenblätter der Platine

Die Datenblätter liegen nicht im Repo, weil die Hersteller ihre
Weitergabe nicht erlauben. Diese Liste nennt jedes Datenblatt, auf das sich die
Doku und die Skripte beziehen, mit seiner Quelle. Seitenangaben in der
Doku gelten für die hier genannten Fassungen.

PDFs in diesem Ordner ignoriert git. Wer sie lokal braucht, legt sie hier ab.

## Teile von LCSC

Das Skript lädt sie über die Teile-API von JLCPCB in diesen Ordner:

```sh
cd platine
python scripts/checks/fetch_datasheets.py C77801 C71045 ...
```

Die Dateien heißen dann `lcsc_<C-Nummer>_<Hersteller>-<Teil>_<C-Nummer>.pdf`.

| C-Nummer | Teil | Hersteller |
|---|---|---|
| [C2128](https://www.lcsc.com/product-detail/C2128.html) | 1N4148WS | Jiangsu Changjing Electronics |
| [C7519](https://www.lcsc.com/product-detail/C7519.html) | USBLC6-2SC6 | STMicroelectronics |
| [C8545](https://www.lcsc.com/product-detail/C8545.html) | 2N7002 | Jiangsu Changjing Electronics |
| [C8598](https://www.lcsc.com/product-detail/C8598.html) | B5819W SL | Jiangsu Changjing Electronics |
| [C12044](https://www.lcsc.com/product-detail/C12044.html) | TP4057 | Toppower (NanJing Extension Microelectronics) |
| [C14996](https://www.lcsc.com/product-detail/C14996.html) | SS210 | MDD (Microdiode Semiconductor) |
| [C15127](https://www.lcsc.com/product-detail/C15127.html) | AO3401A | Alpha & Omega Semiconductor |
| [C16581](https://www.lcsc.com/product-detail/C16581.html) | TP4056 | Toppower (NanJing Extension Microelectronics) |
| [C27919](https://www.lcsc.com/product-detail/C27919.html) | ADS1232IPWR | Texas Instruments |
| [C43656](https://www.lcsc.com/product-detail/C43656.html) | HX711 | Avia Semiconductor |
| [C47773](https://www.lcsc.com/product-detail/C47773.html) | RT9013-33GB | Richtek |
| [C48263](https://www.lcsc.com/product-detail/C48263.html) | ADS1220IPWR | Texas Instruments |
| [C54313](https://www.lcsc.com/product-detail/C54313.html) | BQ24074RGTR | Texas Instruments |
| [C70288](https://www.lcsc.com/product-detail/C70288.html) | TPS3422EGDRYR | Texas Instruments |
| [C71045](https://www.lcsc.com/product-detail/C71045.html) | TPS61169DCKR | Texas Instruments |
| [C77801](https://www.lcsc.com/product-detail/C77801.html) | CS1237 | Chipsea |
| [C80628](https://www.lcsc.com/product-detail/C80628.html) | XB5353A | XySemi |
| [C81829](https://www.lcsc.com/product-detail/C81829.html) | CS1238 | Chipsea |
| [C107309](https://www.lcsc.com/product-detail/C107309.html) | SY7200AABC | Silergy |
| [C112349](https://www.lcsc.com/product-detail/C112349.html) | EC12D1524403 | Alps Alpine |
| [C118237](https://www.lcsc.com/product-detail/C118237.html) | HX712 | Avia Semiconductor |
| [C132016](https://www.lcsc.com/product-detail/C132016.html) | TLV803SDBZR | Texas Instruments |
| [C141836](https://www.lcsc.com/product-detail/C141836.html) | TLV62569DBVR | Texas Instruments |
| [C160354](https://www.lcsc.com/product-detail/C160354.html) | B4B-PH-SM4-TB(LF)(SN) | JST |
| [C165948](https://www.lcsc.com/product-detail/C165948.html) | TYPE-C-31-M-12 | Korean Hroparts Elec |
| [C181786](https://www.lcsc.com/product-detail/C181786.html) | MT9284CS6 | Xi'an Aerosemi |
| [C209762](https://www.lcsc.com/product-detail/C209762.html) | EC11J1525402 | Alps Alpine |
| [C351410](https://www.lcsc.com/product-detail/C351410.html) | DW01A | PUOLOP |
| [C361165](https://www.lcsc.com/product-detail/C361165.html) | EC11E1834403 | Alps Alpine |
| [C404027](https://www.lcsc.com/product-detail/C404027.html) | TLV75533PDBVR | Texas Instruments |
| [C486034](https://www.lcsc.com/product-detail/C486034.html) | ADS1231IDR | Texas Instruments |
| [C601080](https://www.lcsc.com/product-detail/C601080.html) | TM7711 | Titan Micro Electronics |
| [C605432](https://www.lcsc.com/product-detail/C605432.html) | IP2312U-VSET | Injoinic |
| [C841192](https://www.lcsc.com/product-detail/C841192.html) | RT9080-33GJ5 | Richtek |
| [C2614351](https://www.lcsc.com/product-detail/C2614351.html) | NAU7802SGI | Nuvoton |
| [C2830320](https://www.lcsc.com/product-detail/C2830320.html) | FS8205A | Tech Public |
| [C2856837](https://www.lcsc.com/product-detail/C2856837.html) | FPC-05FB-40PH20 | XUNPU |
| [C2869734](https://www.lcsc.com/product-detail/C2869734.html) | LM66100DCKR | Texas Instruments |
| [C2906290](https://www.lcsc.com/product-detail/C2906290.html) | TYPE-C-16P-CB1.6-073 | Shou Han |
| [C2913202](https://www.lcsc.com/product-detail/C2913202.html) | ESP32-S3-WROOM-1-N16R8 | Espressif |
| [C2913206](https://www.lcsc.com/product-detail/C2913206.html) | ESP32-S3-MINI-1-N8 | Espressif |
| [C2925423](https://www.lcsc.com/product-detail/C2925423.html) | SIQ-02FVS3 | Mitsumi Electric |
| [C5123095](https://www.lcsc.com/product-detail/C5123095.html) | KH-FPC1.0-H2.0SMT-6P-QCHF | Shenzhen Kinghelm |
| [C5455585](https://www.lcsc.com/product-detail/C5455585.html) | ETA6003Q3Q | ETA Solutions |
| [C7420376](https://www.lcsc.com/product-detail/C7420376.html) | SRV05-4 | hongjiacheng |
| [C20615829](https://www.lcsc.com/product-detail/C20615829.html) | SRV05-4A | hongjiacheng |

## Espressif

Von [documentation.espressif.com](https://documentation.espressif.com/) bzw.
[docs.espressif.com](https://docs.espressif.com/). Fassungen und Kürzel stehen in
`docs/modul.md` unter Quellen.

| Datei | Dokument |
|---|---|
| `espressif_esp32-s31-wroom-3_datasheet_v0.7.pdf` | ESP32-S31-WROOM-3 & WROOM-3U Datasheet, v0.7 |
| `espressif_esp32-s31_datasheet_v0.6.pdf` | ESP32-S31 Series Datasheet, v0.6 |
| `espressif_esp32-s31_hardware_design_guidelines_v0.4.pdf` | ESP32-S31 Hardware Design Guidelines, v0.4 |
| `espressif_esp32-s31-wroom-1_datasheet_v0.5.pdf` | ESP32-S31-WROOM-1 & WROOM-1U Datasheet, v0.5 |

## Texas Instruments

| Datei | Teil | Quelle |
|---|---|---|
| `ti_tlv803e.pdf` | TLV803E (Spannungswächter, gebaut als TLV803EA30) | [ti.com/product/TLV803E](https://www.ti.com/product/TLV803E) |
| `ti_tps2116.pdf` | TPS2116 (Power-Mux) | [ti.com/product/TPS2116](https://www.ti.com/product/TPS2116) |
