# personal-webpage-in-C

**Access at → [calvinKLyeung.github.io](https://calvinKLyeung.github.io/)**

A personal site written in C. No HTML markup, no CSS — the whole page is laid
out in [Clay](https://github.com/nicbarker/clay), compiled to WebAssembly, and
drawn by Clay's HTML renderer.

Built on top of Clay's [`clay-official-website`](https://github.com/nicbarker/clay/tree/main/examples/clay-official-website)
example, which supplies `clay.h`, the WASM build and the renderer in
`index.html`. The layout in `main.c` was replaced with this site; the
scaffolding is upstream's.

## Build

```sh
bash build.sh          # needs clang with a wasm32 target
```

Everything lands in `build/`. It needs to be served over HTTP — opening
`index.html` from disk won't load the `.wasm`:

```sh
cd build && python3 -m http.server 8000
```

## Deploy

`build/` is gitignored, so there is nothing for Pages to serve from the branch.
`.github/workflows/pages.yml` compiles the wasm on a runner instead and
publishes `build/` as the Pages artifact — every push to `main` redeploys.
Because the repo is named `<user>.github.io`, the site is served at the domain
root, which is what keeps the absolute `/clay/...` asset paths working.

## Layout

| | |
|---|---|
| `main.c` | The entire site — content, layout, theming, interaction |
| `clay.h` | Clay, vendored unchanged |
| `index.html` | Clay's HTML/canvas renderer + the WASM loader |
| `build.sh` | clang → `build/clay/index.wasm` (~131kb) |
| `fonts/`, `images/` | Literata and IBM Plex Mono; everything the page serves |
| `assets-src/` | Full-res masters and SVG sources. Not shipped |

## Design

Set in Literata, with IBM Plex Mono for tech stacks, in one 800px
column under a centred nav. Colours are semantic tokens in a `Theme` struct, one
per season (`THEMES`, picked by `PALETTE`), so every reference goes through `T->`:

| Role | Colour |
|---|---|
| Ground, nav hover, tag text | `#FFFFFF` |
| Text | `#222222` |
| Secondary | `#666666` |

| Season | Nav strip | Link hover, employer tags |
|---|---|---|
| Spring | `#E7B9CA` | `#984E6D` |
| Summer | `#2D3B62`, with `#B8C1D6` nav text | `#5066A6` (tags stay on `#2D3B62`) |
| Autumn | `#E6BFA5` | `#975726` |
| Winter | `#ACD0D1` | `#2F7679` |

Add `?season=summer` (or `spring`, `autumn`, `winter`) to the address to
preview another season's colours and effect.

Home, Projects, Experience, Education and Interests are pages — only the
selected one renders. Home carries every project in a sideways-scrolling row,
then each job and degree in brief (`.home`), skills, then the interests. Photos,
players and links added to an interest (`.photos`, `.spotify`, `.videos`, `.links`) show on
its page only. Photos open enlarged when pressed.

Projects can filter by language, but `FILTERS_SHOWN` currently caps the row
at `All`; every project still carries a `.lang`, so raising it to `LANG_COUNT`
brings the chips back.

Thumbnails take their height from each image's own aspect ratio, so nothing is
cropped or letterboxed. Diagrams in `images/` are copies of the SVGs in
`assets-src/`, served as SVG so they stay sharp at any pixel density.

## Notes

- `index.html` scales every font size by `0.8`, so font sizes in `main.c` are
  design pixels ÷ 0.8. Every other measurement is design pixels.
- `build.sh` deletes `build/clay/{fonts,images}` before copying. `cp -r` merges
  without removing, so assets deleted from `images/` used to keep shipping.
  **Re-run the build after changing any asset** — the served copy is a copy.

Eight local divergences from upstream Clay's renderer, all in `index.html`:

- **`letterSpacing`** is measured but never drawn upstream; it is applied here in
  the measure path and both renderers.
- **`object-fit: cover`** on images, so a source of a different shape crops
  rather than stretches.
- **Scroll reset.** Opening a page returns to the top, or to a project's row when
  opened from its image on Home. The footer's "Back to top" works the same way
  (`BACK_TO_TOP`). The browser owns the scroll offset in the HTML renderer, so
  this reads the exported `ACTIVE_SECTION`.
- **Addresses.** The current page is kept in the hash (`/#interests`), so refresh,
  back and shared links work. `SECTION_HASHES` must match the `Section` enum.
- **Carousel buttons.** `main.c` sets the exported `CAROUSEL_TARGET` and
  `CAROUSEL_TO`; the renderer scrolls that element there and resets it. The
  skills row also drifts in a loop (`LOOP_TARGET`, `LOOP_PERIOD`).
- **Taps.** Upstream treats first touch as a press, so a swipe that starts on a
  button activates it. Taps now come from the browser's emulated mouse events.
- **Embeds.** An image whose address contains `/embed/` becomes an iframe, which
  is how the Spotify and YouTube players on Interests work.
- **Link navigation.** Upstream sets `window.location` on mousedown *and* leaves
  the `<a href>` to fire, navigating twice; bot-protected hosts reject the
  aborted-then-repeated request. The anchor now handles it alone, and external
  links get `target="_blank" rel="noopener noreferrer"`.

## Credits

- [Clay](https://github.com/nicbarker/clay) by Nic Barker — zlib/libpng licence
- [Literata](https://github.com/googlefonts/literata) and [IBM Plex Mono](https://github.com/IBM/plex) — SIL Open Font License 1.1
- Skill logos from [Devicon](https://github.com/devicons/devicon) (MIT) and [Simple Icons](https://github.com/simple-icons/simple-icons) (CC0); trademarks belong to their owners
- Layout inspired by [jmkettle.com](https://jmkettle.com); colours by [yorushika.com](https://yorushika.com)
