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

Launch `./Manabu` from Tracker, or pass a deck path to it in Terminal. Use **File → Open decks** to load one or more `.dkf` files, or **File → New deck** to create one. Select a deck and pile, type your answer, and press Enter or **Check answer**. **Reverse sides** switches the prompt direction. The card editor can add a card, edit the current card, or rename the selected deck.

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

`study` defaults to pile 5. Enter `/quit` or send EOF to end a pass. Use `manabu-cli --help` for the rename and edit commands. The edit command takes the card number shown by `list`.

Both interfaces save each completed answer and each saved edit to the deck file. Use a writable folder for decks and their companion `.lock` files. If another session changes a deck, reopen it before saving again. Manabu preserves existing DKF metadata such as sound and image references when saving. Reviews use the text on each card.

## Icon and license

Manabu’s icon pairs jade and paper flashcards with a vermilion sun. The [SVG source](resources/manabu.svg) is used for the README artwork and the [native HVIF icon](resources/manabu.hvif). Regenerate the Tracker icon with `icon2icon resources/manabu.svg resources/manabu.hvif` and the README image with `rsvg-convert -w 192 -h 192 resources/manabu.svg -o resources/manabu.png`.

[MIT](LICENSE), matching the upstream license.
