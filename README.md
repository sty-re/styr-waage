<p align="center">
  <img src=".github/symbol.svg" width="88" alt="Styr-Waage">
</p>

<h1 align="center">Styr-Waage</h1>

Eine Küchenwaage mit Display und Drehknopf, die über WLAN mit dem eigenen
[Styr](https://github.com/sty-re/styr)-Server spricht. Beim Kochen zeigt
sie, was abzuwiegen ist, oder schreibt mit, was hineinkommt. Im Vorrat wiegt
sie nach, wie viel noch da ist.
Mehr auf [sty.re/waage](https://sty.re/waage/).

![Styr-Waage in Graphit, Rendering](renderings/bilder/studio-dreiviertel-graphit.png)

**Stand: Entwurf.** Gehäuse, Platinen und Firmware sind gezeichnet und
geschrieben, gebaut ist noch keine. Nichts davon ist gemessen, die Bilder sind
Renderings. Der Teil von Styr, der mit der Waage spricht, ist auf `main` und
kommt mit dem nächsten Release. Eingeschaltet wird er mit `WAAGEN=an`.

## Inhalt

| Ordner | Inhalt |
|---|---|
| [docs/](docs/) | Anforderungen, Bauteile, Zukaufteile, Display, Funkmodul und die Schnittstelle zu Styr |
| [platine/](platine/) | KiCad-Projekte der Haupt- und Rückplatine, Fertigungsdaten für JLCPCB |
| [gehaeuse/](gehaeuse/) | Gehäuse als Python-Skripte, druckfertige Teile aus PETG |
| [firmware/](firmware/) | Firmware für den ESP32 mit ESP-IDF und LVGL, Simulator für den Rechner |
| [renderings/](renderings/) | Szenen und Bilder der Waage |
| [konzept/](konzept/) | Frühe Entwürfe zum Ansehen im Browser |

Die Datenblätter der Bauteile liegen nicht im Repo. Wo sie herkommen, steht in
[docs/datenblaetter/](docs/datenblaetter/) und
[platine/datasheets/](platine/datasheets/).

## Lizenz

- Firmware und Skripte: AGPL-3.0-or-later wie Styr, siehe [LICENSE](LICENSE).
- Hardware, also Platinen und Gehäuse samt Fertigungsdaten: CERN-OHL-S-2.0,
  siehe [LICENSE-HARDWARE](LICENSE-HARDWARE).
- Diese Footprints in `platine/lib/StyrWaage.pretty/` stammen aus der
  [KiCad-Bibliothek](https://gitlab.com/kicad/libraries/kicad-footprints) und
  stehen unter CC-BY-SA 4.0 mit der Ausnahme der KiCad-Bibliotheken:
  `JST_PH_B2B-PH-SM4-TB_1x02-1MP_P2.00mm_Vertical`,
  `JST_PH_S5B-PH-SM4-TB_1x05-1MP_P2.00mm_Horizontal`,
  `SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm`,
  `USB_C_Receptacle_HRO_TYPE-C-31-M-12` und `SW_Push_1P1T_XKB_TS-1187A`.
- Die Schrift Nunito steht unter der SIL Open Font License, siehe
  [firmware/oberflaeche/schriften/OFL.txt](firmware/oberflaeche/schriften/OFL.txt).
