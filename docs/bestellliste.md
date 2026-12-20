# Bestellliste für fünf Waagen

Preise vom 2026-12-18, Flachkabel und Wiegezelle vom 2026-12-20, ohne Versand, Zoll und Einfuhrumsatzsteuer.
Dollarpreise sind netto. Bei Europreisen steht dabei, ob netto oder brutto.
Woher jede Zahl stammt, steht in [zukaufteile.md](zukaufteile.md),
[display.md](display.md) und im Abschnitt Kosten von
[platine/README.md](../platine/README.md).

Vor der Bestellung der Platinen wird die erste Wiegezelle am Testboard
gemessen ([zukaufteile.md](zukaufteile.md), Entscheidung zur Wiegezelle).

## Zum Messen vorab

| Teil | Menge | Shop | Preis |
|---|---|---|---|
| Testboard Waveshare ESP32-S31-Touch-LCD-4.3C, ohne Gehäuse | 1 | [waveshare.com](https://www.waveshare.com/esp32-s31-touch-lcd-4.3c.htm), auch [Amazon.de](https://www.amazon.de/-/en/Waveshare/dp/B0HQJ9BMKR) | 45,99 $ |
| Wiegezelle CZL601, 5 kg | 1 | siehe Wiegezelle unten | ab 6,89 € |

## Platinen bei JLCPCB

Bestellt wird über [cart.jlcpcb.com/quote](https://cart.jlcpcb.com/quote).
Dateien und Einstellungen stehen in [platine/README.md](../platine/README.md)
unter Bestellen.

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

Für die CZL601 in 5 kg gibt es keinen deutschen Shop. Sie kommt von
AliExpress, die Preise schwanken dort je Händler.

| Teil | Menge | Shop | Einzelpreis | Summe |
|---|---|---|---|---|
| CZL601 / YZC-1B, 5 kg, 130 × 30 × 22 mm, 4 × M6 | 5 | [AliExpress, Suche](https://www.aliexpress.com/w/wholesale-czl601-5kg.html), ein Angebot: [CZL-601, Variante 5 kg](https://www.aliexpress.us/item/3256807472622912.html) | ab 6,89 € | 34,45 € |

Das günstigste Angebot in der Suche stand am 2026-12-20 bei 6,89 €, andere
bei 11,69 bis 18,59 €. Das sind Startpreise der Angebote, dazu kommen
Einfuhrabgaben. Vor dem Kauf im Angebot die Maße 130 × 30 × 22 mm und die Variante 5 kg
prüfen. Ersatz mit Prüfklasse ist die
[Sauter CP 5-3P1](https://kern-waagen.shop/guenstig-kaufen/messzelle-sauter-cp-5-3p1-68982/)
für 54,00 € netto.

## Gehäuse und Kleinteile

Die Menge ist der Bedarf für fünf Geräte, der Preis gilt für die
Packung, die ihn deckt.

| Teil | Bedarf | Shop | Packung | Preis |
|---|---|---|---|---|
| Filament Prusament PETG, 749 g je Gerät | 3,75 kg | [prusa3d.com](https://www.prusa3d.com/de/produkt/prusament-petg-prusa-galaxy-black-1kg/) | 4 Rollen zu 1 kg | 112,16 € brutto |
| Gewindeeinsatz ruthex RX-M3x5.7 | 75 | [ruthex](https://www.ruthex.de/en/products/ruthex-gewindeeinsatz-m3-100-stuck-rx-m3x5-7-messing-gewindebuchsen) | 100 Stück | 8,99 € |
| Gewindeeinsatz ruthex RX-M3Sx4.0 | 10 | [igo3D](https://www.igo3d.com/en/ruthex-m3-threaded-insert-short-100-pieces-rx-m3sx40-brass-threaded-bushings-en) | 100 Stück | 8,99 € |
| Schraube ISO 14583 M3 × 8, A2 | 165 | [schraubenking](https://www.schraubenking-shop.de/M3-x-8mm-Linsenkopfschrauben-TX-ISO14583-Edelstahl-A2-P004281) | 2 × 100 Stück | 3,78 € |
| Senkschraube ISO 10642 M6 × 16, 10.9 | 20 | [aluxprofil](https://www.aluxprofil.de/senkschraube-innensechskant-m6x16/a3689) | 20 Stück | 2,20 € |
| Scheibe ISO 7093-1 M3, 9 × 0,8 mm, A2 | 20 | [schraubenbude](https://www.schraubenbude.de/scheiben/grosse-unterlegscheiben-din-9021/grosse-unterlegscheiben-din-9021-a2-edelstahl/grosse-scheiben-din-9021/-iso-7093-a2-edelstahl-m3-32x9x08mm-500-stueck.html) | 500 Stück | 2,88 € |
| Scheibenmagnet N42, 10 × 3 mm | 10 | [supermagnete S-10-03-N](https://www.supermagnete.de/scheibenmagnete-neodym/scheibenmagnet-10mm-3mm_S-10-03-N) | 10 Stück | 5,00 € |
| AlMg3-Blech 4 mm, für 5 × 43 × 50 mm und 5 × 26 × 40 mm | 100 × 250 mm | [metallstore24](https://www.metallstore24.de/aluminium-blech-4-mm) | Zuschnitt | ab 4,43 € |
| Füße 3M Bumpon SJ5744, schwarz | 20 | [Newark](https://www.newark.com/3m/sj-5744-black/bumpon-protective-feet-bumpers/dp/95B2997) | Bogen zu 40 Stück | 9,56 $ |
| Kabelbinder 2,5 × 100 mm, schwarz | 15 | [reichelt](https://www.reichelt.com/de/en/shop/product/cable_tie_100_x_2_5_mm_packaging_unit_100_black-361852) | 100 Stück | 1,00 € |

supermagnete liefert erst ab 20 € Bestellwert. Die Front ist im Konzept
dunkler als das Gehäuse, eine der vier Rollen ist dann Jet Black.

## Ohne lieferbaren Artikel

| Teil | Bedarf | Stand |
|---|---|---|
| Madenschraube ISO 4026 M3 × 6 mit Polyamid-Klemmteil | 5 | Kipp K0707.203X6 bei [KE](https://www.ke.de/Gewindestifte-mit-Innensechskant-und-Kegelkuppe-DIN-EN-ISO-4026-mit-Gewindesicherung/a72d540e-d661-41e9-9561-b282013347d3), 0,71 € netto, nur auf Anfrage. [BRW 861426.0100](https://www.brw-tools.de/de-DE/gewindestifte-mit-innensechskant-tuflok-sup-sup-fleck-beschichtet-861426) zeigt weder Preis noch Bestand |
| Stahlscheibe 1.4016, 12 × 1 mm | 10 | keine fertige Scheibe gefunden, Zuschnitt aus 1-mm-Blech |
| PE-Schaumband 1,5 mm, einseitig klebend | 2,5 m | [chem-tec](https://www.chem-tec.de/produkt-kategorie/klebeband-kaufen/klebeband/schaumstoff-einseitig-klebend/) führt 1,0 und 2,0 mm, 1,5 mm nur auf Anfrage |
| PE-Schaumstoff 30 × 20 × 2 mm für den Akku | 5 | aus dem 2,0-mm-Band von chem-tec zu schneiden, Preis dort nicht angezeigt |

## Summe für fünf Geräte

| | Dollar | Euro |
|---|---|---|
| Platinen bei JLCPCB | 231,11 $ | |
| Elektronik | 6,80 $ | 318,55 € |
| Wiegezellen | | 34,45 € |
| Gehäuse und Kleinteile | 9,56 $ | 149,43 € |
| **Summe** | **247,47 $** | **502,43 €** |
| je Gerät | 49,49 $ | 100,49 € |

Nicht enthalten sind das Testboard, die vier Teile ohne lieferbaren
Artikel und der Aufpreis der 4-Lagen-Leiterplatte über ihrem
Flächenanteil. In der Eurosumme stehen Display, Flachkabel und Drehgeber netto, der
Rest brutto. Von Einsätzen, Schrauben, Scheiben, Füßen und Kabelbindern
bleibt aus den Packungen Vorrat übrig.
