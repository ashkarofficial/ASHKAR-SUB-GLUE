# Building ASHKAR SUB-GLUE (Windows 64-bit VST3)

## Prerequisites
1. Windows 10/11 (64-bit)
2. Visual Studio 2022 (Desktop development with C++ workload)
3. CMake 3.22+ and Git

## Build Steps
```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target AshkarSubGlue_VST3
```

## Output Location
The compiled plugin bundle will be generated at:
`build/AshkarSubGlue_artefacts/Release/VST3/ASHKAR SUB-GLUE.vst3`
and automatically copied to `C:\Program Files\Common Files\VST3\`.

## DAW Sidechain Verification
- **FL Studio**: Wrapper Settings -> Processing -> Map Sidechain Input 1 to Kick channel.
- **Ableton Live**: Sidechain dropdown in plugin header -> Select Kick track.
- **Reaper**: Drag Kick track route onto ASHKAR SUB-GLUE channels 3/4.
