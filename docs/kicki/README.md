# Kicki Danielsson på arbetsbänken

**Läge vid beställning** – Delarna är beställda från Electrokit. Ingenting är ännu verifierat på den fysiska prototypen. [Simulatorn](https://mrcheng.github.io/Daisy/preview/kicki/) är vår referens för ljud och reglage.

**Workshopens mål** är att spela Kicki från en extern trigger, modulera ljudet med CV och höra resultatet i en mixer samtidigt. Vi bygger på bänken. Frontpanel, permanent kretskort och montering i chassit får vänta.

[Spela i Windows och jämför ljuden](../../windows/README.md) utan inkopplad hårdvara.

## När paketet kommer

1. Bocka av leveransen nedan. Låt matningen vara urkopplad.
2. Följ [kopplingsplanen](koppling.md) och fyll i mätprotokollet innan Patch SM ansluts.
3. Följ [firmwareplanen och speltestet](test.md). Arbetet med koden kan börja redan före leverans.
4. Anteckna sista godkända test och nästa steg längst ned här när vi pausar.

## Packlista

Finns sedan tidigare: Daisy Patch SM 65 MB, 4ms Pod, adapter märkt 15 V DC 3 A, Eurorack-flatkablar, multimeter och lödkolv. Kontrollera även att det finns lödtenn, avbitare och isolerande underlag.

Listan bygger på bilden av varukorgen. Kontrollera slutligt antal mot leveransen, särskilt patchkablarna.

| Klart | Delar | Användning |
|---|---|---|
| [ ] | 1 kopplingsdäck med 840 anslutningar, 20 vardera av hane–hane, hona–hane och hona–hona | Provisoriska signaler |
| [ ] | 2 experimentkort 30×70 mm, 1 kort 20×80 mm, 4 IDC-hanar 2×5 | Ett kort och en kontakt till strömadaptern |
| [ ] | 10 m svart kopplingstråd, krympslang, flussmedel, distanser | Isolering och montering. Märk de svarta ledningarna i båda ändar |
| [ ] | 4 mono-chassijack 3,5 mm | TRIG, CV1, CV2, OUT |
| [ ] | 3,5 mm mono-patchkablar | 3 för TRIG + CV1 + OUT, 4 med CV2. Bilden visade 2. Ta med extra vid behov |
| [ ] | 2 linjära B10K-potentiometrar och 2 rattar | Masterdist och Twister |
| [ ] | 6 momentana, normalt öppna knappar | Presetval |
| [ ] | 10 röda 3 mm LED, 2 hållare, 10 motstånd 1 kΩ | En LED med seriemotstånd till triggerindikering |
| [ ] | SparkFun Qwiic OLED 1,3 tum 128×64, Qwiic till 4 stift | Display |
| [ ] | USB-A till Micro-B med data | Programmering |

Om 5 V-regulatorn från varukorgen följde med lägger vi den åt sidan. Poden ger oss båda matningsspänningarna.

**Ta med till workshopen** en dator med Git Bash och Daisy-verktygen, en sequencer med 0–5 V trigger, en eller två CV-källor inom ±5 V och en mixer eller utgångsmodul som klarar Eurorack-nivå. Kontrollera att kablarna passar även i andra änden.

## Fortsätt här nästa gång

| Punkt | Senaste läge |
|---|---|
| Hårdvara | Väntar på leverans. Kontrollera först att kabeln har 16 poler mot Pod och 10 mot adaptern |
| Firmware | Tidigare patch-usb flashad. Ny version med sex ljud byggd, ännu inte flashad. [Spela in igen i Windows](test.md#usb-test-i-windows). Byt till patch-demo när ljudmatningen är verifierad |
| Senast godkända test | Två identiska USB-inspelningar från Daisy och uppspelning i Windows. Analog utgång och reglage återstår |
| Nästa steg | Inventera delarna och identifiera stift 1 på kontakterna |

För att återuppta i en ny chatt kan du skriva följande.

> Nu har Kicki-delarna kommit. Läs AGENTS.md och docs/kicki/README.md. Fortsätt från senaste anteckningen och hjälp mig ett steg i taget fram till samtidig trigger, CV och ljud ut.
