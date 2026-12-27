# PLL-Tone 0.1.0
Editor y corrector de afinación vocal (VST3 + aplicación independiente). C++17, JUCE 8.0.4, CMake.

## Estado de las pruebas
| Qué | Resultado |
|---|---|
| Compilación en Linux (VST3) | Correcta |
| Pruebas del motor (`pll_tests`, voz **sintética**) | Superadas |
| Prueba de integración (`pll_host_test`) | Superada |
| pluginval 1.0.3, nivel 8 (Linux) | Superado |
| Compilación en Windows | **No probada** |
| FL Studio | **No probado** |
| Voces reales / escucha crítica | **No probado** |

## Compilar en Windows 10/11 (64 bits)
Dependencias: Visual Studio 2022 con "Desarrollo para el escritorio con C++", CMake 3.22+, Git.
JUCE 8.0.4 se descarga solo. Ejecuta `build_windows.bat` (la primera vez tarda bastante).

Resultado: `build\PLLTone_artefacts\Release\VST3\PLL-Tone.vst3`

Sin Visual Studio: sube el proyecto a un repositorio de GitHub; en la pestaña *Actions*,
el flujo "Windows VST3" compila y deja el plugin como artefacto descargable.

## Instalar en FL Studio 21+
1. Copia la carpeta completa `PLL-Tone.vst3` a `C:\Program Files\Common Files\VST3\`.
2. En FL Studio: Options > Manage plugins > Find installed plugins.
3. Inserta PLL-Tone como efecto en un canal del mezclador.
4. Arrastra un WAV/AIFF desde el Explorador o pulsa el icono de carpeta.
5. Para reproducir con la canción: engranaje > "Sincronizar con el transporte del host"
   (el audio empieza en el inicio de la canción).

## Uso
| Acción | Control |
|---|---|
| Afinar nota | Arrastrar arriba/abajo (Alt = sin ajuste a la escala) |
| Mover / duración | Arrastrar horizontalmente / arrastrar bordes |
| Separar / unir | Herramienta separar / seleccionar y pulsar M |
| Vibrato por nota | Clic derecho |
| Transición por nota | Herramienta de curva, arrastrar arriba/abajo |
| Dibujar afinación | Lápiz |
| Dejar una nota sin tocar | Goma (otro clic la reactiva) |
| Formantes por nota | Pestaña Formant, arrastrar |
| Zoom | Ctrl+rueda (horizontal), Alt+rueda (vertical) |

## Motor
- **F0:** candidatos YIN con interpolación parabólica y seguimiento Viterbi. Rango 60–1100 Hz.
- **Notas:** tramos sonoros divididos por cambios sostenidos del contorno suavizado.
- **Corrección:** el contorno se separa en centro, deriva lenta y vibrato/microvariación.
  Se corrige el centro y la deriva; el vibrato se conserva. Las transiciones suavizan
  el desplazamiento, no el tono, para no borrar los glissandos.
- **Resíntesis:** TD-PSOLA. Conserva formantes sin estimarlos explícitamente; el desplazamiento
  de formantes remuestrea cada grano. Sin cambios, la salida es idéntica bit a bit al original.

## Implementado
Importación WAV/AIFF mono/estéreo (máx. 10 min); análisis en segundo plano; editor de notas;
selección múltiple; separar, unir, mover, estirar; dibujo; escalas; deshacer/rehacer (100 pasos);
reproducción, stop, loop, navegación; sincronía con el host; exportación WAV 16/24/32f y
frecuencia configurable; cuatro comportamientos; parámetros automatizables; guardado del estado.

## Pendiente y limitaciones
- **Polifónico: no implementado** (botón desactivado). Editar notas dentro de acordes es un
  problema de separación de fuentes que requiere un desarrollo aparte.
- **Hybrid** significa aquí: corregir solo tramos de afinación clara. No es un modo polifónico.
- **No es un corrector en tiempo real** de la entrada: trabaja sobre un archivo cargado.
- No alcanza la calidad de Melodyne. TD-PSOLA puede sonar rugoso con saltos grandes
  (más de 4–5 semitonos), voz rota, aire o reverberación.
- Los cambios se oyen tras recalcular el archivo entero. La automatización no es exacta a la muestra.
- Los knobs no entran en Deshacer.
- El proyecto guarda la **ruta** del audio, no el audio. Si mueves el archivo, hay que volver a
  cargarlo y se pierden las ediciones al hacerlo.
- Sin presets de usuario propios (se pueden usar los del host).
- "Pitch Drift" se expresa en % de deriva eliminada (la referencia mostraba ms).
- La barra de título (minimizar, maximizar, cerrar) la dibuja el host, no el plugin.
- La rejilla usa tempo constante y compás 4/4.
- El logo está recortado de la imagen de referencia. Sustituye `Resources/logo.png`
  por el original y vuelve a compilar.

## Estructura
`Source/` contiene motor (`PitchDetector`, `NoteDetection`, `PitchCorrection`, `FormantProcessor`,
`AudioAnalysis`), reproducción y archivos (`AudioEngine`, `AudioFileManager`), parámetros,
procesador y la interfaz (`PluginEditor`, `NoteEditor`, `CustomLookAndFeel`). `Tests/` las pruebas.

## Licencias
JUCE es AGPLv3 o licencia comercial. Para vender PLL-Tone con el código cerrado necesitas
revisar la licencia de JUCE que te corresponde: https://juce.com/get-juce/
