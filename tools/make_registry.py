#!/usr/bin/env python3
"""Builds the Seeed Sticky Playground registry entry for this firmware.

Seeed's registry -- github.com/Seeed-Projects/reterminal-sticky-playground-registry
-- is the contribution layer behind the Sticky Playground catalogue. A merged
entry becomes a card on Seeed's site with a browser flashing page beside it,
which is the same job docs/index.html does here, done by them.

There are two ways in. The SOURCE path hands over a buildable tree and lets
their GitHub Actions compile it; it takes PlatformIO projects now, but it
packages the build's own flash map, and Toybox v2 also writes a base-font
partition (0x5F0000) that make_image.sh produces outside the PlatformIO build.
A source entry would ship without it and draw boxes for Chinese, Japanese and
Korean, so Toybox stays on the other path.

The FIRMWARE-ONLY path takes the tested binaries with a manifest that records
every offset, byte size and SHA-256, plus an upstream source URL and licence.
That is what this writes, from the same five parts the web installer serves --
so what Seeed would flash is byte-identical to what this project's own page
flashes, which is the only definition of "compatible" worth having.

Run it after tools/make_image.sh:

    python3 tools/make_registry.py [--preview path/to/photo.jpg]

It writes dist/registry/toybox/, which is copied into a clone of the registry
as firmwares/toybox/ and validated there with `npm run validate`.
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'dist', 'registry', 'toybox')

# The registry flashes one package at fixed offsets, so the five parts the
# installer page writes individually are the five parts named here. Same
# offsets, same files, same order -- see tools/make_image.sh and docs/index.html.
#
# Names are theirs, not ours: the validator wants a bare .bin filename beside
# the manifest, and a reviewer reading someone else's package should not have
# to learn a private naming scheme to see that it is an ordinary ESP32-S3
# layout.
PARTS = [
    ('docs/firmware/toybox-boot.bin', 'bootloader.bin', 0x0),
    ('docs/firmware/toybox-parts.bin', 'partitions.bin', 0x8000),
    ('docs/firmware/toybox-ota0.bin', 'boot_app0.bin', 0xE000),
    ('docs/firmware/toybox-app.bin', 'toybox.bin', 0x10000),
    # v2: the common CJK sets left the app for their own partition. Without
    # this part a Seeed-flashed Sticky draws boxes for Chinese, Japanese and
    # Korean. Renamed .bin for the validator; the bytes are the TFP2 pack.
    ('docs/firmware/base_font.tfp', 'base_font.bin', 0x5F0000),
]

SOURCE_URL = 'https://github.com/z4b333/sticky-toybox'


def digest(path):
    data = open(path, 'rb').read()
    return len(data), hashlib.sha256(data).hexdigest(), hashlib.md5(data).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    # Their rule for a community card: "a real Sticky screenshot or photo".
    # This project's own screens are rendered by the test harness on a PC --
    # the firmware's own drawing code, but not a photograph of the device --
    # so a real photo has to be passed in, and the script says so loudly when
    # one is not.
    ap.add_argument('--preview', help='a photograph of the firmware running on a Sticky')
    ap.add_argument('--preview-alt', default='Toybox running on a reTerminal Sticky',
                    help='what the photograph shows, for the card (180 characters at most)')
    args = ap.parse_args()

    # The extension follows the source. A photograph is a JPEG and weighs a
    # third of a megabyte; the same picture forced into a PNG is seven times
    # that, in a pull request somebody has to review.
    ext = os.path.splitext(args.preview)[1].lower() if args.preview else '.png'
    if ext not in ('.png', '.jpg', '.jpeg'):
        sys.exit('preview must be .png, .jpg or .jpeg, not %s' % ext)


    vpath = os.path.join(ROOT, 'docs/firmware/version.json')
    if not os.path.exists(vpath):
        sys.exit('no docs/firmware/version.json -- run tools/make_image.sh first')
    info = json.load(open(vpath))
    # Their version strings have no leading v, and the directory is named after
    # this exactly: firmware/<version>/manifest.json is checked by string.
    version = info['version'].lstrip('v')

    fw = os.path.join(OUT, 'firmware', version)
    if os.path.isdir(OUT):
        shutil.rmtree(OUT)
    os.makedirs(fw)
    os.makedirs(os.path.join(OUT, 'assets'))

    parts = []
    for src, name, offset in PARTS:
        s = os.path.join(ROOT, src)
        if not os.path.exists(s):
            sys.exit('missing %s -- run tools/make_image.sh first' % src)
        shutil.copy(s, os.path.join(fw, name))
        size, sha, md5 = digest(s)
        parts.append({'path': name, 'offset': offset, 'size': size,
                      'sha256': sha, 'md5': md5})

    # Offsets must not overlap, and the validator checks it. Cheaper to fail
    # here, where the message can say which two.
    ordered = sorted(parts, key=lambda p: p['offset'])
    for a, b in zip(ordered, ordered[1:]):
        if a['offset'] + a['size'] > b['offset']:
            sys.exit('%s runs into %s' % (a['path'], b['path']))

    manifest = {
        'name': 'Toybox',
        'version': version,
        # The module carries octal PSRAM on the same lines QIO would want, so
        # dio is not a preference here -- a QIO header makes the ROM read the
        # bootloader as garbage. See platformio.ini.
        'flashSize': '16MB',
        'flashMode': 'dio',
        'flashFreq': '80m',
        'baudRate': 921600,
        # MUST stay true, and for a reason worth repeating outside this repo:
        # Toybox carries no Improv serial, so esp-web-tools cannot recognise
        # the device as already running this firmware. With prompt_erase false
        # it answers that by silently erasing the whole chip before writing.
        # Seen on real hardware, confirmed from a flash dump.
        'new_install_prompt_erase': True,
        'builds': [{'chipFamily': 'ESP32-S3', 'parts': parts}],
    }
    json.dump(manifest, open(os.path.join(fw, 'manifest.json'), 'w'), indent=2)

    integration = {
        'schemaVersion': 1,
        'id': 'toybox',
        'name': 'Toybox',
        'group': 'community',
        'catalogSection': 'community',
        # Drives the Community Firmwares filter on Seeed's catalogue. Added to
        # the schema after the entry was first merged, and added to the live
        # entry by hand -- so a generator that did not emit it would quietly
        # take Toybox out of the ereader filter on the next update PR.
        'category': 'productivity',
        'mode': 'flash',
        # v2.0.0 (owner, 1 Dec 2026): stable, and the v2 wording below.
        'status': 'stable',
        'summary': ('Read, play, plan and pin notes on e-paper. EPUBs with Readest and '
                    'KOReader sync, games, everyday tools, and updates over Wi-Fi.'),
        'description': (
            'Toybox is free firmware that makes the reTerminal Sticky a calm e-paper '
            'companion: no feeds, no endless scrolling. Read EPUBs, with every picture '
            'prepared on the Sticky itself and your progress '
            'and highlights kept in step with Readest or KOReader. Write a note on your '
            'phone and pin it, so it stays on the screen with the power off. Pick a game: '
            'Wordle, Sudoku, Mines, Four in a Row, Blackjack, Memory and more. Keep a '
            'calendar, cook a recipe step by step with timers, study flashcards, or check '
            "the room's climate and another city's clock. Home shows the time, today's "
            'events and your reading streak. Setup takes a minute on first boot, and new '
            'versions arrive over Wi-Fi with your books, notes and settings kept. In '
            'English, Thai, Chinese, Japanese, Korean and Vietnamese.'
        ),
        'author': {'name': 'z4b333', 'url': 'https://github.com/z4b333'},
        'origin': {'name': 'sticky-toybox', 'url': SOURCE_URL},
        'source': {'url': SOURCE_URL, 'license': 'MIT'},
        'support': {'url': SOURCE_URL + '/issues'},
        'documentationUrl': 'https://z4b333.github.io/sticky-toybox/',
        'compatibility': {
            'devices': ['reterminal-sticky'],
            'notes': ('Tested on reTerminal Sticky production hardware; drives both the '
                      'SSD1677 and SSD2677 panels. Needs a FAT32 microSD card for books, '
                      'pictures and recipes; notes, settings and reading positions work '
                      'without one. Updates over Wi-Fi and reading sync need a home Wi-Fi.'),
        },
        'assets': {
            'preview': 'assets/preview' + ext,
            'previewAlt': args.preview_alt,
        },
        'tags': ['ereader', 'notes', 'games', 'epaper', 'readest', 'koreader'],
        'flash': {
            'versions': [{
                'version': version,
                'channel': 'stable',
                'manifestPath': 'firmware/%s/manifest.json' % version,
            }],
            'notes': [
                {'title': 'Device connection',
                 'description': 'Connect reTerminal Sticky with a USB-C data cable and use '
                                'desktop Chrome or Edge. A charging cable will not do.'},
                {'title': 'Installation',
                 'description': 'The package writes the bootloader, partition table, OTA '
                                'data block, application and the built-in Chinese, Japanese '
                                'and Korean font. Leave the erase-device box unchecked: '
                                'unchecked, settings, notes and saves survive a reinstall, '
                                'including one over Toybox 1.x. Erasing clears only the '
                                "Sticky's own memory; the SD card, with its books and "
                                'reading places, is never touched.'},
                {'title': 'First boot',
                 'description': 'A short setup walks through language, font, Home, home '
                                'Wi-Fi and clock, weather location and reading sync; every '
                                'step can be skipped and changed later in Settings. Hold '
                                'either side button while it powers on to reach the '
                                'service screen.'},
                {'title': 'Later updates',
                 'description': 'With a home Wi-Fi saved, new versions install from the '
                                'Sticky itself: Settings > DEVICE > Update & about > CHECK '
                                'FOR UPDATE. A version that cannot start goes back to the '
                                'previous one by itself.'},
                {'title': 'Storage',
                 'description': 'On a FAT32 card: books in /books, pictures in '
                                '/wallpapers, recipes in /recipes, and notes and '
                                'flashcard decks in /notes and /decks.'},
            ],
        },
    }
    # firmware.json, not integration.json: the registry was reorganised in
    # September 2026 -- integrations/ split into firmwares/, examples/ and
    # printables/, and the entry file was renamed with it.
    json.dump(integration, open(os.path.join(OUT, 'firmware.json'), 'w'), indent=2)

    preview = os.path.join(OUT, 'assets', 'preview' + ext)
    if args.preview:
        shutil.copy(args.preview, preview)
        note = 'a photograph of the device'
    else:
        shutil.copy(os.path.join(ROOT, 'docs/shots/hub.png'), preview)
        note = 'A HARNESS RENDER, not a photograph -- replace before submitting'
        print('warning: no --preview given, so the preview is a harness render.\n'
              '         Seeed asks a community entry for a real screenshot or photo.',
              file=sys.stderr)

    # The release tag's commit, not HEAD: a site or docs commit on top of a
    # release leaves the binaries alone, and the README should name the build.
    commit = subprocess.run(['git', 'rev-list', '-n', '1', 'v' + version], cwd=ROOT,
                            capture_output=True, text=True).stdout.strip()
    if not commit:
        commit = subprocess.run(['git', 'rev-parse', 'HEAD'], cwd=ROOT,
                                capture_output=True, text=True).stdout.strip()
    open(os.path.join(OUT, 'README.md'), 'w').write(README % {
        'version': version, 'date': info.get('date', ''), 'commit': commit,
        'app': parts[3]['size'], 'sha': parts[3]['sha256'], 'preview': note,
    })

    print('wrote %s' % os.path.relpath(OUT, ROOT))
    print('  version %s, %d parts, %d bytes of application'
          % (version, len(parts), parts[3]['size']))


README = """# Toybox

Read, play, plan and pin notes on e-paper: an EPUB reader with Readest and
KOReader sync, notes you write on your phone and pin to the screen, games, the
everyday tools, and new versions over Wi-Fi.

## What it does

- **Reader.** EPUBs off the card, with the book's own contents list, adjustable
  type and spacing, and screen rotation. Every JPEG and PNG in a book is
  prepared on the Sticky the first time the book opens -- no optimizer or PC
  tool -- and a wide picture becomes several pages. Progress and highlights
  sync with Readest or KOReader, and a Readest library can be browsed and
  downloaded on the device.
- **Fonts.** Noto Sans or Prompt built in, or a family off the card in
  CrossInk's `.cpfont` format: the device's own text and one face each for
  books, notes, flashcards and recipes.
- **Notes.** Written on a phone over the Sticky's own Wi-Fi or the home
  network, or read from a Markdown file on the card. A pinned note stays on the
  panel with the power off.
- **Games.** Wordle, Sudoku, 2048, Mines, XO, Ships, Four in a Row, Blackjack,
  Higher or lower, Memory, Codebreaker and Hanoi. Boards and streaks are saved
  as you play.
- **Tools.** Calendar with reminders, timer and stopwatch, focus timer, world
  clock, room climate, level, coin, dice, random number, a picker, flashcards,
  and recipes with step timers.
- **Home.** The time, the room's temperature and humidity, pages read today,
  the reading streak, today's events and the book being read.
- **Updates.** Over Wi-Fi from the project's site, from a computer on the same
  network, or from the SD card. A version that cannot start falls back to the
  previous one.
- **Languages.** English, Thai, Chinese, Japanese, Korean and Vietnamese, with
  optional font packs for the rarer CJK characters installed from the
  project's own page.

## Controls

Touch throughout. Two side buttons page lists, turn book pages and step through
recipe steps; the power button opens the options in the reader. Holding either
side button at power-on reaches the service screen.

## Package origin

Built from [sticky-toybox](https://github.com/z4b333/sticky-toybox) at
`%(commit)s`, tagged `v%(version)s`, dated %(date)s. The five binaries here are
the same files the project's own web installer serves at
<https://z4b333.github.io/sticky-toybox/> -- produced by `tools/make_image.sh`
and packaged for this registry by `tools/make_registry.py`, so the two installers
write identical bytes.

Application: %(app)d bytes, SHA-256 `%(sha)s`.

Firmware-only rather than a source build: besides the PlatformIO application,
v2 writes a base-font partition (`base_font.bin` at `0x5F0000`, the common
Chinese, Japanese and Korean characters) that is produced outside the
PlatformIO build.

## Storage

A FAT32 microSD card holds books (`/books`), pictures (`/wallpapers`), recipes
(`/recipes`), and optionally notes (`/notes`, as `.md` or `.txt`) and flashcard
decks (`/decks`, as `.tsv`, `.csv` or `.txt`) to import. Notes, settings, saved
games and reading positions live in the device's own flash and need no card.

## Physical device test

Preview image: %(preview)s.

Tested on reTerminal Sticky production hardware with this package:

- [ ] Power-on and first boot, through the setup
- [ ] Main workflow: a book opened, read and synced; a note written and pinned
- [ ] Touch and both side buttons
- [ ] Reboot with saved state intact (notes, settings, reading position)
- [ ] USB reconnection and one repeated install, erase box unticked
- [ ] Update over Wi-Fi offered and refused cleanly when already current
"""


if __name__ == '__main__':
    main()
