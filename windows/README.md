# Kicki för Windows

Starta **windows/out/Kicki.exe**. Programmet kör samma [C++-motor](../src/kicki_voice.cpp), [ljudbank](../src/kicki_bank.h) och [OLED-bild](../src/kicki_screen.h) som Patch SM. En separat ljudtråd spelar samma signal i båda kanalerna vid 48 kHz. Daisyn behöver inte vara inkopplad.

| Reglage | Funktion |
|---|---|
| Mellanslag eller TRIG | Spela ett slag |
| 1–6 eller ljudnamn | Läs in ljudets inställningar och tempo och provspela |
| R eller LOOP | Starta eller stoppa upprepning |
| F2 | Växla ljudkön mellan 30 och 100 ms. En längre kö ger mer tid för ljudtråden men fördröjer manuella slag |
| F3 | Växla utnivån mellan 0 och −6 dB utan att ändra ljudens sparade inställningar |
| + och − | Ändra tempot inom 30–300 BPM |
| Dra en ratt uppåt eller nedåt | Pitch ±1 oktav, Decay ¼–4×, Masterdist och Twister 0–2× |
| Dra i PITCH CV eller DECAY CV uppåt eller nedåt | Simulera −5 till +5 V. Högerklick kopplar bort moduleringen |
| Klicka på TRIG-jacket | Spela ett slag. OUT visar ljudutgången |
| Högerklicka på en ratt | Återställ den till ljudets grundvärde |
| Håll en ljudknapp nedtryckt i 1,5 sekunder | Återställ platsens fabriksljud, rattar och tempo. Dra utanför knappen för att avbryta |

## Felsök knaster

Spela samma ljud med LOOP. Prova först F2 och sedan F2 igen för att återgå till 30 ms. Prova därefter F3 separat. Jämför samma tempo och samma ljudkort hela tiden.

**Tom kö** räknar hur ofta Kicki hittar Windows ljudkö helt tömd vid påfyllning. **Överstyrning** räknar 10 ms-block som når full digital nivå efter mixning och utnivå. Båda räknarna gäller sedan programstart. Titta efter ökningar när det knastrar. Räknarna kan inte upptäcka alla fel i drivrutinen eller mixern. Vid omstart återgår utgången till 30 ms och 0 dB.

## Inställningar och Ableton Link

Klicka på inställningsknappen uppe till höger (eller tryck **L**) för att öppna rullgardinsmenyn för Ableton Link, latens och ljudutgång. Knappen lyser orange medan Link är aktiverat. Klicka utanför menyn eller tryck **Esc** för att stänga.

1. Slå på Link i Ableton Live eller Traktor. Öppna inställningsmenyn och slå på **Aktivera Ableton Link**. Kontrollera att minst en annan enhet syns och att tempot stämmer.
2. Välj **Slagindelning** (**1/4** ger en kick på varje fjärdedel; **1/2**, **1/8** och **1/16** finns också) och vid behov **Quantum** (1–32 slag per takt, standard 4; högerklick återställer till 4).
3. Slå på **Följ start och stopp** om du vill styra uppspelningen från Live/Traktor (aktivera även Start Stop Sync där). Annars kan du trycka **R** eller **LOOP** för att spela i takt. Lokal start eller stopp stänger av följläget i Kicki.

Inställningarna gäller direkt medan menyn är öppen. Under synkad uppspelning hörs ett nytt eller importerat ljud på nästa slag. Mellanslag spelar fortfarande ett extra slag direkt. Link styr tempot medan synken är aktiv. Presetbyten ändrar inte sessionens tempo och varje ljud behåller sitt lokala BPM.

**Auto latens** är på som standard och mäter automatiskt ljudkortets fördröjning via Windows ljudklocka. Dra i reglaget **Tidsjustering** (±50 ms, scrollhjul för ±1 ms, högerklick återställer till 0 ms) för att finjustera eller manuellt överrida fördröjningen — negativa värden spelar tidigare, positiva fördröjer ljudet. I menyn kan du även växla **Ljudkö** (F2) och **Utnivå** (F3). Link är avstängt när appen startar och finns bara i Windows-prototypen.

## Importera ett ljud från webbsimulatorn

1. Spara dina ändringar i webben med **Save to preset** och välj en plats. Klicka sedan på **Export slot**. **Save .kicki** exporterar hela banken och stöds inte i Windows.
2. Klicka på **ÖPPNA .kicki** i Windows, tryck Ctrl+O eller dra filen till fönstret. Ljudet spelas en gång. Under **PREVIEW** kan du provspela med mellanslag, ändra rattarna och testa loopen.
3. Välj en av de sex knapparna eller tryck 1–6. Bekräfta för att ersätta det ljudet. **Avbryt** eller Esc lämnar förhandslyssningen utan att spara.

Platsens namn behålls. En liten markering under namnet visar att ett ljud importerats. Ljudet finns kvar efter omstart även om originalfilen flyttas. Importen gäller bara Windows-appen.

De fyra rattarna och BPM sparas automatiskt per ljud i `%LOCALAPPDATA%\Kicki\presets-v1.txt`. En punkt uppe till höger på OLED-skärmen blinkar till när sparningen är klar. Ett utropstecken betyder att sparningen misslyckades. Vid långt tryck visar skärmen vilket ljud som återställs och en enpixelshög stapel växer från vänster till höger under RESET-texten.

Vid omstart väljs senast använda ljud. CV och loopläge börjar avstängda. Pitch och Decay visar resultatet av ratt och CV tillsammans, begränsat till rattens intervall.

CV läses vid varje slag. CV1 flyttar grundtonen upp till en oktav åt varje håll. CV2 skalar decay från en fjärdedel till fyra gånger grundvärdet. De här värdena ligger kvar vid ljudbyte. Twister fungerar på alla sex ljud. Mejje börjar på 0× för att behålla sitt grundljud. Masterdist påverkar de distorsionssteg som respektive preset har aktiverat.

Displayen visar valt ljud, nivå, de första 256 ms av senaste slaget och båda rattvärdena. Markören på den fysiska ratten behöver passera det sparade värdet efter ljudbyte. Windows-rattarna kan direkt ställas i rätt läge.

## Bygg från projektroten i PowerShell

Första bygget kräver Git och internet. Byggskriptet hämtar [Ableton Link 4.1.1](https://github.com/Ableton/link/tree/Link-4.1.1) med dess beroenden till `%LOCALAPPDATA%\Kicki\Link-4.1.1`.

Stäng appen före ombyggnad. Installera vid behov Visual Studio med C++ för Windows och Windows SDK. Kör följande från projektroten med båda submodulerna utcheckade.

```powershell
.\windows\build.cmd
.\windows\out\Kicki.exe
```

Bygget länkar in libDaisys teckensnitt och DaisySP:s SVF från submodulerna. Filen kan flyttas till en annan x64-dator med Windows. Byggfiler och exe ligger utanför firmwarens build-katalog och ignoreras av Git.

## Ljudjämförelse

Kör med Node.js efter C++-bygget. Testet jämför en sekund per ljud vid 48 kHz mot webbens renderKickBuffer och kräver över 80 dB signal/brusförhållande utan överstyrning.

```powershell
node tools/kicki_bank.mjs --test
```

Vid ändringar av COMPILED_PRESET_BANK i preview/kicki/index.html, kör `node tools/kicki_bank.mjs`, bygg om både app och firmware och upprepa testet. Lokala ändringar som bara finns i webbläsarens lagring ingår inte. Verktyget för inklistrade konstanter gäller fortfarande Seed.

Jämförelsen gäller enskilda slag vid presetens sparade värden, före Windows ljudutgång. Kör `python windows/compare.py` med Playwright och Chrome för att jämföra mot originalsidans sex presetknappar från Git-version `b30cce1`.

Twister använder originalets fasta attacktid på 3 ms oavsett sparat attackvärde. Windows låter upp till 16 slag klinga ut samtidigt och läser rattarna vid varje nytt slag, som i webbprototypen. Patch SM startar om en röst vid varje slag.
