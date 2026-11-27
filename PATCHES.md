# Changes from upstream

This is the Asciiverse edition of [Rogue Star](https://github.com/Whales/rogue-star)
by Whales (2013 to 2014), GPL-2.0 (`LICENSE`). Upstream is the `upstream`
remote; the `asciiverse` branch starts from upstream's `master` (31
commits, last on 2014-06-09) and finishes the game. VISION.md says what
Whales meant and which choices were made without him.

## The game (commit "A whole game", 2026-11-15)

- `voyage.cpp`, `voyage.h` (new): pirates after travel, uncharted worlds
  and surveys, the Precursor fragments and the Vault, the debt deadline
  and the endings, hiring crew, saving and loading, scores, the folders
  and the session log.
- `battle.cpp`, `battle.h`: `main_loop` returns how the battle ended
  (`check_end`: a ship with no crew is out; far enough away, you escape);
  the battle drawn plainly (his cuss layout drew none of its fields); the
  first ship targeted by default; the jump engine setting flees.
- `planet.h`, `planet.cpp`: `uncharted`, `surveyed`, `find`.
- `interface.cpp`: no market or dock on uncharted worlds, which the best
  price markers also skip; pirates after each trip; survey (V), hire (H)
  and save-and-quit (Q) on the main screen with a panel for the goal, crew
  and fragments; the game saves on every return to the main screen.
- `main.cpp`: a title screen with New, Continue, help and the best voyage.
- Fixed: the star map hung for any world name longer than 12 letters
  (`12 - name.length()` in unsigned arithmetic).
- Fixed (`window.cpp`): popups measured their width with the colour tags
  counted, so a long coloured message got a window off the screen and
  never showed (the pirates' hail did that); measured on the plain text
  now, at most 80 wide.

## Weapon ranges and more ship parts

- `battle.cpp`, `battle.h`: Whales' "TODO: Implment weapon ranges". Every
  gun has a reach and holds its charge until the target is that close;
  the battle screen lists your guns with their reach and state. His two
  copies of the firing code are one (`fire_guns`), as his own TODO asked,
  and the crew, shields and repairs are one `upkeep` for both sides. The
  enemy's crew bonus no longer came from your crew's task (a bug). The
  enemy now closes until its guns reach, then holds and evades, fixes ion
  damage first, and runs with no gun working; a ship whose guns are all
  wrecked strikes its colours. A part destroyed by a hit no longer leaves
  the message reading past the end of the list.
- `ship.h`, `ship.cpp`, `data.cpp`: fifteen new parts, added after his
  seven so old saves keep theirs: mass driver, laser array, missile rack
  and ion cannon (knocks parts out once the shields are down; the crew's
  "Fix EMP" task, which had nothing to fix, now matters), heavy plating,
  deflector shield, spare fuel tank, ECM suite, repair drones, survey
  scanner, large cargo hold, crew quarters, and an engine for each of the
  other three fuels (RF-2 Scoop Drive on raw fuel, HX-4 H2 Drive on
  hydrogen, Fusion Torch on uranium). His "test device" is the targeting
  unit, in the same place. Devices have a kind and a power.
- One engine at a time (his "TODO: Limit us to one engine"): buying an
  engine trades the old one in, and the dock buys back fuel the new one
  cannot burn. The fuel tank is 1000 plus the spare tanks (his "TODO:
  Chaaaaange" on `fuel_cap`). A wrecked or ion-struck engine gives no
  evasive speed. Berths' bunks (defined, never used) are the room for
  hiring crew.
- `interface.cpp`: the dock shows what the selected part does; its price
  and amount columns scroll with the list (they stayed put); the "U"
  upgrade key, which only printed "Not implemented", is gone.
- `planet.cpp`: a world that does not trade a fuel sold it at the dock for
  nothing (price -1 divided by 10); it sells it at the top price and half
  again.
- `voyage.cpp`: pirates carry the new guns, better ones later in the
  voyage; the survey scanner halves the danger of a landing and adds half
  to the finds.

## Folders and logging

- The screens (`cuss/`) are read beside the program, wherever it starts;
  the save, scores and log go to `$XDG_STATE_HOME/rogue-star` (or
  `~/.local/state/rogue-star`, or Application Support on macOS).
- `ROGUESTAR_LOG=1` logs every main-screen key with cash and debt,
  arrivals, pirates, battle results, parts bought and sold, surveys and
  endings to `rogue-star.log` there.
  `ROGUESTAR_PIRATES=0..100` forces the pirate chance and
  `ROGUESTAR_SEED=<n>` makes a new voyage repeatable (for testing and the
  preview).

## Packaging (new files)

- `asciiverse/build.sh`, `asciiverse/package.sh`, `asciiverse/README.txt`,
  `asciiverse/record.sh` and the preview `asciiverse/rogue-star.cast`.
- `.github/workflows/release.yml`: static Linux (Alpine, musl, x86-64 and
  ARM64) and macOS (Intel and Apple silicon) archives and SHA256SUMS on a
  tag.
