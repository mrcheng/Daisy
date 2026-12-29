# Koppling och mätprotokoll

[Till workshopens startsida](README.md) · [Firmware och speltest](test.md)

## 1. Identifiera kontakterna med all ström urkopplad

**Sätt aldrig Eurorack-flatkabeln direkt på Patch SM.** Kortets fyra 2×5-kontakter har egna stiftfunktioner. En felkoppling kan lägga 12 V på en signalpinne.

Använd [4ms Pod-manualen, sida 2](https://4mscompany.com/eurocase/manual/Pods-manual-v3a.pdf#page=2) och [Patch SM-databladet, stiftbild på sida 4 och strömschema på sida 12](https://daisy.nyc3.cdn.digitaloceanspaces.com/products/patch-sm/ES_Patch_SM_datasheet_v1.0.5.pdf#page=4). Kontrollera vilken sida av kortet bilden visar. Lödsidan är spegelvänd jämfört med kontaktsidan.

- [ ] Kontrollera Pod-modell och att adaptern har rätt kontakt och positiv mittpol enligt [4ms specifikation](https://4mscompany.com/p.php?p=899). Adapterns 15 V går enbart till Podens DC-ingång.
- [ ] Följ en och samma kabel från 2×8 hål till 2×5 hål. Lägg undan eventuell 16–16-kabel. Om du saknar 16–10-kabel, pausa här.
- [ ] Identifiera −12 V på Podens kretskort. Kontrollera att kabelns röda kant följer −12 V hela vägen till IDC-stift 1. Bekräfta med kontinuitetsmätning på den lösa kabeln.

## 2. Bygg en separat strömadapter

Löd en 10-polig IDC-hane på ett 30×70 mm experimentkort. Hålen är separata. Förbind stiften inom varje grupp enligt tabellen och dra ut tre märkta ledningar. Använd isolerade honkontakter mot Patch SM. Fixera ledningarna med dragavlastning och isolera lödsidan så att den inte kan kortslutas mot chassit.

| 10-polig Eurorack-kontakt | Nät | Patch SM |
|---|---|---|
| 1–2 vid röd kant | −12 V | A1 |
| 3–8 | GND | A4 |
| 9–10 | +12 V | A5 |

Stiftnumren i vänster kolumn gäller bara IDC-kontakten. A6 (+5 V) och A10 (+3,3 V) är utgångar på Patch SM. Anslut ingen extern matning till dem.

## 3. Mät utan Daisy ansluten

1. Med adaptern helt frikopplad, kontrollera kontinuitet från respektive IDC-grupp till rätt ledningsände. Kontrollera att inga av de tre grupperna är kortslutna mot varandra.
2. Fäst de tre ledningsändarna åtskilda på isolerat underlag. Anslut flatkabeln med Poden strömlös. Låt USB och Daisy vara bortkopplade.
3. Ställ multimetern på likspänning med svart sladd i COM och röd i V. Fäst svart prob på adapterns GND. Slå på Poden och mät vid de ändar som senare ska till Daisy.

| Mätning | Förväntat | Uppmätt | Godkänt |
|---|---|---|---|
| Ledning till A1 mot GND | cirka −12 V | ____ V | [ ] |
| Ledning till A5 mot GND | cirka +12 V | ____ V | [ ] |

**Bryt strömmen efter mätningen.** Vid fel tecken, oklar märkning, instabil kontakt eller avvikande spänning, lämna Daisy frånkopplad och felsök adaptern. När båda värdena stämmer, anslut A4, A1 och A5 med all matning urkopplad. Kontrollera märkningen en sista gång.

## 4. Koppla signalerna i etapper

Bryt både Pod-matning och USB innan du ändrar ledningar. Identifiera jackens tip och sleeve med en lös monokabel och kontinuitetsmätning. Alla fyra sleeve går till gemensam GND, exempelvis via A7. Anslut bara tip till respektive signalstift.

| Jack | Tip till Patch SM | Signal | Föreslagen användning |
|---|---|---|---|
| OUT | B2, AUDIO_OUT_LEFT | Ut, upp till ±5 V | Mono till Eurorack-mixer med neddragen nivå |
| TRIG | B10, GATE_IN_1 | In, 0 till +5 V | Ett slag per stigande flank |
| CV1 | C5, CV_1 | In, −5 till +5 V | Grundton |
| CV2 | C4, CV_2 | In, −5 till +5 V | Avklingning |

Använd dämpning om källan överskrider angivet område. B2 är en modulutgång. Använd en lämplig hörlursförstärkare eller mixer för lyssning.

## 5. Reglage efter första speltestet

Stiftvalen nedan används i [patch.cpp](../../src/patch.cpp). Kontrollera dem mot den levererade hårdvaran före lödning.

| Del | Anslutning |
|---|---|
| Masterdist och Twister | B10K med ytterben till GND och A6 (+5 V), mittben till C3 (CV_3) respektive C2 (CV_4). Kalibrera för 0–5 V |
| OLED | Qwiic GND till GND, 3,3 V till A10, SCL till B7, SDA till B8. Drivrutinen förutsätter SSD1306, 128×64 och 0x3D eller 0x3C. Kontrollera levererad modul |
| Trigger-LED | B5 (GATE_OUT_1) via 1 kΩ till anod, katod till GND |
| Sex knappar | D2–D7 till GND via varsin knapp, interna pullup-motstånd och avstudsning i kod. Reservera stiften från SD-kortsfunktionen |

Jämför med [libDaisys kortdefinition](../../libDaisy/src/daisy_patch_sm.h) och [Electro-Smiths referensschema](https://daisy.nyc3.cdn.digitaloceanspaces.com/products/patch-init/patch_init_schematic.pdf).

### Planerad utbyggnad med Pitch och Decay

Windows-simulatorn har fyra rattar. För motsvarande panel behövs totalt fyra linjära B10K-potentiometrar. Två extra räcker utöver de två i beställningen. Varje potentiometer får GND och A6 (+5 V) på ytterbenen och en egen analog ingång på mittbenet. Inga extra motstånd behövs för dessa rattar. Låt CV-jacken på C5 och C4 vara separata från rattarna.

Pitch- och Decay-rattarna samt permanent presetminne återstår att implementera i Patch SM-firmwaren. Kontrollera kanalordningen i libDaisys ADC-tabell innan du väljer de två nya stiften.
