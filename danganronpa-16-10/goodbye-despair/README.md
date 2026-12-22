# Danganronpa 2: Goodbye Despair in 16:10

## Install

1. Close the game.
2. Download the zip from the Releases page and copy `d3dx9_43.dll` into the game's folder, next to `DR2_us.exe`. In Steam: right-click the game > Manage > Browse local files.
3. Start the game at a 16:10 resolution, such as 1920x1200 or 2560x1600.

Each game has its own `d3dx9_43.dll`. The one for Trigger Happy Havoc won't work here.

**To uninstall**, delete `d3dx9_43.dll` from the game's folder. None of the game's own files are changed.

## What it does

- Exploration, trials and other 3D scenes show more at the top and bottom. In the side-scrolling areas all the extra room is at the top, because the scenery ends at the bottom of the original picture.
- Menus, dialogue, text and the trial minigames are laid out for the taller screen.
- Full-screen CGs keep their original shape, so they have a thin black strip above and below. They aren't cropped or stretched.
- Save thumbnails are adjusted to match.

## Compatibility

- Made for the Steam version of `DR2_us.exe` with this SHA-256:
  `8840bd4fd7aa2aaccb376f141e8ea12fce265107c2d94b87d243f77356893c4b`
  The patch checks the game's code before changing anything. If your version is different, it should stay off and the game should run as usual.
- Tested on one Windows PC, at 2560x1600. Other 16:10 resolutions should work, but haven't been tried.
- Checked mostly in chapter 3 and its class trial, plus Island Mode and Magical Girl Miracle Monomi. Something may still be out of place in other chapters.
- At 16:9 the patch turns itself off. It does turn on at 3:2 and 4:3, but those are untested.
- Steam Deck and Linux are untested. You will probably need this launch option: `WINEDLLOVERRIDES="d3dx9_43=n,b" %command%`

## Known issues

- Character portraits and cut-ins are about 10% larger than in the original.
- The Island Mode background has a thin mirrored strip at the top and bottom.
- In Magical Girl Miracle Monomi, black patches can show behind the trees at the top, where the level has no scenery.

If something is out of place, please open an issue with a screenshot, your resolution, and where in the game it happened.

## How it works

The game loads `d3dx9_43.dll` for a single function. This DLL takes its place, passes that function on to the real one in Windows, and patches the game in memory. The game draws everything on a 960x544 canvas. The patch makes that 960x600 and decides where each piece goes.

## Building

You need the 32-bit MinGW-w64 compiler (`sudo apt install gcc-mingw-w64-i686` on Debian, Ubuntu or WSL). Then run:

```
./build.sh
```

- `build/release/` has the version for players.
- `build/dev/` has one that also writes a log. In that version, F10 saves a screenshot and a list of everything drawn into `dr2_1610_captures`. These contain game art, so please don't commit them.
