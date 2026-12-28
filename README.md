# LexLongcoding link page

A link-in-bio page for Instagram and other socials: your profile at the top, then one card per plugin with its
screenshot, a short description and GitHub / Download / Manual buttons. Plain HTML: no build step, no framework.

```
index.html     the page - all your links are in two lists near the bottom
images/        one screenshot per plugin (JPG or PNG, about 960 px wide is plenty)
```

## Add a new plugin
1. Put its screenshot in `images/`, e.g. `images/my-new-plugin.jpg`.
2. Open `index.html`, find `const PLUGINS = [` (look for **EDIT HERE**), and paste a new block at the **top** of
   the list so the newest plugin shows first:

```js
  { name: "My New Plugin", repo: "LexLongcoding/MyNewPlugin", image: "my-new-plugin.jpg", isNew: true,
    blurb: "One sentence about what it does.",
    kind: "Effects", tags: ["Delay", "VST3", "Standalone", "Windows", "Linux"],
    download: true, manual: "docs/MyNewPlugin-User-Manual.pdf" },
```

| Field | What it does |
|---|---|
| `name` | Title on the card |
| `repo` | `owner/repo` on GitHub - the card and the GitHub button link there |
| `image` | File name in `images/`. Leave `""` and the card shows the plugin's initials instead |
| `isNew` | Shows a pink NEW badge. Remove it from the older card when you add the next one |
| `blurb` | One or two sentences |
| `kind` | The filter button it appears under: `Synths`, `Drums`, `Effects`, `Mixing`, `Eurorack` - or any new word, and a new filter button appears |
| `tags` | Small labels (formats, platforms, type) |
| `web` | A full link to a version that runs in the browser - adds a **Play online** button |
| `download` | `true` adds a Download button to the repo's latest release. Or give a full link (as the Warps tuner does) to point it somewhere else. Leave it out until a new repo has its first release |
| `manual` | Path to the manual inside the repo (or a full `https://` link). Leave it out for no Manual button |

3. Save, commit and push. GitHub Pages updates in about a minute.

Your profile links (GitHub, Instagram, YouTube, Bandcamp, email) are in `const PROFILE` just above. Fill in a link
and its button appears; leave it `""` and it stays hidden.

The search box looks through each card's name, kind, tags and blurb, and the **Play online** filter shows every card
that has a `web` link, so new plugins work with both automatically. Keep blurbs to about 200 characters.

`images/social-card.jpg` (1200x630) is the picture shown when the page is shared as a link.

## Put it online (free, GitHub Pages)
1. Create a repository called **`LexLongcoding.github.io`** (public) and upload these files to it
   (`index.html`, `README.md` and the `images` folder).
2. In the repo: **Settings -> Pages -> Build and deployment -> Source: Deploy from a branch**, branch `main`, folder `/ (root)`.
3. After a minute the page is live at **https://lexlongcoding.github.io** - put that link in your Instagram bio.

(Any other repo name works too; the address is then `https://lexlongcoding.github.io/<repo-name>/`.)

## Hosted web versions
- `virtualneon/`: the playable Virtual Neon synth (https://lexlongcoding.github.io/virtualneon/) and its manual. To update it, copy
  `VirtualNeon.html` from the VirtualNeon repo to `virtualneon/index.html`.
- `bassline-yf21/`, `blackbird/`, `dark-skies/`, `decu6000/`, `dzira/`, `voices/`, `woggledrum/`: browser versions of those instruments. Each is one
  self-contained `index.html` (the plugin's own C++ DSP compiled to WebAssembly, run in an AudioWorklet, plus a web UI); no build
  step here. To rebuild one after changing its plugin, use the `web-ports` sources (`build_all.sh`) and copy the new
  `out/<name>/index.html` over the old one. `woggledrum/` is built from the WoggleDrum repo itself: run `web/build.sh` there
  and copy `web/out/index.html`.
- `midnight-zero/`: Midnight Zero, built the same way. Its sources are here in `midnight-zero/src/`. To rebuild it after changing the plugin, run
  `midnight-zero/src/build.sh /path/to/MidnightZero` (the script lists what it needs). The drum sequencer is the plugin's own
  `Source/seq/Sequencer.h`, and its pattern sets use the same `.mzpattern` files. Saved sounds and patterns live in the
  visitor's browser (localStorage) and download as the plugin's own `.mzpatch`, `.mzkit` and `.mzpattern` files. Not in the web version:
  MIDI file playback and saving single drum voices.

## Notes
- Instagram opens links in its own browser; everything here works there (no pop-ups, no downloads started by the page).
- Fonts (Orbitron, Inter, Share Tech Mono) load from Google Fonts.
- The city skyline, stars and hologram are drawn in code - no image files - and are the same on every visit.
