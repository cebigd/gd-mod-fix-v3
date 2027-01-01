# DeathCam GD

Mod **Geode SDK** per **Geometry Dash 2.2091** che ti permette di zoomare con la rotellina del mouse e muovere liberamente la telecamera appena muori, così puoi vedere esattamente dove e come sei morto.

## Comandi quando muori
- **Rotellina del mouse**: zoom avanti/indietro centrato sullo schermo (da `1x` a `6x`)
- **Click sinistro + trascina**: sposta la telecamera ovunque nel livello
- **WASD / Frecce**: movimento fluido con la tastiera
- **H**: mostra/nascondi le hitbox di spine, blocchi e giocatore
- **C**: ricentra la visuale sul punto esatto di morte
- **R / Invio**: respawn immediato e reset della telecamera

## Come compilare la mod (2 modi)

### Opzione 1 — Cloud gratis con GitHub Actions (senza installare Visual Studio)
1. Crea un repository su GitHub e carica tutti i file estratti dallo ZIP (inclusa la cartella `.github/workflows/build.yml`).
2. Vai nella scheda **Actions** su GitHub e avvia il workflow **Build DeathCam GD (.geode)**.
3. A fine build scarica l’artifact Windows/Mac/Android contenente il file `tuo-nome.deathcam-gd.geode`.
4. Copia il file `.geode` nella cartella `geode/mods` di Geometry Dash e avvia il gioco.

### Opzione 2 — Compilazione locale con Geode CLI
1. Installa [Geode CLI](https://docs.geode-sdk.org/getting-started/geode-cli) e l’SDK per Geometry Dash `2.2091`.
2. Apri il terminale nella cartella della mod ed esegui:
```bash
geode build
```
3. Troverai il file `.geode` pronto in `build/` (oppure copiato automaticamente nella cartella mod del gioco).

## File inclusi
- `mod.json` — metadati, versione Geode e impostazioni modificabili in-game
- `src/main.cpp` — codice C++ completo con hook su `PlayLayer`, `CCMouseDispatcher` e `CCKeyboardDispatcher`
- `CMakeLists.txt` — configurazione CMake pronta per Geode SDK
- `.github/workflows/build.yml` — compilazione automatica multi-piattaforma su GitHub
