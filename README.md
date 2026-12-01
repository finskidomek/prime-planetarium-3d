# Prime Planetarium 3D / Planetarium Liczb Pierwszych 3D

**Real-time 3D Prime Number Geometry, Riemann Zeta FFT Spectroscopy & PipeWire Audio Sonification Engine written in modern C++17, OpenGL (VBO), OpenMP, and Qt6.**

*(Wersja polska znajduje się poniżej / Polish version below)*

---

![Prime Planetarium 3D](screenshots/overview.png)

---

## Key Features (English)

* **Up to 3,000,000 Prime Numbers in Real Time:** Multi-threaded segmented sieve (`OpenMP`) + hardware-accelerated OpenGL Vertex Buffer Objects (`VBO`) rendering millions of points smoothly at 144+ FPS.
* **Multiple 3D Coordinate Projections & Fractals:**
  * Ulam Sphere & Sacks Spiral
  * Riemann-inspired Spherical & Toroidal mappings
  * Prime Gap 3D Constellation & Custom Mathematical Formula Parser (`x(n), y(n), z(n)`)
* **Inside-Out & Outside-In Camera Views:** Explore prime structures from orbit or step directly inside the celestial sphere (`V`).
* **Real-Time Prime Spectroscopy (FFT):** Live Fast Fourier Transform spectrum analyzer revealing hidden periodicities and harmonics in prime gaps and number sequences.
* **Zero-Overhead PipeWire Real-Time Audio Sonification:** Lock-free ring buffer DSP synthesis translating prime constellations, twin primes, and FFT harmonics directly into polyphonic sound via native `libpipewire-0.3`.
* **Number Sequence Overlays:** Highlight Twin Primes, Sophie Germain Primes, Mersenne Primes, Fibonacci sequence, and custom polynomial tracks on the fly.

### Keyboard Controls

| Key | Action |
| :--- | :--- |
| **Mouse Drag / Scroll** | Rotate 3D camera / Smooth zoom |
| **`V`** | Toggle Inside Sphere / Outside Orbit camera view |
| **`T`** | Toggle crisp 3D Number Labels (auto-thins dense point clouds for clarity) |
| **`1` – `6`** | Toggle mathematical sequence highlights (Twin Primes, Fibonacci, etc.) |
| **`Space`** | Pause / Resume rotation & live sonification |
| **`M`** | Mute / Unmute PipeWire real-time audio engine |
| **`F11` / `Esc`** | Fullscreen toggle / Close overlays |

### Build Instructions (Linux)

#### Dependencies
* C++17 compiler (`GCC` or `Clang`) & `CMake >= 3.16`
* `Qt6` (`Core`, `Gui`, `Widgets`, `OpenGL`, `OpenGLWidgets`)
* `OpenGL` & `OpenMP`
* `libpipewire-0.3` (development headers)

#### Gentoo Linux
```bash
sudo emerge --ask dev-build/cmake dev-qt/qtbase:6[gui,widgets,opengl] media-video/pipewire
```

#### Arch Linux
```bash
sudo pacman -S cmake qt6-base pipewire
```

#### Ubuntu / Debian
```bash
sudo apt install build-essential cmake qt6-base-dev libgl1-mesa-dev libpipewire-0.3-dev
```

#### Compile & Run
```bash
git clone https://github.com/finskidomek/prime-planetarium-3d.git
cd prime-planetarium-3d
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j\$(nproc)
./build/planet_og
```

---

## Najważniejsze funkcje (Polski)

**Natywny silnik wizualizacji 3D liczb pierwszych, spektroskopii Riemanna (FFT) oraz sonifikacji dźwiękowej czasu rzeczywistego (PipeWire), napisany w czystym C++17 z użyciem OpenGL VBO, OpenMP i Qt6.**

* **Do 3 000 000 liczb pierwszych na żywo:** Wielowątkowe sito segmentowe (`OpenMP`) połączone z buforami karty graficznej `OpenGL VBO` renderuje miliony punktów z pełną płynnością.
* **Wiele projekcji 3D i własne wzory matematyczne:** Sfera Ulama, spirala Sacka, rzutowania toroidalne oraz parser własnych równań parametrycznych.
* **Widok z zewnątrz oraz ze środka sfery (`V`):** Możliwość obserwacji bryły z orbity lub wejścia do samego wnętrza sklepienia liczb pierwszych.
* **Spektroskopia liczb pierwszych na żywo (FFT):** Analizator widma częstotliwości ujawniający ukryte okresowości w rozkładzie liczb.
* **Silnik audio czasu rzeczywistego (`libpipewire-0.3`):** Bezblokadowa synteza dźwięku przekładająca rozkład liczb pierwszych i widmo FFT na dźwięk bez obciążania głównego wątku graficznego.
* **Inteligentny tryb czytelności liczb (`T`):** Przy włączeniu etykiet liczbowych przy dużej gęstości chmura punktów automatycznie się przerzedza, zapewniając pełną czytelność cyfr.

### Licencja / License
Projekt udostępniany na licencji **MIT** — szczegóły w pliku `LICENSE`.
