# Manabu

![Manabu icon showing two jade and cream flashcards](resources/manabu.png)

Manabu is a native flashcard app for Haiku. It recreates Bryce Groff’s [original Manabu](https://github.com/HaikuArchives/Manabu) using C++17 and the Haiku Application and Interface Kits. The desktop app and terminal app share the same Granule-compatible `.dkf` deck format and review progress. The only external library is libxml2, which the original also used.

## Build on Haiku

Install the libxml2 development files and pkg-config, then build and test.

```sh
pkgman install devel:libxml2 pkgconfig
make
make test
```

`make` builds `./Manabu` and `build/manabu-cli`. Use `make gui` or `make cli` to build one target. The Makefile uses Haiku’s `rc`, `xres`, `addattr` and `mimeset` to embed the app metadata and HVIF icon. On other systems with a C++17 compiler, GNU Make and libxml2 development files, `make test-cli` checks the shared engine through the CLI.

## Desktop

Launch `./Manabu` from Tracker, or pass a deck path to it in Terminal. Use **File → Open decks** to load one or more `.dkf` files, or **File → New deck** to create one. Select a deck and pile. Type your answer and press Enter or **Check**, or use **Flip card** and grade yourself with **Again** or **Correct**. After grading, **Next card** continues the review. **Reverse sides** switches the prompt direction.

Use **Add card…** or **Edit current card…** and click **Save card** to write the deck. Manabu shows the saved file path, updates the card count beside the deck name, and shows a newly added card in pile 5. Closing with the editor open offers to save or discard your changes.

Each side can contain text, an image, or both. Use **Browse…** next to the front or back image field to pick a local image that Haiku can read, such as a PNG or JPEG. Clear the path to remove it. Manabu stores image references in the DKF file. Images under the deck’s folder use relative paths, so you can move the deck and those images together.

New cards and imported cards without a pile start in pile 5. Correct answers move a card one pile toward 1. Incorrect answers move it one pile toward 5. Each pass reviews the cards that were in the selected pile when the pass began. To repeat a completed pile, select it again. Answers ignore leading and trailing whitespace and ASCII letter case. Other characters are compared as written.

**Help → About Manabu** shows the installed version, project credits and licence.

## Command line

```sh
./build/manabu-cli new Japanese.dkf Japanese
./build/manabu-cli add Japanese.dkf '水' 'water' '水を飲む'
./build/manabu-cli list Japanese.dkf
./build/manabu-cli study Japanese.dkf 5
./build/manabu-cli study Japanese.dkf 4 --reverse
```

`study` defaults to pile 5. Enter `/quit` or send EOF to end a pass. Use `manabu-cli --help` for the rename, edit and image commands. The edit and image commands take the card number shown by `list`. The CLI prints image paths and accepts `y` or `n` to grade an image-only answer.

Both interfaces save each completed answer and each saved edit to the deck file. Use a writable folder for decks and their companion `.lock` files. If another session changes a deck, reopen it before saving again. Manabu preserves existing DKF metadata, including sound references. It stores its card image paths in `front_image` and `back_image` elements.

## Icon and license

Manabu’s icon pairs jade and paper flashcards with a vermilion sun. The [SVG source](resources/manabu.svg) is used for the README artwork and the [native HVIF icon](resources/manabu.hvif). Regenerate the Tracker icon with `icon2icon resources/manabu.svg resources/manabu.hvif` and the README image with `rsvg-convert -w 192 -h 192 resources/manabu.svg -o resources/manabu.png`.

[MIT](LICENSE), matching the upstream license.
