# Kicki för Windows

Starta **windows/out/Kicki.exe**. Programmet kör samma [C++-motor](../src/kicki_voice.cpp), [ljudbank](../src/kicki_bank.h) och [OLED-bild](../src/kicki_screen.h) som Patch SM. En separat ljudtråd spelar samma signal i båda kanalerna vid 48 kHz. Daisyn behöver inte vara inkopplad.

| Reglage | Funktion |
|---|---|
| Mellanslag eller TRIG | Spela ett slag |
| 1–6 eller ljudnamn | Läs in ljudets inställningar och tempo och provspela |
| R eller LOOP | Starta eller stoppa upprepning |
| + och − | Ändra tempot inom 40–240 BPM |
| Dra en ratt uppåt eller nedåt | Ändra Masterdist eller Twister mellan 0 och 2 gånger |
| Dra CV-reglagen åt sidan | Simulera −5 till +5 V. Högerklick nollställer |

CV läses vid varje slag. CV1 flyttar grundtonen upp till en oktav åt varje håll. CV2 skalar decay från en fjärdedel till fyra gånger grundvärdet. De här värdena ligger kvar vid ljudbyte. Twister är avstängd i Mejje och Roew enligt originalbanken. Masterdist påverkar de distorsionssteg som respektive preset har aktiverat.

Displayen visar valt ljud, nivå, de första 256 ms av senaste slaget och båda rattvärdena. Markören på den fysiska ratten behöver passera det sparade värdet efter ljudbyte. Windows-rattarna kan direkt ställas i rätt läge.

## Bygg från projektroten i PowerShell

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
