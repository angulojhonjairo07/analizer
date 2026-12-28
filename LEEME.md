# DJ JHOON AUDIO ANALYZER PRO (Fase 1)
Estado: **sin compilar todavía**.

## Compilar en GitHub
Sube el contenido de esta carpeta (incluida `.github`) a la raíz de un repositorio nuevo.
En Actions, abre "Windows x64" y descarga el artefacto.

## Compilar en tu PC
Necesitas Visual Studio con C++, CMake y Git:

    cmake -B build -A x64
    cmake --build build --config Release

## Instalar y probar
1. Copia la carpeta `.vst3` a `C:\Program Files\Common Files\VST3\`.
2. En FL Studio 26, busca plugins nuevos e insértalo en un canal del mixer.
3. Comprueba: el audio suena igual, cambian las pestañas, aparece el Sample Rate,
   y el tamaño se conserva al reabrir el proyecto.
4. Abre el `.exe` de la carpeta Standalone.
