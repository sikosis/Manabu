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

Launch `./Manabu` from Tracker, or pass a deck path to it in Terminal. On a normal launch, Manabu reopens the last deck you opened. **File → Open Recent** lists up to five decks, newest first. Use **File → Open decks** to load one or more `.dkf` files, or **File → New deck** to create one. Select a deck and click one of the five boxes. Each button shows the current card count. Type your answer and press Enter or **Check**, or use **Flip card** and grade yourself with **Again** or **Correct**. After grading, **Next card** continues the review. **Reverse sides** switches the prompt direction.

Use **Add card…**, **Edit current card…**, or **Edit Deck…** to open a separate editor window. Click **Save card** or **Save name** to write the deck. Manabu shows the saved file path, updates the counts, and shows a newly added card in Box 1. If you close the editor with unsaved changes, it offers to save, discard, or keep editing. In **Edit Deck…**, use **Insert →** to add an arrow at the cursor. **Move to Trash…** asks for confirmation and moves the deck file to Haiku’s Trash, where Tracker can restore it. The study window uses green for successful answers and saves, amber for cards to review again, red for errors, and blue for general updates.

Each side can contain text, an image, or both. Use **Browse…** next to the front or back image field to pick a local image that Haiku can read, such as a PNG or JPEG. Clear the path to remove it. Manabu stores image references in the DKF file. Images under the deck’s folder use relative paths, so you can move the deck and those images together.

New cards and imported cards without saved progress start in **Box 1**. A correct answer advances the card one box, up to **Box 5**. An incorrect answer sends it straight back to **Box 1**. Keep each card focused on one concept. Each pass reviews the cards that were in the selected box when the pass began. Click a box again to start a fresh pass. Choose Box 1 more often and the higher boxes less often. Manabu leaves review timing to you.

Existing DKF decks keep their progress. Their stored pile numbers count in the opposite direction, so an old pile 5 is shown as Box 1 and an old pile 1 as Box 5. Answers ignore leading and trailing whitespace and ASCII letter case.

File panels start in the launch directory. When launched from Tracker with the home directory as the working directory, they start beside the Manabu executable.

**Help → About Manabu** shows the installed version, project credits, the source for Sebastian Leitner’s study method, and Manabu’s copyright and MIT licence.

## Example decks

Open either deck with **File → Open decks** and start in Box 1. The prompt is in English and the answer is in Dutch. Use **Flip card** and grade yourself if your answer differs in wording.

- [Dutch Basics](examples/DutchBasics_en_nl.dkf) has 18 cards covering greetings, everyday phrases and basic vocabulary.
- [Dutch Travel](examples/DutchTravel_en_nl.dkf) has 18 cards covering trains, directions, restaurants, accommodation and getting help.

## Command line

```sh
./build/manabu-cli new Japanese.dkf Japanese
./build/manabu-cli add Japanese.dkf '水' 'water' '水を飲む'
./build/manabu-cli list Japanese.dkf
./build/manabu-cli study Japanese.dkf 1
./build/manabu-cli study Japanese.dkf 2 --reverse
```

`study` defaults to Box 1. Enter `/quit` or send EOF to end a pass. Use `manabu-cli --help` for the rename, edit and image commands. The edit and image commands take the card number shown by `list`. The CLI prints image paths and accepts `y` or `n` to grade an image-only answer.

Both interfaces save each completed answer and each saved edit to the deck file. Use a writable folder for decks and their companion `.lock` files. If another session changes a deck, reopen it before saving again. Manabu preserves existing DKF metadata, including sound references. It stores its card image paths in `front_image` and `back_image` elements.

## Icon and license

Manabu’s icon pairs jade and paper flashcards with a vermilion sun. The [SVG source](resources/manabu.svg) is used for the README artwork and the [native HVIF icon](resources/manabu.hvif). Regenerate the Tracker icon with `icon2icon resources/manabu.svg resources/manabu.hvif` and the README image with `rsvg-convert -w 192 -h 192 resources/manabu.svg -o resources/manabu.png`.

[MIT](LICENSE), matching the upstream license.
