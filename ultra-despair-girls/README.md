# Danganronpa Another Episode: Ultra Despair Girls in 16:10

## Install

1. Close the game.
2. Download the zip from the Releases page and copy `dinput8.dll` into the game's folder, next to `game.exe`. In Steam: right-click the game > Manage > Browse local files.
3. Start the game at a 16:10 resolution, such as 1920x1200 or 2560x1600.

**To uninstall**, delete `dinput8.dll` from the game's folder. None of the game's own files are changed.

## What it does

- The 3D world shows more at the top and bottom.
- Health and batteries sit in the top corner, and the Truth Bullet wheel, ammo and pickups in the bottom corner.
- Menus, dialogue and text are laid out for the taller screen.
- Full-screen CGs keep their original shape, so they have a thin black strip above and below. They aren't cropped or stretched.

## Compatibility

- Made for the Steam version of `game.exe` with this SHA-256:
  `3f5a73d929df5b42abcfd5b65ce999dcc6abaae6a04dbebedd3156955b972d26`
  The patch checks the game's code before changing anything. If your version is different, it should stay off and the game should run as usual.
- Tested on one Windows PC, at 2560x1600. Other 16:10 resolutions should work, but haven't been tried.
- Checked mostly in chapter 4, plus the title screen and pause menu. Something may still be out of place in other chapters, boss fights or minigames.
- At 16:9 the patch turns itself off. It does turn on at 3:2 and 4:3, but those are untested.
- Steam Deck and Linux are untested. You will probably need this launch option: `WINEDLLOVERRIDES="dinput8=n,b" %command%`
- It can't be used together with another mod that also comes as a `dinput8.dll`.

If something is out of place, please open an issue with a screenshot, your resolution, and where in the game it happened.

## How it works

The game loads `dinput8.dll` for a single function. This DLL takes its place, passes that function on to the real one in Windows, and patches the game in memory. The game thinks in a 960x544 picture, and camera, mouse and game logic keep doing so. Only while a frame is being drawn does the picture become the whole window: the camera shows more, and each 2D piece is moved to its place on a 960x600 canvas, based on which of the game's files it comes from.

## Building

You need the 64-bit MinGW-w64 compiler (`sudo apt install gcc-mingw-w64-x86-64` on Debian, Ubuntu or WSL). Then run:

```
./build.sh
```

- `build/release/` has the version for players.
- `build/dev/` has one that also writes a log. In that version, F10 saves a screenshot and a list of everything drawn into `udg_1610_captures`. These contain game art, so please don't commit them.
