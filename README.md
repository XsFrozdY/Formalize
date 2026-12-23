# Formalize Designer

Design your own World of Warcraft Forever interface: unit frames, bars, windows,
chat, bags, maps and more, all drawn as vector shapes. Export it, type `/reload`
in game, and the Formalize addon (`Interface\AddOns\Formalize_Addon`) plays it.
In game: `/formalize`, `/fmlz` or `/flz`.

## Start

1. Unzip this folder anywhere (a USB stick works too).
2. Start `Formalize Designer.exe`. Nothing is installed, and nothing is written
   outside this folder.
3. Draw with the tools at the top, arrange items in **Structure** on the left,
   and set them up in **Properties** on the right.
4. **Export** asks once for your WoW Forever folder and installs the addon.

## The store

The store is part of the Designer: browse, download, rate and share from its **Store**
window. There is nothing else to install or update. What you download is always listed
first, above your own presets and those shipped with Formalize.

## Folders

| Folder | What is in it |
|---|---|
| `Support Files\Icons`, `Data` | Toolbar icons and data catalogues (written back if they go missing) |
| `Support Files\Presets` | Elements, downloaded presets and templates |
| `Support Files\Addon\Formalize_Addon` | The addon that Export installs |
| `Support Files\Source` | The full source: `Designer` (C++), `Addon` (Lua) and `Icons` (the toolbar's SVGs). The build process itself isn't shared. |
| `Support Files\Projects` | Your saved projects (`.fpf`) |
| `Support Files\Shared` | Packages you made with Share |
| `Support Files\Settings`, `Cache`, `Logs` | Your settings, autosaves and reports |
| `Plugins\Designer`, `Bridge`, `Addon` | Plugins (`.fdpi`, `.fbpi`, `.fapi`) |

## Command line

```
"Formalize Designer.exe" <project.fpf>
"Formalize Designer.exe" --thumbnail <project.fpf> <out.png> [width height]
"Formalize Designer.exe" --icons <out.png>
"Formalize Designer.exe" --export <project.fpf> <wow folder> [design name] [--diagnostics]
```

## Reporting problems

Reports are saved in `Support Files\Logs\reports.log`. Please suggest missing
features or report bugs at https://github.com/XsFrozdY/Formalize/issues.

## License

Formalize is free to use, change and share for any purpose that does not make
money, under the PolyForm Noncommercial License 1.0.0 (see `LICENSE`).

## Third-party code

Formalize Designer includes these pieces; their licenses are in
`Support Files\Licenses`:

- Lua 5.1 (MIT)
- Clipper2 (Boost Software License)
- NanoSVG (zlib)
- miniz (MIT)
- Monocypher (CC0 / BSD-2-Clause)
- yyjson (MIT)
