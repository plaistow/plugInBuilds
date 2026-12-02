# Building vocoderGrid Skin (and Long Hall) for Windows 11 + Pro Tools 2026.11

What you get on Windows: `vocoderGrid Skin.aaxplugin` (Pro Tools) and `vocoderGrid Skin.vst3` (other DAWs).
There is no "MIDI" version on Windows: Pro Tools AAX effects cannot receive MIDI.
The Mac AU build is unchanged (Mac still builds AU + the MIDI version).

## 1. One-time setup (Windows 11)
1. Visual Studio 2022 Community (free) or "Build Tools for Visual Studio 2022". In the installer tick
   **Desktop development with C++** (includes the Windows SDK and CMake).
2. Git for Windows (CMake downloads JUCE 8.0.4 from GitHub on the first configure). The AAX SDK is bundled inside JUCE 8, so there is nothing else to download to *build*.
3. Copy this folder to the PC, e.g. `C:\audioPlugins\vocoderGridSkin`. Do NOT copy the Mac `build` folder.

## 2. Build
Open "x64 Native Tools Command Prompt for VS 2022" (Start menu), then:

    cd C:\audioPlugins\vocoderGridSkin
    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release --target VocoderGridSkin_AAX VocoderGridSkin_VST3

Results are in `build\VocoderGridSkin_artefacts\Release\AAX\` and `...\VST3\`.
(Long Hall: same steps in its folder, targets `LongHall_AAX LongHall_VST3`.)

## 3. Install
Run Command Prompt **as Administrator**:

    xcopy /E /I /Y "build\VocoderGridSkin_artefacts\Release\AAX\vocoderGrid Skin.aaxplugin" "C:\Program Files\Common Files\Avid\Audio\Plug-Ins\vocoderGrid Skin.aaxplugin"
    xcopy /E /I /Y "build\VocoderGridSkin_artefacts\Release\VST3\vocoderGrid Skin.vst3" "C:\Program Files\Common Files\VST3\vocoderGrid Skin.vst3"

## 4. The Pro Tools catch: signing
Retail Pro Tools (including 2026.11) only loads AAX plug-ins that are signed with PACE/Avid tools. An unsigned
`.aaxplugin` will not appear in a normal Pro Tools install. Options:
- **Pro Tools Developer** (free test build for registered AAX developers): loads unsigned AAX. Sign up at developer.avid.com/aax.
- **Sign your own plug-in** for normal Pro Tools: Avid must approve you as a publisher first, then PACE issues the signing tools (`wraptool`) and you need an iLok. Start with Avid's developer sign-up.
- Meanwhile the VST3 loads in any VST3 host on the PC, which is a quick way to check the Windows build.

## 5. Not yet tested
Nothing here has been compiled on Windows. Things to watch on first run: the embedded hand font and system font
(grid numbers use the Windows UI font), Pro Tools' key-input (sidechain) routing for the carrier,
and whether step grids lock to the Pro Tools transport (tempo/meter come from Pro Tools).
Settings (knob style) are saved in `%APPDATA%\vocoderGridSkin\`.
