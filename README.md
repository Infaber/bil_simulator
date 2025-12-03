# 3D Driving Simulator

Kandidatnummer: 10037

Et lite 3D‑spill der du kjører en bil i en fysisk simulert verden med uendelig vei, powerups, coins, HUD og flere kameramoduser.


## Innhold

1. Hva er dette?
2. Hva kan det gjøre?
3. Hvordan skal det brukes?
4. Teknologier og avhengigheter
5. Arkitektur og mappestruktur
6. Forenklet UML‑klassediagram av egendefinerte typer
7. Refleksjon (fornøyd / forbedringspotensial)
8. Bygging og kjøring (Windows, Linux, macOS)
9. Testing (Catch2)
10. Kontinuerlig integrasjon (CI)
11. Kilder

---

## 1. Hva er dette?

Dette er en 3D bil‑simulator skrevet i C++ som demonstrerer:
- 3D‑grafikk med threepp (OpenGL)
- Fysikksimulering og kollisjoner med Bullet Physics
- En enkel, fullstendig game loop (input → fysikk → spilllogikk → rendering → HUD)
- Powerups, coins og effekter
- Uendelig generert vei med `TerrainStreamer`
- HUD for helse, fart, coins og tilstander
- Line‑follower mode (Pure Pursuit Controller)
- Flere kameramoduser (tredjeperson, cinematic vinkler)

Prosjektet har blitt utviklet med fokus på robusthet (reset, streaming, kollidere) og ytelse.

---

## 2. Hva kan det gjøre?

Kjernefunksjoner:
- Åpner et 3D‑vindu og viser en komplett scene
- En bil som kan styres i sanntid med tastatur
- Full fysikk (tyngdekraft, kollisjoner, skade ved sammenstøt, enkel fjæring via raycasting)
- Powerups (jump/size/speed‑boost) og coins
- Dynamisk HUD: coins, helse, fart, skade‑flash, Victory/ Game Over
- Kamera‑moduser (Third person, Cinematic)
- Reset av spillet og line‑follower (Pure Pursuit)
- Uendelig terreng som streamer inn i sanntid mens du kjører

---

## 3. Hvordan skal det brukes?

### 3.1 Kontroller

| Handling               | Tast      |
|------------------------|-----------|
| Kjør fremover          | W         |
| Bakover                | S         |
| Venstre                | A         |
| Høyre                  | D         |
| Bruk powerup           | SPACE     |
| Bytt kamera            | Q         |
| Aktiver linje‑følger   | L         |
| Reset                  | R         |
| Avslutt                | ESC       |

### 3.2 Spillflyt
1. Start programmet, et 3D‑vindu åpnes med bilen på en uendelig vei
2. Kjør rundt og plukk opp powerups og coins
3. Powerups gir midlertidige effekter (jump, boost, size‑up)
4. Coins øker poengsummen
5. Ved 20 coins → Victory (cinematic + line follower)
6. Ved 0 helse → Game Over (HUD)
7. Trykk R for å resette (bilposisjon, HUD, line follower, helse/coins)

---

## 4. Teknologier og avhengigheter

- Språk: C++20
- Grafikk: `threepp` (OpenGL)
- Fysikk: `Bullet Physics`
- Test: `Catch2`
- Bygg: `CMake`
- IDE: CLion (valgfritt)

Eksterne avhengigheter hentes via CMake (`_deps`) ved konfigurasjon. På Linux krever threepp/GLFW X11‑relaterte pakker (se byggekapittelet).

### Audio og Sky shader
- **Audio**: Inspirert av logikken i markaren sitt threepp‑eksempel, men tilpasset programmet. Motorlyd restartes ved ny akselerasjon (for å unngå «fortsetter der den slapp»), med enkel tilstandslogikk for idle/accel og volum/frekvens‑justeringer.
- **Sky shader**: Basert på markaren sin shader, men **skreddersydd** til dette prosjektet. Verdier er finjustert (turbidity, rayleigh, mieG) og **solposisjon/retning** er korrigert for å unngå overeksponert hvit skjerm ved oppstart. Far‑plane og dome‑radius er økt slik at sky‑kuppelen ikke klippes av kameraet, og shaderen gir realistisk dagslys/nattsky etter preferanser.

---

## 5. Arkitektur og mappestruktur

Forenklet oversikt (prosjektrot):

```
CMakeLists.txt
apps/
  main.cpp
include/
  App.hpp
  Car.hpp
  EngineAudio.hpp
  InputHandler.hpp
  game/
  physics/
  scene/
  utils/
src/
  App.cpp
  EngineAudio.cpp
  InputHandler.cpp
  game/
  physics/
  scene/
assets/
  cars/ ...
  powerups/ ...
  coin/ ...
  sound/ ...
  building/ ...
  tree/ ...
tests/
  CMakeLists.txt
  Test*.cpp
```

Viktige komponenter:
- `App`: Oppstart, game loop, kobling av systemer
- `PhysicsWorld`: Bullet‑wrapping, rigid bodies, raycasts, høyde/terreng, vehicle state
- `TerrainStreamer`: Genererer og streamer inn terreng/vei/props i sanntid
- `RoadGenerator`: Lager vei, kantlinjer og eventuelt senterlinje/line‑collider
- `PowerupManager`: Spawning, oppdatering, pickup, tidsbegrenset/despawn
- `CoinManager`: Spawning, pickup, coin count
- `HUDManager`: HUD for speed, health, coins, Victory/Game Over
- `CameraController`: Kameramoduser (Third person, Cinematic wheel/side/front facing)
- `WheelAnimator`: Synkroniserer hjulrotasjon og (enkel) styrevinkel
- `InputHandler`: Tastatur → game‑handlinger
- `EngineAudio`: Enkel motorlyd (start, stopp, restart ved gass)
- `LineFollowerMode`: Automatisk styring (Pure Pursuit) mot senterlinjen

---

## 6. Forenklet UML‑klassediagram av egendefinerte typer

```
+------------------+
|      App         |
+------------------+
| - scene_         |
| - camera_        |
| - renderer_      |
| - physics_       |
| - streamer_      |
| - hud_           |
| - powerups_      |
| - coins_         |
| - lineFollower_  |
| - input_         |
+------------------+
| + run()          |
| - setupScene()   |
| - restartGame()  |
+------------------+
         |
         v
+------------------+     +-------------------+
|  PhysicsWorld    |     | TerrainStreamer   |
+------------------+     +-------------------+
| - world_         |     | - chunks_         |
| - carBody_       |     | - cfg_            |
| - vehicle_       |     +-------------------+
+------------------+     | +reset()          |
| +step(dt)        |     | +update(dt)       |
| +heightAt(x,z)   |     | +getCenterlineX(z)|
| +rayTest(...)    |     +-------------------+
+------------------+
         |
         v
+-------------------+    +-------------------+
|  PowerupManager   |    |   CoinManager     |
+-------------------+    +-------------------+
| - items_          |    | - coins_          |
| - scene_          |    | - count_          |
+-------------------+    +-------------------+
| +spawn(... )      |    | +spawnRandomCoin  |
| +update(dt)       |    | +update(dt)       |
| +consumeJumpTrig()|    | +coinCount()      |
+-------------------+    +-------------------+

+-------------------+    +-------------------+
|   HUDManager      |    | CameraController  |
+-------------------+    +-------------------+
| - text_ / sprites |    | - mode_           |
| - speed/health    |    | - target_         |
+-------------------+    +-------------------+
| +setSpeed/Health  |    | +setMode(...)     |
| +showVictory()    |    | +update(dt)       |
| +showGameOver()   |    +-------------------+
+-------------------+

+-------------------+
| LineFollowerMode  |
+-------------------+
| - enabled_        |
| - cfg_ / streamer_|
| - prevSteer_/err  |
+-------------------+
| +update(world,dt) |
| +setEnabled(bool) |
+-------------------+
```

*Dette er et forenklet diagram (ikke alle felter/metoder). Det viser koblinger mellom hovedsystemene.*

---

## 7. Refleksjon

### Hva er jeg fornøyd med og hvorfor
- **Arkitektur**: Klare grenser mellom render, fysikk, HUD, input, kamera og gameplay. Gjør endringer forutsigbare.
- **Terrain‑streaming**: Dette er jeg spesielt stolt av. Løsningen streamer terreng og vei sømløst mens man kjører, med lavt minneavtrykk og uten merkbare «hakk». Jeg opplever dette som noe relativt unikt i min løsning sammenlignet med enklere, statiske kart.
- **Line follower**: Modusen tok en del iterasjon og eksperimentering. Jeg testet ulike logikker (bl.a. PID), men det ga ikke ønsket stabilitet – særlig ved høyere hastigheter. Overgangen til **Pure Pursuit** ga et vesentlig mer robust resultat, spesielt ved lav/middels fart, og ble finjustert til å fungere godt med veien som genereres langs Z‑aksen.
- **HUD**: Viser relevante verdier (fart, helse, coins) og states (Victory/Game Over) uten å forstyrre gameplay.
- **Kameramoduser**: Cinematiske vinkler gir god variasjon og presentasjon.

### Forbedringspotensial og hvordan jeg kunne håndtert det bedre
- **Fysikkintegrasjon og colliders**: World‑space OBB og bedre skaleringshåndtering for bygninger/objekter kan fortsatt forbedres. Jeg ville laget en egen util for world‑transform decomposing og OBB‑konstruksjon, og brukt en enhetlig «ensureStaticBody» som håndterer rotasjon/skalering korrekt (med tydelige enhetstester).
- **Reset‑håndtering**: Full «hard reset» midt i frame skaper risiko for use‑after‑free. Løsningen er å flytte reset til starten av frame, og la store systemer leve videre (kun intern tilstand resettes). Jeg ville strammet opp livssyklus og lagt inn guard‑flags og tidlige «return» i loopen (CI tester for reset‑sekvens).
- **Ytelse**: Ved høy fart på line follower blir skjelvinger synlige. Forbedring: adaptiv lookahead basert på fart + filter/low‑pass på styrevinkelen, alternativt MPC/Stanley‑controller.
- **Asset‑robusthet**: CI feilet ved manglende teksturer/obj. Jeg ville lagt en «AssetVerifier» som sjekker paths ved oppstart, logger mangler og faller tilbake til dummy‑assets for stabilitet i CI.
- **Testing**: Flere enhetstester for geometri, fysikkgrenser, streaming‑divisjon‑med‑null og sensorer. Bedre «headless» testmodus med dummy renderer/hud.

Flere av disse valgene ble gjort under tidspress, og med mer tid ville jeg planlagt livssyklusene til subsystemene tydeligere fra start, særlig rundt reset, streaming og collider‑konstruksjon. Debugging av edge‑cases tok også mer tid enn forventet, noe som ga mindre rom for polering av UI/UX‑detaljer og utvidede testscenarier.

**Totalt sett** har prosjektet gitt meg en dypere forståelse for hvordan man bygger systemer der mange subsystemer (fysikk, render, streaming, input, HUD) må samarbeide uten å krasje eller lekke minne.

---

## 8. Bygging og kjøring

### Windows (MSVC)

```powershell
# Konfigurer
cmake -S . -B cmake-build-debug -DCMAKE_BUILD_TYPE=Debug

# Bygg
cmake --build cmake-build-debug --target threepp_bib -j 8

# Kjør
cd cmake-build-debug
./threepp_bib.exe
```

### Linux (Ubuntu) – pakkekrav for threepp/GLFW/X11
Installer pakker før konfigurasjon (CI/README hint):
```bash
sudo apt update
sudo apt install -y \
  libxinerama-dev \
  libxcursor-dev \
  xorg-dev \
  libglu1-mesa-dev \
  pkg-config
```
Bygg og kjør:
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j 8
./build/threepp_bib
```

### macOS (Apple Clang)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j 8
./build/threepp_bib
```

Merk: På macOS må ikke `opengl32` linkes (Windows‑spesifikt). CMake håndterer plattformsavhengige linker via threepp/GLFW.

---

## 9. Testing (Catch2)

Prosjektet inkluderer Catch2‑tester under `tests/`. Bygg og kjør dem slik:

```powershell
# Bygg tester
cmake --build cmake-build-debug --target bil_simulator_tests -j 8

# Kjør tester
cmake-build-debug\bin\bil_simulator_tests.exe -r xml -d yes --order lex
```

På Linux/macOS:
```bash
cmake --build build --target bil_simulator_tests -j 8
./build/bin/bil_simulator_tests -r xml -d yes --order lex
```

Tips:
- Unngå å konstruere full GLRenderer i headless tester.
- Test fokuserer på logiske komponenter (Math, PhysicsWorld height, Powerup/Coins, LineFollower). Headless‑friendly APIer gjør CI stabil.

---

## 10. Kontinuerlig integrasjon (CI)

Denne repoen bruker GitHub Actions til å bygge og teste på tvers av plattformer (Windows, Linux, macOS) der det er hensiktsmessig.

### Template‑inspirasjon
- CI‑oppsettet og prosjektstrukturen er inspirert av **markaren sitt threepp‑template** og **GitHub Actions‑template**. Begge malene ga et godt utgangspunkt for å strukturere programmet, men mye tilpasning var nødvendig for å håndtere prosjektets plattformspesifikke krav.

### Begrensning og tiltak (Linux OOM)
- På GitHub Actions Linux‑runner oppsto **Out Of Memory (OOM)** under bygg av omfattende tredjepartskomponenter (f.eks. eksempelprogrammer i Bullet/GLFW/threepp). For å få CI til å fullføre måtte jeg **drastisk redusere hva som bygges**:
  - Ekskludere/ikke bygge **eksempelprogrammer** og ikke‑kritiske delmoduler.
  - Begrense targets til **kjerneprogrammet** (`threepp_bib`) og utvalgte tester.
- Konsekvens: På grunn av (OOM) måtte jeg **avstå fra å bygge selve programmet** på Linux via Actions i enkelte konfigurasjoner, og heller validere via Windows/macOS, samt kjøre headless tester der mulig.

### Oppsummering
- CI gir god trygghet på tvers av plattformer, men Linux‑runnerens minnegrenser krever aktiv utestenging av unødvendige targets. Malene fra threepp og GitHub var nyttige, men prosjektets tredjepartsomfang gjør selektiv bygging nødvendig.

---

## Kilder

Prosjektet benytter og/eller er inspirert av følgende kilder og rammeverk:
- Bullet Physics (bullet3): https://github.com/bulletphysics/bullet3
- threepp (C++ port av three.js): https://github.com/markaren/threepp
- GitHub Actions workflow‑maler og community‑snippets
- markaren sine threepp‑templates (struktur og CMake‑oppsett)

### TerrainStreamer / RoadGenerator / PropPlacer
- Terrain generation in C++ for Beginners (Unity‑tutorial men god logikkforklaring):
  https://www.youtube.com/watch?v=sNZ2g4qah28
- Plassering av ressurser/vegetasjon, ideer og prinsipper:
  https://grelf.net/forest_terrain.html
- Reddit – r/proceduralgeneration (mye generell kunnskap og inspirasjon):
  https://www.reddit.com/r/proceduralgeneration/

### Fysikk (Bullet)
- Bullet examples (kilde for praktiske mønstre):
  https://github.com/bulletphysics/bullet3/tree/master/examples
- Enkel kollisjonslogikk – referanse:
  https://stackoverflow.com/questions/11175694/bullet-physics-simplest-collision-example

Eventuelle andre tredjepartsressurser er nevnt i kodekommentarer der de er direkte relevante.

---

## Lisens / Kreditering

- threepp, Bullet og Catch2 er tredjepart med egne lisenser
