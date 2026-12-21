# Bestellliste für fünf Waagen

Preise vom 2026-12-18, Flachkabel vom 2026-12-20, Wiegezelle (8 kg), Wiegeplatten, Überlastbügel und Kleber vom 2026-12-21, ohne Versand, Zoll und Einfuhrumsatzsteuer.
Dollarpreise sind netto. Bei Europreisen steht dabei, ob netto oder brutto.
Woher jede Zahl stammt, steht in [zukaufteile.md](zukaufteile.md),
[display.md](display.md) und im Abschnitt Kosten von
[platine/bestellen.md](../platine/bestellen.md).

Vor der Bestellung der Platinen wird die erste Wiegezelle am Testboard
gemessen ([zukaufteile.md](zukaufteile.md), Entscheidung zur Wiegezelle).

## Zum Messen vorab

| Teil | Menge | Shop | Preis |
|---|---|---|---|
| Testboard Waveshare ESP32-S31-Touch-LCD-4.3C, ohne Gehäuse | 1 | [waveshare.com](https://www.waveshare.com/esp32-s31-touch-lcd-4.3c.htm), auch [Amazon.de](https://www.amazon.de/-/en/Waveshare/dp/B0HQJ9BMKR) | 45,99 $ |
| Wiegezelle YZC-1B, 8 kg | 1 | siehe Wiegezelle unten | ab 6,39 € |

## Platinen bei JLCPCB

Bestellt wird über [cart.jlcpcb.com/quote](https://cart.jlcpcb.com/quote).
Dateien und Einstellungen stehen in [platine/bestellen.md](../platine/bestellen.md).

| Platine | Menge | Dateien | Preis |
|---|---|---|---|
| Hauptplatine, 4 Lagen, ENIG, Standard-Bestückung | 5 | `platine/fab/jlcpcb-order/` | 186,10 $ |
| Rückplatine, 2 Lagen, HASL bleifrei, Economic-Bestückung | 5 | `platine/fab/jlcpcb-order-rueck/` | 45,01 $ |

Der Preis der Hauptplatine ist eine Untergrenze: Die 4-Lagen-Leiterplatte
ist nur mit ihrem Flächenanteil gerechnet, den Preis nennt erst das
Angebot. Vom Modul
[C55371223](https://jlcpcb.com/partdetail/C55371223)
waren 12 Stück da, fünf Geräte brauchen 6.

## Elektronik

| Teil | Menge | Shop | Einzelpreis | Summe |
|---|---|---|---|---|
| Display Newhaven NHD-4.3-800480CF-ASXP-CTP, Revision Rev3A | 5 | [Newhaven](https://newhavendisplay.com/4-3-inch-ips-capacitive-tft/), sonst [DigiKey](https://www.digikey.de/de/products/result?keywords=NHD-4.3-800480CF-ASXP-CTP) für 65,74 € | 50,70 € netto | 253,50 € |
| Flachkabel Molex 0151670419, 24 Leiter, 305 mm | 5 | [DigiKey WM16432-ND](https://www.digikey.de/de/products/result?keywords=WM16432-ND) | 2,54 € netto | 12,70 € |
| Drehgeber Alps EC12D1524403 | 5 | [DigiKey](https://www.digikey.de/de/products/detail/alps-alpine/EC12D1524403/19529174) | 1,72 € netto | 8,60 € |
| Lautsprecher FUET FS3020MS0820-H4.7-P2.0-L150 | 5 | [LCSC C20613571](https://www.lcsc.com/product-detail/C20613571.html) | 1,36 $ | 6,80 $ |
| Akku LP103450, 2000 mAh, mit Schutzplatine | 5 | [Eckstein ZB07009](https://eckstein-shop.de/LiPo-Akku-Lithium-Ion-Polymer-Batterie-37V-2000mAh-mit-JST-PHR-2-Stecker-LP103450-EN) | 8,75 € brutto | 43,75 € |

Ab 10 Drehgebern kostet das Stück 1,384 € netto. Display, Kabel und
Drehgeber zusammen liegen bei DigiKey über der Grenze für freien Versand
(75 €).

## Wiegezelle

Bauform Single-Point, 130 × 30 × 22 mm, 4 × M6, 2 mV/V, Nennlast 8 kg (Fallback 10 kg). Für CZL601 / YZC-1B in 8 kg oder 10 kg gibt es keinen deutschen Shop mit eigenem Bestand (Tinkerforge führt die CZL601 nur in 20 und 100 kg). Auf AliExpress findet sich die 8-kg-Stufe unter **YZC-1B**; die Angebote unter **CZL601** springen dort von 6 auf 10 kg. Bei den Prüfklasse-C3-Zellen führen sowohl Sauter (CP 8-3P1) als auch Zemic (L6D-C3-8kg-0.4B) exakt 8 kg in derselben Bauform.

### Bezugsquellen (geprüft 2026-12-21)

| Zelle, Nennlast | Shop, Artikelnummer | Preis 1 Stück | Preis 5 Stück | Bestand / Lieferzeit | Stand |
|---|---|---|---|---|---|
| YZC-1B, 8 kg | [AliExpress Suche YZC-1B 8 kg](https://www.aliexpress.com/w/wholesale-yzc%25252d1b-8kg.html), günstigster Treffer Art.-ID `32761830501` (weitere: `1005006085562889` ab 12,69 €, `1005006026824756` ab 14,70 €) | **offen** (Such-Startpreis ab 6,39 €; Artikelseite ohne Login nicht lesbar, Variantenpreis 8 kg nicht abrufbar) | **offen** (rechnerisch ab 31,95 € zzgl. Einfuhrabgaben) | **offen** (Angebote aktiv) | 2026-12-21 |
| YZC-1B / CZL601, 10 kg (Fallback) | [AliExpress Suche YZC-1B 10 kg](https://www.aliexpress.com/w/wholesale-yzc%25252d1b-10kg.html) (`32761830501`), [Suche CZL601 10 kg](https://www.aliexpress.com/w/wholesale-czl601-10kg.html) (`1005007658937664`, andere 11,69 bis 21,19 €) | **offen** (Startpreis ab 6,39 € YZC-1B bzw. ab 6,89 € CZL601; Variantenpreis 10 kg nicht abrufbar) | **offen** (rechnerisch ab 31,95 € bzw. 34,45 € zzgl. Einfuhrabgaben) | **offen** (Angebote aktiv) | 2026-12-21 |
| CZL601, 3 bis 120 kg (Hersteller) | [HLH bei Made-in-China](https://hlhsensor.en.made-in-china.com/product/CXJxgnulabkh/China-Single-Point-Load-Cell-CZL601-.html), Modell `CZL601` | **offen** (MOQ 100 Stück; 3,50 $ netto ab 100 Stück) | **offen** (unter MOQ nur auf Anfrage) | auf Anfrage | 2026-12-21 |
| Sauter CP 8-3P1, 8 kg, OIML C3 | [kern-waagen.shop](https://www.kern-waagen.shop/guenstig-kaufen/messzelle-sauter-cp-8-3p1-68984/), SKU `CP 8-3P1`, GTIN `4045761221154` (direkt bei [kern-sohn.com](https://www.kern-sohn.com/shop/de/produkte/messtechnik-bauteile/messzellen/cp-8-3p1/) 60,00 € netto) | 54,00 € netto (64,26 € brutto) | 270,00 € netto (321,30 € brutto), keine Mengenstaffel | auf Lager, Lieferzeit 1 Tag | 2026-12-21 |
| Sauter CP 10-3P1, 10 kg, OIML C3 (Fallback) | [kern-waagen.shop](https://www.kern-waagen.shop/guenstig-kaufen/messzelle-sauter-cp-10-3p1-68985/), SKU `CP 10-3P1`, GTIN `4045761221161` (6 kg [`CP 6-3P1`](https://www.kern-waagen.shop/guenstig-kaufen/messzelle-sauter-cp-6-3p1-68983/) zum selben Preis) | 54,00 € netto (64,26 € brutto) | 270,00 € netto (321,30 € brutto) | auf Lager, Lieferzeit 1 Tag | 2026-12-21 |
| Zemic L6D-C3-8kg-0.4B, 8 kg, OIML C3 | [Essmann](https://www.essmann-shop.com/single-point-waegezelle-zemic-l6d-c3-8kg-0.4b/11250492), Art.-Nr. `11250492` ([Zemic Europe](https://www.zemiceurope.com/en/l6d) listet `L6D-C3-8kg-0.4B` ohne Preisangabe und ohne Lager-Hinweis) | 56,60 € netto (67,35 € brutto) | 283,00 € netto (336,77 € brutto), keine Mengenstaffel | Lieferzeit 2 bis 5 Tage | 2026-12-21 |
| Zemic L6D-C3-10kg-0.4B, 10 kg, OIML C3 (Fallback) | [Essmann](https://www.essmann-shop.com/single-point-waegezelle-zemic-l6d-c3-10kg-0.4b/11250493), Art.-Nr. `11250493` ([Zemic Europe](https://www.zemiceurope.com/en/l6d): `In stock`, Preis nur auf Anfrage) | 56,60 € netto (67,35 € brutto) | 283,00 € netto (336,77 € brutto) | Lieferzeit 2 bis 5 Tage | 2026-12-21 |
| Tedea-Huntleigh 1022, 7 kg oder 10 kg (Referenz, kein 8 kg) | RS Components, Farnell, Mouser | **offen** (RS und Farnell blockierten den Seitenabruf mit HTTP 403, Mouser lehnte den Zugriff ab; kein offener EU-Shoppreis abrufbar) | **offen** | **offen** | 2026-12-21 |
| HBM / HBK PW6C, 10 kg (Referenz, kein 8 kg) | [HBM / HBK](https://www.hbm.cz/en/produkty/kategorie/pw6c/), Bestell-Nr. `1-PW6CMR/10KG-1` | **offen** (B2B-Anfrage ohne öffentlichen Shoppreis; `hbkworld.com` gab HTTP 403 zurück) | **offen** | **offen** | 2026-12-21 |

Vor dem Kauf bei AliExpress im Angebot unbedingt die Bauform 130 × 30 × 22 mm, 4 × M6 und die Variante 8 kg (bzw. 10 kg) prüfen. Bei Tedea 1022 (3 bis 7 kg) und HBM PW6C (1,5 bis 30 kg) ist der Balken 25,4 mm statt 30 mm breit; das Lochbild (4 × M6, 106 × 15 mm) stimmt mit der L6D überein, die Tedea 1022 ab 10 kg ist wieder 30 mm breit.

### Datenblattwerte der 8-kg- und 10-kg-Zellen

| Kennwert | CZL601 (HLH-Seite) | Sauter CP 8-3P1 / CP 10-3P1 | Zemic L6D C3 (8 / 10 kg) | Tedea-Huntleigh 1022 C3 (7 / 10 kg) | HBM PW6C C3MR (10 kg) |
|---|---|---|---|---|---|
| Kennwert (mV/V) | 2,0 ± 5 % | 2,0 ± 0,2 | 2,0 ± 0,2 | 2,0 ± 0,2 | 2,2 ± 0,2 |
| Gesamtfehler / Klasse | NL/Hyst./Wdh. je 0,02 %FS, kein Prüfschein | OIML C3, 0,023 %FS | OIML C3, ≤ ± 0,020 %FS | OIML C3, ± 0,020 %RO | OIML C3MR (dlin / dhy je ± 0,0166 %) |
| Kriechen (30 min) | 0,02 %FS | ≤ ± 0,0167 %FS | ≤ ± 0,0245 %FS | ± 0,0170 % Last (Nullrückkehr) | ± 0,0166 % (MDLOR) |
| TK Kennwert | 0,02 %FS/10 °C | ≤ ± 0,0175 %FS/10 °C | ≤ ± 0,0175 %FS/10 °C | ± 0,010 %/10 °C (± 0,0010 %/°C) | ± 0,0175 %/10 K (+20…+40 °C), ± 0,0117 % (−10…+20 °C) |
| TK Null | 0,03 %FS/10 °C | ≤ ± 0,02 %FS/10 °C | ≤ ± 0,014 %FS/10 °C | ± 0,023 %/10 °C (± 0,0023 %/°C) | ± 0,0140 %/10 K |
| Sichere Überlast / Bruch | 150 % / 200 % | 150 % / 300 % | 150 % / 300 % (Nr. 2015.04 L6D Rev8, S. 2) | 150 % / 300 % | 150 % / 300 % |
| Durchbiegung bei Nennlast | **offen** | **offen** | 0,6 bis 0,7 mm (5 bis 15 kg) | **offen** | < 0,5 mm |
| Brücke ein / aus (Ω) | 400 ± 10 / 350 ± 3 | 409 ± 6 / 350 ± 3 | 406 ± 6 / 350 ± 3 | 415 ± 15 / 350 ± 3 | 300…500 / 300…500 |
| Datenblatt | [HLH Produktseite](https://hlhsensor.en.made-in-china.com/product/CXJxgnulabkh/China-Single-Point-Load-Cell-CZL601-.html) | [TD_CP-8-3P1_de.pdf](https://docs.kern-sohn.de/marketing-data/17_Technical_Datasheet/TD_CP-8-3P1_de.pdf), [TD_CP-10-3P1_de.pdf](https://docs.kern-sohn.de/marketing-data/17_Technical_Datasheet/TD_CP-10-3P1_de.pdf) | [L6D_Datasheet_DE.pdf](https://www.zemiceurope.com/media/Documentation/L6D_Datasheet_DE.pdf) | [Model 1022 PDF](https://intertechnology.com/Tedea_Huntleigh/pdfs/1022.pdf), [Farnell PDF](https://www.farnell.com/datasheets/513807.pdf) | [PW6C Datenblatt B01994](https://www.zemicloadcell.com/sensortek-hbm-hbk/sensortek-hbm-hbk/dosyalar/8fb7b692e59908f233f5.pdf) |

## Gehäuse und Kleinteile

Die Menge ist der Bedarf für fünf Geräte, der Preis gilt für die
Packung, die ihn deckt.

| Teil | Bedarf | Shop | Packung | Preis |
|---|---|---|---|---|
| Filament Prusament PETG, 737 g je Gerät | 3,69 kg | [prusa3d.com](https://www.prusa3d.com/de/produkt/prusament-petg-prusa-galaxy-black-1kg/) | 4 Rollen zu 1 kg | 112,16 € brutto |
| Gewindeeinsatz ruthex RX-M3x5.7 | 70 | [ruthex](https://www.ruthex.de/en/products/ruthex-gewindeeinsatz-m3-100-stuck-rx-m3x5-7-messing-gewindebuchsen) | 100 Stück | 8,99 € |
| Gewindeeinsatz ruthex RX-M3Sx4.0 | 10 | [igo3D](https://www.igo3d.com/en/ruthex-m3-threaded-insert-short-100-pieces-rx-m3sx40-brass-threaded-bushings-en) | 100 Stück | 8,99 € |
| Schraube ISO 14583 M3 × 8, A2 | 165 | [schraubenking](https://www.schraubenking-shop.de/M3-x-8mm-Linsenkopfschrauben-TX-ISO14583-Edelstahl-A2-P004281) | 2 × 100 Stück | 3,78 € |
| Senkschraube ISO 10642 M6 × 16, 10.9 | 20 | [aluxprofil](https://www.aluxprofil.de/senkschraube-innensechskant-m6x16/a3689) | 20 Stück | 2,20 € |
| Scheibe ISO 7093-1 M3, 9 × 0,8 mm, A2 | 20 | [schraubenbude](https://www.schraubenbude.de/scheiben/grosse-unterlegscheiben-din-9021/grosse-unterlegscheiben-din-9021-a2-edelstahl/grosse-scheiben-din-9021/-iso-7093-a2-edelstahl-m3-32x9x08mm-500-stueck.html) | 500 Stück | 2,88 € |
| Scheibenmagnet N42, 10 × 3 mm | 10 | [supermagnete S-10-03-N](https://www.supermagnete.de/scheibenmagnete-neodym/scheibenmagnet-10mm-3mm_S-10-03-N) | 10 Stück | 5,00 € |
| AlMg3-Blech 4 mm, für 5 Aluplatten am Lastende, 26 × 31 mm | 100 × 100 mm | [metallstore24](https://www.metallstore24.de/aluminium-blech-4-mm) | Zuschnitt | ab 4,43 € |
| AlMg3-Blech 1,5 mm, für 5 Zwischenlagen, 25 × 27 mm | 100 × 100 mm | [metallstore24](https://metallstore24.de/aluminium-blech-1,5-mm), Art.-Nr. 11.10.015Z | Zuschnitt | 3,61 € (Mindestpreis) |
| Überlastbügel: U-Baustahl 40 × 40 × 3, 156 mm je Gerät | 5 × 156 mm | [Stahl-Shop24](https://www.stahl-shop24.de/Stahl/U-Profile/U-Baustahl/40x40x3-mm/), "U - Baustahl 40x40x3mm 1000mm" | 1000 mm | 7,16 € |
| Zinkspray für den Bügel | 1 Dose | [Öl-Engel](https://oel-engel.de/presto-Zink-Spray-400-ml), presto Zink Spray 400 ml, Art.-Nr. 308035 | 400 ml | 14,08 € |
| Madenschraube ISO 4026 M6 × 6, A2 (Anschlag unten) | 10 | [stahl24.eu](https://www.stahl24.eu/Edelstahlkomponenten/Glas-Punkthalter/Zubehoer-Glas-Punkthalter/Gewindestift-Edelstahl-A2-M6-x-6-mm-DIN-913-ISO-4026::2000017623.html), Art.-Nr. 88.1158299.240.6 | Stück | 10 × 0,35 € = 3,50 € |
| Linsenkopfschraube ISO 7380 M6 × 12, 10.9 (Anschlag oben) | 10 | [aluxprofil](https://www.aluxprofil.de/linsenkopfschrauben-iso-7380-m6x12/a3821), Art.-Nr. ISO 7380-M6x12 | Stück | 10 × 0,12 € = 1,20 € |
| Schraubensicherung Loctite 243, mittelfest | 1 | [adhesive-store](https://www.adhesive-store.de/eshop/p/loctite-243-43/) | 5 ml | 6,58 € |
| Füße 3M Bumpon SJ5744, schwarz | 20 | [Newark](https://www.newark.com/3m/sj-5744-black/bumpon-protective-feet-bumpers/dp/95B2997) | Bogen zu 40 Stück | 9,56 $ |
| Kabelbinder 2,5 × 100 mm, schwarz | 15 | [reichelt](https://www.reichelt.com/de/en/shop/product/cable_tie_100_x_2_5_mm_packaging_unit_100_black-361852) | 100 Stück | 1,00 € |

supermagnete liefert erst ab 20 € Bestellwert. Bei Stahl-Shop24 gibt es
das U-Profil nur in festen Längen (500 bis 2000 mm); "40x40x3" am Teil
nachmessen: Gerechnet ist mit 40 mm Steg und 40 mm Schenkeln. Die
Madenschrauben und Linsenköpfe gab es in keinem Shop mit Polyamid-Klemmteil;
Loctite 243 ersetzt es und lässt sich zum Nachstellen lösen. Die Front ist im Konzept
dunkler als das Gehäuse, eine der vier Rollen ist dann Jet Black.

## Wiegeplatten

Zielmaß ist 192 × 174 mm mit vier Eckenradien R15 (Nettofläche 332,15 cm²; Rechteck ohne Radien 334,08 cm²). Alle Preise und Verfügbarkeiten wurden am 2026-12-21 auf den Shopseiten bzw. über deren Live-Kalkulatoren geprüft.

### Aluminiumplatte (192 × 174 mm, 4 mm und 3 mm)

Eine Platte aus AlMg3 (EN AW-5754, Dichte 2,66 g/cm³) mit vier Eckenradien R15 wiegt in 4 mm **353 g** und in 3 mm **265 g**. Bandeloxiertes Blech führen die Zuschnittshops üblicherweise nur bis 3 mm und aus AlMg1 (EN AW-5005) statt AlMg3; die Schnittkanten bleiben dabei blank. Für nachträglich komplett eloxierte Laserteile aus 4 mm AlMg3 geben deutsche Online-Laserdienste Preise erst nach CAD-Upload und Anmeldung aus.

| Verfahren, Werkstoff, Stärke | Shop, Artikelnummer | Kontur R15 / Oberfläche | Preis 1 Stück | Preis 5 Stück | Bestand / Lieferzeit | Stand |
|---|---|---|---|---|---|---|
| Laserschnitt AlMg3, 4 mm | [ProKilo Laser](https://laser.prokilo.de/), Standardteil Rechteck `192 × 174, R15` | ja (4 × R15), entgratet kostenlos, walzblank (kein Eloxieren) | 17,38 € netto (20,68 € brutto) Standard; 18,30 € netto Schnell | 39,25 € netto (46,71 € brutto; 7,85 € netto/Stk., 10 % Rabatt) Standard; 41,35 € netto Schnell | Fertigung 13–15 AT Standard (9–11 AT Schnell) | 2026-12-21 |
| Laserschnitt AlMg3, 3 mm (Vergleich) | [ProKilo Laser](https://laser.prokilo.de/), Standardteil Rechteck `192 × 174, R15` | ja (4 × R15), entgratet kostenlos, walzblank | 16,00 € netto (19,04 € brutto) Standard; 16,84 € netto Schnell | 33,00 € netto (39,27 € brutto; 6,60 € netto/Stk.) Standard; 34,75 € netto Schnell | Fertigung 13–15 AT Standard (9–11 AT Schnell) | 2026-12-21 |
| Laserschnitt / Wasserstrahl AlMg3, 4 mm, mit Eloxieren | [Laserhub](https://laserhub.com/blech/laserteile/), [DeinLaserteil](https://www.deinlaserteil.de/), [Laserteile4you](https://www.laserteile4you.de/), [OSJET](https://osjet.de/) | ja (DXF), Laserhub bietet AlMg3 (3.3535), Entgraten, Kantenverrunden und Eloxieren an | **offen** (Preis erst nach DXF-Upload bzw. Login) | **offen** | OSJET Standard 9 AT; sonst nach Upload | 2026-12-21 |
| Rechteck-Zuschnitt AlMg3, 4 mm | [metallstore24](https://www.metallstore24.de/aluminium-blech-4-mm), Art.-Nr. `11.10.040Z` | nein (Rechteck ± 1 mm, R15 selbst feilen), walzblank, nicht entgratet | 11,44 € netto (13,61 € brutto) | 57,18 € netto (68,05 € brutto), keine Mengenstaffel | 413 auf Lager, 1–2 Werktage | 2026-12-21 |
| Rechteck-Zuschnitt AlMg3, 3 mm | [metallstore24](https://www.metallstore24.de/aluminium-blech-3-mm), Art.-Nr. `11.10.030Z` | nein (Rechteck ± 1 mm), walzblank | 9,23 € netto (10,99 € brutto) | 46,16 € netto (54,95 € brutto) | 318 auf Lager, 1–2 Werktage | 2026-12-21 |
| Rechteck-Zuschnitt AlMg1 eloxiert, 3 mm | [metallstore24](https://www.metallstore24.de/aluminium-blech-eloxiert-3-mm), Art.-Nr. `10.10.030Z` | nein (Rechteck ± 1 mm), EN AW-5005 bandeloxiert E6/EV1, Schnittkanten blank (4 mm eloxiert nicht im Shop) | 9,50 € netto (11,30 € brutto) | 47,49 € netto (56,50 € brutto) | sofort verfügbar, 1–2 Werktage | 2026-12-21 |
| Rechteck-Zuschnitt AlMg3, 4 mm | [Metallparadies](https://www.metallparadies.de/alublech-4mm.html), Art.-Nr. `AlMg3-40-1` | nein (Rechteck ± 2 mm; „Ecken leicht abrunden“ + 4,00 € ohne Radiusangabe), roh oder entgratet (+ 3,00 €) | 8,24 € brutto roh; 11,24 € brutto entgratet | 41,20 € brutto roh; 56,20 € brutto entgratet | 8–10 Werktage | 2026-12-21 |
| Rechteck-Zuschnitt AlMg3, 3 mm | [Metallparadies](https://www.metallparadies.de/alublech-3mm.html), Art.-Nr. `AlMg3-30-1` | nein (Rechteck ± 2 mm), roh oder entgratet (+ 3,00 €) | 6,96 € brutto roh; 9,96 € brutto entgratet | 34,80 € brutto roh; 49,80 € brutto entgratet | 8–10 Werktage | 2026-12-21 |
| Rechteck-Zuschnitt AlMg1 eloxiert, 3 mm | [Stahlog](https://stahlog.de/produkt/aluminiumblech-eloxiert-3mm/), ohne SKU | nein (Rechteck), EN AW-5005 eloxiert E6/EV1, foliert, Schnittkanten blank (4 mm eloxiert nicht im Shop) | 11,37 € brutto | 52,30 € brutto (10,46 € brutto/Stk., 8 % Rabatt ab 5 Stk.) | auf Lager, 2–3 Werktage | 2026-12-21 |
| Rechteck-Zuschnitt Al99,5, 4 mm / 3 mm (Vergleich, weicher als AlMg3) | [Stahlog 4 mm](https://stahlog.de/produkt/4mm-aluminiumblech/), [3 mm](https://stahlog.de/produkt/3mm-aluminiumblech/), ohne SKU | nein (Rechteck), EN AW-1050A foliert | 10,55 € brutto (4 mm) / 8,70 € brutto (3 mm) | 48,55 € brutto (4 mm) / 40,05 € brutto (3 mm) | auf Lager, 2–3 Werktage | 2026-12-21 |

### Steinplatte (192 × 174 × 10 mm, Granit, Schiefer, Keramik / Sinterstein)

#### Dichte und Plattengewicht (192 × 174 mm, 4 × R15, Fläche 332,15 cm²)

| Material | Dichte (g/cm³) | Gewicht bei 10 mm | Gewicht bei Alternativstärke | Quelle Dichte |
|---|---|---|---|---|
| Granit (hell/mittel) | 2,65 bis 2,85 (typ. 2,75) | 880 bis 947 g (typ. 913 g) | 20 mm: ca. 1 830 g | DIN / Gesteinskunde (Mittelwert 2,75 g/cm³) |
| Nero Assoluto (Gabbro / „schwarzer Granit“) | 2,95 bis 3,00 | 980 bis 996 g (ca. 990 g) | 20 mm: ca. 1 980 g | Naturstein-Kennwerte (MyMarmor rechnet 56 kg/m² bei 20 mm = 2,80 g/cm³) |
| Schiefer (Ton-/Naturschiefer) | 2,70 bis 2,80 (typ. 2,75) | 897 bis 930 g (typ. 913 g) | 5 mm: ca. 457 g | DIN / Gesteinskunde |
| Keramik / Sinterstein (Neolith, Dekton) | 2,40 bis 2,61 (Neolith 2,40; Dekton 2,50 bis 2,61) | 797 bis 867 g (ca. 830 g) | 6 mm: ca. 500 g; 8 mm: ca. 665 g; 12 mm: ca. 1 000 g | Hersteller-TDS (ISO 10545-3: Neolith 2,4 g/cm³, Dekton 2,50–2,61 g/cm³) |

Eine 10-mm-Steinplatte wiegt rund 0,8 bis 1,0 kg (mit 3D-gedrucktem Träger etwa 1,1 bis 1,2 kg Vorlast). Eine 20-mm-Granitplatte bringt allein knapp 2 kg auf die Zelle.

**Entscheidung:** Granit 10 mm, als Fertigplatte 20 × 30 × 1 cm (Marmor Heil, Nero Assoluto geschliffen, 19,90 € brutto, unten) gekauft und beim Steinmetz auf 192 × 174 mm mit vier Radien R15 und Fasen zugeschnitten. Was der Steinmetz verlangt, ist eine Anfrage (**offen**). Ersatz ohne Steinmetz: Schiefer 10 mm nach Maß von Schiefershop24 (8,59 € brutto), Ecken von Hand runden, Oberseite spaltrau. Begründung in [zukaufteile.md](zukaufteile.md), Abschnitt 6.

#### Zuschnitt nach Maß und Fertigplatten (geprüft 2026-12-21)

Deutsche Naturstein-Zuschnittshops führen Granit im Konfigurator fast immer erst ab **20 mm** Stärke und rechnen kleine Platten über Mindestflächen (0,20 m²) oder Mindestbestellwerte ab. Schiefer ist ab **5 und 10 mm** als günstiger Maßzuschnitt verfügbar, allerdings ohne R15-Eckenradien und mit spaltrauer Oberseite. Sinterstein/Keramik (6 bis 12 mm) bieten Arbeitsplatten-Shops online meist erst ab Küchenplatten-Mindestmaßen oder nur auf Anfrage an.

| Material, Art | Shop, Artikelnummer | Min. Stärke | Eckenradius R15 / Kanten | Preis 1 Stück | Preis 5 Stück | Bestand / Lieferzeit | Stand |
|---|---|---|---|---|---|---|---|
| Schiefer, Zuschnitt 192 × 174 × 10 mm | [Schiefershop24](https://www.schiefershop24.com/sondermasse/sondermasse-fuer-tisch/4/schieferplatte-sondermass-rechteck?c=35), Art.-Nr. `Z_SWprofil1000` | 5 mm (wahlweise 5 oder 10 mm) | nein (nur Rechteck/Rund/Oval/Achteck); Kante glatt (gesägt/geschliffen), Oberseite spaltrau, Unterseite bei 10 mm gesägt | 8,59 € brutto (10 mm glatt); 7,19 € brutto (5 mm glatt); 12,13 € brutto (10 mm rustikal) | 42,96 € brutto (10 mm glatt); 35,94 € brutto (5 mm glatt) | versandbereit in ca. 3–5 Tagen | 2026-12-21 |
| Granit Nero Assoluto, Zuschnitt 192 × 174 mm | [MyMarmor](https://www.mymarmor.de/nero-assoluto.html), Art.-Nr. `ZU\|G\|NEAS` | 20 mm (kein 10 mm; Mindestabrechnung 0,20 m²) | kein R15, nur alle 4 Ecken R30 (+ 49,04 €); alle 4 Kanten gefast und poliert oder geschliffen | 86,14 € brutto (20 mm, gerade Ecken); 135,18 € brutto (mit 4 × R30) | 430,70 € brutto (gerade); 675,90 € brutto (mit 4 × R30) | Lieferzeit 1–2 Wochen | 2026-12-21 |
| Granit / Schiefer, Zuschnitt nach Maß | [Granit-Discount](https://www.granit-discount.com/konfigurator/tischplatte), ohne SKU | 20 mm (20 / 30 / 40 mm) | ja („Rechteck mit gerundeten Ecken“ wählbar; Kanten gerade gefast, 1/4- oder 1/2-Stab) | **offen** (Anfrageformular mit reCAPTCHA, kein direkter Preis) | **offen** | **offen** | 2026-12-21 |
| Granit, Zuschnitt nach Maß | [MWK Natursteinhandel](https://mwk-natursteinhandel.de/naturstein-auf-mass-ab-werk/natursteinplatten-und-zuschnitte-anfrage/), ohne SKU | 20 mm in der Vorauswahl | **offen** (nur Anfrage; Mindestbestellwert 500,00 € netto) | **offen** | **offen** | **offen** | 2026-12-21 |
| Keramik / Sinterstein (Neolith 12 mm, Dekton 6–20 mm), Zuschnitt | [Kubadoo Neolith Basalt Black](https://www.kubadoo.de/arbeitsplatte-konfigurieren/neolith-basalt-black-Basalt.Black.1), [naturstein-online-kaufen.de Dekton](https://www.naturstein-online-kaufen.de/arbeitsplatten/keramik-arbeitsplatten/dekton-arbeitsplatten/), [Fliese nach Maß](https://fliesenachmass.de/kuechenarbeitsplatten-nach-mass/) | 12 mm (Kubadoo, naturstein-online) bzw. 6 mm (Fliese nach Maß) | **offen** (Kubadoo erst ab 1000 × 600 mm, ab 503,00 € brutto; die anderen nur auf Anfrage) | **offen** | **offen** | **offen** | 2026-12-21 |
| Schiefer Fertigplatte 200 × 197 × 10 mm | [Schiefershop24](https://www.schiefershop24.com/schieferplatten/schiefer-platzsets-dekotabletts/2113/schieferplatte-20-x-20-x-1-cm?c=40), Art.-Nr. `RSA2020` (dünner, 5–6 mm, 200 × 200 mm: [`QS2020`](https://www.schiefershop24.com/schieferplatten/untersetzer/untersetzer-quadratrechteck/1710/schieferplatte-20-x-20-cm-quadrat?c=40) 7,95 € brutto) | 10 mm (Fertigmaß) | nein (scharfe Ecken); Kanten glatt geschliffen, Oberseite spaltrau, Filzgleiter | 7,99 € brutto (Mindestabnahme 2 Stk.) | 39,95 € brutto | ca. 3–4 Tage | 2026-12-21 |
| Schiefer Fertigplatte 200 × 200 mm | [Harzspezialisten](https://www.harzspezialisten.de/schieferplatte-20x20cm), Art.-Nr. `HW-994640400` | ca. 9–10 mm (1,00 kg Stückgewicht, genaue Dicke nicht genannt) | nein; gebrochene Kanten, spaltrau | 6,99 € brutto | 34,95 € brutto | sofort verfügbar, 1–2 Werktage | 2026-12-21 |
| Granit Fertigplatte 200 × 300 × 10 mm | [Marmor Heil poliert](https://www.marmor-heil.de/Schneidebrett-Granit-Nero-Assoluto-poliert-1cm-Dekotablet/Neropoliert1x) (`Neropoliert1x20x30`) oder [geschliffen](https://www.marmor-heil.de/Schneidebrett-Granit-Nero-Assoluto-geschliffen-1cm-Dekotablet/Nero1x) (`Nero1x20x30`) | 10 mm (Fertigmaß; kleinste Größe 20 × 30 cm, also 108 mm länger als Zielmaß) | nein; poliert oder geschliffen, Filzgleiter (Schiefer 20 × 30 × 1 cm [`Schiefer1x20x30`](https://www.marmor-heil.de/Schneidebrett-Dekotablet-Schiefer-Brasil-Black-spaltrau-1cm-Servierplatte/Schiefer1x): 15,90 € brutto) | 19,90 € brutto | 99,50 € brutto | sofort verfügbar, 1–2 Tage | 2026-12-21 |
| Feinsteinzeug / Keramik Fertigfliese 200 × 200 × 9,5 mm | [Fliesenoutlet-Shop24](https://fliesenoutlet-shop24.de/epages/54079053-71f0-4fdd-b9d8-c33b125256b2.mobile/?ObjectPath=/Shops/54079053-71f0-4fdd-b9d8-c33b125256b2/Products/DFPA2020MMDS&ClassicView=1), Art.-Nr. `DFPA2020MMDS` (Paket 25 Stk. 200 × 200 × 9 mm mittelgrau: [Mosafil `CX40415`](https://mosafil.de/feinsteinzeug-bodenfliesen-taranto-mittelgrau-20x20-r10.html) 46,95 € brutto / Muster 4,50 €) | 9,5 mm bzw. 9 mm | nein; matt unglasiert, einfache Fliesenkante ohne polierte Sichtkante | 19,50 € brutto (Einzelfliese) | 97,50 € brutto (bzw. 46,95 € für 25er-Paket bei Mosafil) | auf Lager, 7–10 Tage (Mosafil 6–8 Werktage Spedition) | 2026-12-21 |

### Kleber für Alu- und Steinplatte

| Teil | Shop | Packung | Preis | Bestand | Stand |
|---|---|---|---|---|---|
| Soudal Fix ALL Flexi (MS-Polymer), etwa 25 ml je Platte | [HausWerk](https://hauswerk.shop/SOUDAL-Fix-All-FLEXI_1), Art.-Nr. S-10559300 | Kartusche 470 g | ab 7,60 € brutto | 1807 auf Lager | 2026-12-21 |

Das doppelseitige PE-Schaumband 1,5 × 9 mm, das die Kleberfuge setzt, hat noch keine Quelle (**offen**).

## Ohne lieferbaren Artikel

| Teil | Bedarf | Stand |
|---|---|---|
| Stahlscheibe 1.4016, 12 × 1 mm | 10 | keine fertige Scheibe gefunden, Zuschnitt aus 1-mm-Blech |
| PE-Schaumband 1,5 mm, einseitig klebend | 2,5 m | [chem-tec](https://www.chem-tec.de/produkt-kategorie/klebeband-kaufen/klebeband/schaumstoff-einseitig-klebend/) führt 1,0 und 2,0 mm, 1,5 mm nur auf Anfrage |
| PE-Schaumstoff 30 × 20 × 2 mm für den Akku | 5 | aus dem 2,0-mm-Band von chem-tec zu schneiden, Preis dort nicht angezeigt |

## Summe für fünf Geräte

| | Dollar | Euro |
|---|---|---|
| Platinen bei JLCPCB | 231,11 $ | |
| Elektronik | 6,80 $ | 318,55 € |
| Wiegezellen | | 31,95 € |
| Gehäuse und Kleinteile | 9,56 $ | 185,56 € |
| **Summe** | **247,47 $** | **536,06 €** |
| je Gerät | 49,49 $ | 107,21 € |

Nicht enthalten sind das Testboard, die drei Teile ohne lieferbaren
Artikel, der Aufpreis der 4-Lagen-Leiterplatte über ihrem
Flächenanteil und die optionalen Wiegeplatten aus Aluminium oder Stein mit
ihrem Kleber (5 × 4 mm AlMg3 gelasert bei ProKilo: 46,71 € brutto; 5 × Sauter
CP 8-3P1 statt YZC-1B: 321,30 € brutto statt 31,95 €). In der Eurosumme
stehen Display, Flachkabel und Drehgeber netto, der Rest brutto. Von
Einsätzen, Schrauben, Scheiben, Füßen und Kabelbindern bleibt aus den
Packungen Vorrat übrig.

## Metallhaube (Variante)

Nur für die Variante mit Haube aus Edelstahl
([metallhaube.md](metallhaube.md)), Preise vom 2026-12-21. Sie ersetzt
das gedruckte Gehäuse; das Filament für das Stirnteil (etwa 20 g)
steckt in den Rollen oben.

| Teil | Bedarf | Shop | Packung | Preis |
|---|---|---|---|---|
| Haube SLM 316L, glasperlgestrahlt, Druckmodell `haube-metall-druck.stl` (635 g) | 5 | [JLC3DP](https://jlc3dp.com/news/drastic-material-price-cuts-and-adjusted-post-processing-service-fees) | Stück | 665 $ (gerechnet: 5 × 635 g × 0,21 $/g, ohne Angebot) |
| Ringkabelschuh M3, unisoliert, 0,5 bis 1,0 mm², Art. 0102001 | 5 | [MS Kabelmarkt](https://www.mskabelmarkt.de/stecker-und-kontakte/ringkabelschuh-m3,-1,0-mm-detail.html) | Stück | 0,40 € brutto |
| Polyimidband 10 mm, 0,06 mm, 33 m | 0,5 m | [Dönges](https://shop.doenges-rs.de/en/815910/kapton-tape-10-mm) | Rolle | 17,41 € brutto |
| Litze 0,25 mm², 120 mm je Gerät | 0,6 m | Vorrat | | |

Weniger als in der Liste oben: Gewindeeinsätze RX-M3x5.7 nur 7 statt
15 je Gerät (die acht Dome der Metallhaube bekommen geschnittenes M3);
die Packung zu 100 bleibt. Fix ALL Flexi braucht je Haube etwa 2 ml
mehr, die Kartusche reicht.

Nicht enthalten und ohne Preis: Spannungsarmglühen, Fräsen der
Passflächen, Bohren und Gewindeschneiden. JLC3DP nennt für
Nacharbeit an Metall keine Preise; das klärt erst ein Angebot.
