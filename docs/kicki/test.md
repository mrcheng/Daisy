# Firmware och speltest för Kicki

[Till workshopens startsida](README.md) · [Koppling och mätprotokoll](koppling.md)

## Innan vi flashar

[Windows-appen](../../windows/README.md) och [Patch SM](../../src/patch.cpp) använder samma ljudmotor. [Seed-versionen](../../src/kicki.cpp) behåller ett enda ljud med ett slag vid start.

**Första delmålet** är att spela på TRIG, ändra klangen med CV1 och höra OUT samtidigt. Prioritera det före display och presetknappar.

### Bygglägen i Git Bash

| Kommando | Binär | Förväntat beteende |
|---|---|---|
| `make MODE=patch-led` | `build/patch-led/Kicki-patch-led.bin` | Endast USB. Kortets LED blinkar två gånger per sekund, ljudkretsen initieras inte |
| `make MODE=patch-usb` | `build/patch-usb/Kicki-patch-usb.bin` | Endast USB. Windows begär åtta slag via seriell port |
| `make MODE=patch-demo` | `build/patch-demo/Kicki-patch-demo.bin` | ±12 V. Soda vid 120 BPM utan extern trigger |
| `make MODE=patch-live` | `build/patch-live/Kicki-patch-live.bin` | ±12 V. Tyst fram till TRIG. CV1 och CV2 läses vid varje slag |

Den tidigare USB-versionen är provad på kortet. Den nya ljudmotorn, presetval via USB, demo och live är byggda men väntar på fysisk verifiering. B5 och kortets LED får en puls på 50 ms i demo och live. Demo har fast tempo, live spelar på extern trigger. Knapparna väljer ljud till nästa slag.

### USB-test i Windows

Med patch-usb på kortet, anslut USB i vanligt körläge och kör från projektroten i PowerShell.

```powershell
.\tools\capture_kicki.ps1
```

Efter flashning av nya patch-usb kan du välja ljud med exempelvis `./tools/capture_kicki.ps1 -Preset 3` för Cain. Numreringen 1–6 följer knapparna. Utan argument väljs Soda.

Kortet kör samma InitKick, TriggerKick och RenderKick som ljudversionerna. Det skickar vänster kanal i 384 numrerade paket med 16-bitars PCM. Skriptet använder FFmpeg för att spara fyra sekunder mono som MP3 (48 kHz, 320 kbit/s) i `recordings/`. Uppspelning sker med ffplay. Båda programmen behöver finnas i PATH vid automatisk uppspelning. Använd `-NoPlay` för enbart inspelning. Testet går förbi ljudkretsen och testar varken analog nivå, extern trigger eller CV.

Första flashningen rapporterade fel 74 vid sista statusläsningen efter full överföring. Kortet startade som COM5 och två kompletta inspelningar blev byte för byte identiska. Verifiera alltid att programmet startat om ett statusfel uppstår.

### Panel och fysisk kontroll

- Knapparna på D2–D7 väljer Soda, Wiks, Cain, Mejje, Roew och Näbbaz. Tryck samma knapp igen för att återställa presetens värden.
- Efter ljudbyte, vrid respektive ratt genom det sparade värdet innan den tar över. Kontrollera båda ändlägena och mitten med hjälp av displayen.
- B7 och B8 driver OLED över I²C. Prova först utan skärmen. Vid uppstart testar koden 0x3D följt av 0x3C. Saknas en svarande display fortsätter ljudet. Starta om efter inkoppling.
- För att jämföra nivå och klang, välj samma ljud i Windows och på kortet, nollställ CV och använd separata slag med minst en sekund emellan. Kontrollera därefter täta triggers och modulerad CV.

### Byggkontroll

Kör från projektroten i Git Bash på Windows efter firmwareändringar.

```bash
make
python tools/update_memory_report.py
```

`make` och minnesrapporten gäller Seed. Rapportskriptet rensar build, så bygg Patch SM efteråt. För flashning i DFU-läge, lägg till `program-dfu` efter valt MODE, exempelvis `make MODE=patch-led program-dfu`. Utan MODE väljs Seed. Flashning ersätter befintlig firmware. För ljudtest behövs den [kontrollmätta matningen](koppling.md).

## Testa på bänken

Starta med mixern neddragen. Bryt matningen före ändringar i prototypens interna koppling. Bocka av först när resultatet är observerat.

| Klart | Test | Godkänt när |
|---|---|---|
| [ ] | OUT i testläge | Ett tydligt slag hörs var 500 ms utan extern klocka |
| [ ] | Externt läge utan trigger | Inga automatiska slag hörs |
| [ ] | TRIG + OUT | En lång gate ger ett slag. Två täta pulser ger två slag |
| [ ] | TRIG + CV1 + OUT | En långsam LFO ändrar tonhöjden medan rytmen fortsätter. Vid 0 V återkommer grundtonen |
| [ ] | Lägg till CV2 | Avklingningen ändras oberoende av CV1 |
| [ ] | Båda rattarna | Varje ratt påverkar rätt parameter utan avbrott i ljudet |
| [ ] | Presets | Soda, Wiks, Cain, Mejje, Roew och Näbbaz kan väljas med ett tryck vardera |
| [ ] | LED och OLED | LED blinkar per slag och displayen visar valt ljud utan hörbara störningar |

### Om något går fel

| Symtom | Börja här |
|---|---|
| Kortet syns över USB men är tyst | Kontrollera mätprotokoll, vald binär, testläge, B2, gemensam jord och mixerns ingång |
| Testläge fungerar men externa slag uteblir | Kontrollera att externt läge är valt, att tip går till B10 och att källan ger 0–5 V-pulser |
| CV ändrar fel parameter | Testa en ingång i taget. Kontrollera C5 för CV1 och C4 för CV2 samt kanalvalet i koden |
| Oväntad värme eller instabil matning | Koppla ur både Pod och USB. Kontrollera adaptern med Daisy frånkopplad innan nytt försök |

## Workshoplogg

| Datum | Firmwareversion och läge | Senast godkända test | Avvikelse och nästa steg |
|---|---|---|---|
| | | | |
