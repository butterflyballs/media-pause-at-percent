# Media Pause at Percent (Geode mod, GD 2.2081, Windows)

Pauses YouTube, Spotify, etc. when you reach a percentage you pick in Geometry Dash.

## Getting the .geode file (easiest: GitHub, no installs)
1. Create a new GitHub repository and upload everything in this folder, **including the hidden `.github` folder**.
2. Open the repo's **Actions** tab. The "Build Geode Mod" workflow runs automatically (or click **Run workflow**).
3. When it finishes (about 5–10 min), open the run and download **Build Output**. Unzip it to get `custom.media-pause-at-percent.geode`.
4. Put that file in `Geometry Dash/geode/mods/` and restart the game.

## Building on your own PC
Needs the Geode CLI + SDK (`geode sdk install`, then `geode sdk install-binaries`), CMake, and Visual Studio's C++ tools (with a Windows 10/11 SDK).
Pin the SDK to the GD 2.2081 version with `geode sdk update v5.11.2`, then run `geode build` in this folder.

## Files
- `src/main.cpp` — watches your percent, death, pause menu, practice/start pos
- `src/MediaControl.cpp` — pauses/resumes other apps through Windows' media controls
- `mod.json` — settings
