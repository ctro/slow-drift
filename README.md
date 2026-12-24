# Slow Drift

Generative ambient and lofi firmware for the M-VAVE FM-1. Switch it on and it is already playing: a drone, slow chords, a melody, a soft beat. Every start is somewhere else.

![Slow Drift on the FM-1's screen: a blue star unfolding on dark green, the world's name, its chords and its scale](docs/card.png)

- [Play it in the browser](https://ctro.net/slow-drift/emu/): the same program as on the synth
- [Install it](https://ctro.net/slow-drift/install/) from Chrome or Edge, with the FM-1 on USB
- [How to play it](https://ctro.net/slow-drift/manual/)

There are 42 kinds of world in six families (water, sky, forest, earth, night, life), each with 999 numbered worlds: 41,958 in all, every one with a made-up name. All the sound is made in code; there are no samples.

## Before you install

- **Back up first.** The FM-1 keeps every firmware's saves in the same memory. Slow Drift cannot read what another firmware saved, and saving a world may overwrite it.
- Your saved worlds may be gone after you switch to another firmware and back.
- To leave, install any other firmware the usual way, or M-VAVE's own from the [install page](https://ctro.net/slow-drift/install/).
- If it will not start, hold OCT- while you switch it on, then install any firmware.

You install it at your own risk.

## Building

    git clone --recursive https://github.com/ctro/slow-drift
    sh setup.sh              # the FM-1 kit's toolchain, about 400 MB
    sh test/all.sh           # every check
    python3 build.py         # the browser version, into build/web (serve it, it does not run from a file)
    sh port/install.sh       # build it and put it on the FM-1 that is plugged in

Needs git, node, clang, uv, Emscripten and, on a Mac, podman. Releases are built by GitHub from the tagged source.

`port/app` is the instrument, for the synth and the browser alike. Its sounds, beats, scales and kinds of world are written in `src/sounds.js`; `port/gen_tables.js` turns that into C. After a change on purpose to what is played or how it sounds, record the new reference with `node test/notes.js --keep` and `node test/sound.js --keep`.

## Credits and licence

Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and [felucca-bsp](https://github.com/hugelton/felucca-bsp), from Felucca by Leo Kuroshita (Hügelton Instruments). [MPL-2.0](LICENSE).

M-VAVE and FM-1 are trademarks of their owners. Slow Drift is not affiliated with M-VAVE.
