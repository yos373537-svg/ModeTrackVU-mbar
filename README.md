# ModeTackVU Ámbar 1.0.0

Compresor estéreo / dual mono en C++17 y JUCE 8.0.4 (VST3, Standalone; AU en macOS).

## Compilar en Windows o macOS
Necesitas CMake 3.22+, Git y Visual Studio 2022 (C++) o Xcode.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

El plugin queda en `build/Ambar_artefacts/Release/VST3/`. Cópialo a
`C:\Program Files\Common Files\VST3` (Windows) o `~/Library/Audio/Plug-Ins/VST3` (macOS).

Sin instalar compiladores: sube esta carpeta a un repositorio de GitHub; el flujo
`.github/workflows/build.yml` genera los binarios de Windows y macOS (pestaña Actions).

## Uso
- Doble clic en una perilla: valor por defecto. Shift + arrastrar: ajuste fino.
- Clic en un medidor VU: alterna salida (VU) y reducción de ganancia (GR).
- Menú ☰: detector (Auto/Peak/RMS) y knee. "2x": oversampling.
- LINK: el canal derecho usa los controles del izquierdo. STEREO: detección compartida.

## Pruebas
    cmake -B build -DAMBAR_TESTS=ON && cmake --build build --target AmbarTests --config Release

## Licencia de JUCE
Antes de vender el plugin, revisa las condiciones de licencia de JUCE.
