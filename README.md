# Playlist Shortcuts

A RepriseOS extension that puts the playlists you choose on the Main Menu.

Open **Settings → Choose Playlists** (just below Main Menu). It lists every playlist on
the iPod. Select a playlist to tick it ("On") and select it again to untick it. Up to 8
playlists can be ticked. Each one appears on the Main Menu under Playlists, and choosing
it opens its songs in playlist order, the same way the stock Playlists menu does.

The stock Playlists row stays where it is. In **Settings → Main Menu** your chosen playlists
are listed indented under Playlists, so you can hide one there without unticking it.

## How it works

- `library.c` (built as ARM) reads the playlists through the firmware's GameMetadata
  library calls. To open one it selects the matching list on a library-browser model and
  pushes the stock Songs screen with that model, as Cover Grid does for an album.
- Each Main Menu slot stores the playlist's iTunes persistent id, so the shortcut follows
  the playlist across syncs, and a rename in iTunes shows up the next time you open
  Choose Playlists.
- If a shortcut's playlist is no longer on the iPod, choosing it opens Choose Playlists.
- Changes are written to disk when Choose Playlists closes, so a hard reset straight after
  doesn't lose them.

## Build

```sh
make SDK=~/toolchains/rvx-sdk-2.4 PYTHON=python3.14 CROSS_COMPILE=~/toolchains/rockbox-arm/bin/arm-elf-eabi-
```

`python3 assets/render.py` redraws the Settings icon (needs ImageMagick).
