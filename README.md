# WiiRS MiNI 0.5.15

Przy głośniku wybierz utwór strzałkami. A (Enter na klawiaturze) włącza lub zatrzymuje zaznaczony utwór. Muzyka gra także po powrocie do pokoju.

Zaczynasz w kurtce, która zajmuje miejsce na przedmiot. Naciśnij B (Backspace na klawiaturze), aby zostawić ją na podłodze. Z pustymi rękami podejdź do kurtki i naciśnij B, aby ją ponownie założyć.

Izometryczny pokój samorządu MiNI PW. Siatka ma 10 × 16 pól po około pół metra. Podgląd renderuje w rozdzielczości 448 × 252 (16:9). Ta wersja została zbudowana na Windows.

## Sterowanie

| Platforma | Ruch | Interakcja | Wyjście |
|---|---|---|---|
| Wii Remote | Krzyżak | A | HOME |
| GameCube | Krzyżak lub analog | A | START |
| Windows | Strzałki | A lub Enter | Escape |

W podglądzie używaj strzałek oraz A lub Enter. B lub Backspace zamyka zbliżenie. Można nieść jeden przedmiot. Wybierz przedmiot w lodówce strzałkami, zabierz go przyciskiem A i odłóż ponownie do tej samej przegródki. Laptopy można przekładać między dwoma miejscami na stole.

Z pierogami podejdź do mikrofalówki i naciśnij A. W zbliżeniu kolejne A wkłada paczkę do środka. Po animacji wracasz do pokoju i mikrofalówka odlicza 30 sekund. Sygnał i wykrzyknik oznaczają, że można otworzyć drzwiczki i wyjąć paczkę. Przycisk A pozwala też usiąść na kanapie lub na każdym krześle. Wstajesz przyciskiem A albo ruszając z miejsca.

Przy dwóch środkowych krzesłach przy stole możesz nacisnąć A na siedząco, żeby podnieść lub odłożyć przypisany laptop. B lub strzałka podnosi postać z krzesła.

Z laptopem w ręce możesz użyć mikrofalówki. Po 10 sekundach wybuch wywołuje pożar. Na ekranie „Koniec WRS” przycisk A lub Enter zaczyna poziom od nowa.

## Budowanie wersji Wii

Z katalogu repozytorium w PowerShellu uruchom:

```powershell
& .\tools\release-wii.ps1
```

Skrypt kompiluje grę przez WSL i zapisuje paczkę Homebrew Channel w `build/`. Numer wydania bierze z `apps/wrs-mini-simulator/meta.xml`. Z opcją `-PackageOnly` pakuje istniejący `boot.dol`. Do pakowania potrzebny jest Python 3.10 lub nowszy.

Zainstaluj grupę `wii-dev` w środowisku [devkitPro](https://devkitpro.org/wiki/Getting_Started). W jego terminalu przejdź do katalogu projektu i uruchom `make`. Na WSL można także użyć `bash tools/build-wsl.sh`, który wyszukuje wcześniejsze SDK i w razie potrzeby pobiera przypiętą warstwę oficjalnego obrazu devkitPro.

Kompilacja zapisuje `apps/wrs-mini-simulator/boot.dol`. Otwórz ten plik w Dolphin lub skopiuj katalog `apps` na nośnik FAT32 do Homebrew Channel. Gra ma wbudowane grafiki.

## Edycja pokoju

- `tools/art.py` zawiera rozstawienie mebli i rysowanie sprite’ów. Do regeneracji użyj `python -m pip install Pillow` i `python tools/art.py`.
- `assets/sprites/` zawiera przezroczyste PNG, w tym 16 klatek postaci. `assets/room.png` zawiera płytki, ściany i okna. Skrypt zamienia je na tablice RGB565 w `source/art_data.c`.
- `source/game.c` obsługuje ruch, obrysy kolizji i stany interakcji. `source/render.c` składa warstwy i porównuje głębię widocznych fragmentów sprite’ów. Cienkie elementy używają uproszczonego obrysu obiektu.
- `source/wii.c` obsługuje Wii Remote, GameCube, obraz GX oraz proporcje 4:3 i 16:9.
- `tools/windows.c` uruchamia ten sam kod gry i renderera w natywnym oknie Windows.

## Test logiki i renderera

W środowisku z GCC uruchom:

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -Isource tools/check.c source/game.c source/render.c source/art_data.c source/closeup_data.c source/music.c -lm -o host-check
./host-check
```

Test sprawdza ruch i bezczynność postaci, dostępność interakcji, wszystkie krzesła, podnoszenie i odkładanie laptopów i przedmiotów z lodówki oraz pełny cykl podgrzewania. Zapisuje klatki w formacie PPM.
