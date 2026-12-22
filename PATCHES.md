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
  enemy's crew bonus no longer came from your crew's task (a bug). An
  enemy that outranges you stands off beyond your reach and fires from
  there; any other closes right in, as his always did. It fixes ion
  damage first and runs with no gun working; a ship whose guns are all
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

## Patrols, police and the criminal record

- `voyage.cpp`, `voyage.h`: Whales' criminal reputation (shown on the ship
  screen, with his help text promising police, bounty hunters, capture at
  docks and friendlier pirates) had nothing raising it or reading it.
  Now: merchant freighters on the lanes can be let pass or raided (they
  run; their strongbox and some cargo are the prize); raiding, running
  from a patrol, bribing badly and firing on the police raise the record;
  it fades a point every four days; a fine or an arrest cuts it to a
  third. Patrol cutters (ion cannon, laser, hydrogen drive) stop those
  with a record on the core lanes (the left half of the map) and the
  wanted on the frontier: submit and pay, bribe, run or fight. Bounty
  hunters come for the wanted anywhere, with a friend for the most
  notorious. Port police at core docks and markets may recognise you:
  surrender, or cast off and do without that port this visit. Arrest is
  days in the cells and a fine; what can't be paid goes on the debt.
  Pirates may wave a known criminal through, and in the core you can call
  a patrol on them. Combat reputation keeps pirates off a little.
- `battle.cpp`, `battle.h`: police and hunters take prisoners (S
  surrenders); a merchant runs instead of fighting.
- `ship.cpp`: the criminal record fades in `update_rep`.
- `interface.cpp`: the port police check before the market and the dock;
  the main screen shows your record; travelling to the world you are on
  is refused (it took no time and rolled the encounters again).
- The save is version 2 (the law's counters and the port's state at the
  end); version 1 saves still load, and a newer version is refused
  rather than misread.

## The market in the save

- `voyage.cpp`: the save (version 3) keeps the events still moving prices
  (a gas crisis, a civil war, a motherlode), not only their news text, so
  a loaded voyage's market is the one that was left; before, the news
  came back without its effect. Versions 1 and 2 still load.

## Folders and logging

- The screens (`cuss/`) are read beside the program, wherever it starts;
  the save, scores and log go to `$XDG_STATE_HOME/rogue-star` (or
  `~/.local/state/rogue-star`, or Application Support on macOS).
- `ROGUESTAR_LOG=1` logs every main-screen key with cash and debt,
  arrivals, pirates, patrols, hunters, merchants, the port police, every
  change to the criminal record, battle results, parts bought and sold,
  surveys and endings to `rogue-star.log` there.
  `ROGUESTAR_PIRATES=0..100` forces the pirate chance and
  `ROGUESTAR_SEED=<n>` makes a new voyage repeatable (for testing and the
  preview). `ROGUESTAR_ENCOUNTER=hunter|patrol|merchant|pirates` forces
  that meeting on every trip.

## Windows (x64 and ARM64)

Built in MSYS2 with clang (UCRT64 for x64, CLANGARM64 for ARM64) against
PDCurses 3.9 in the Windows console, linked statically
(`asciiverse/win-pdcurses.sh` pins it), as `roguestar.exe` in
`rogue-star-<target>.zip`. What had to change, all under `_WIN32`:

- `window.h`, `window.cpp`: `checked_getch()` (which ends the game when
  the terminal is gone, through `tcgetattr()`) is Unix only; on Windows
  `getch()` is curses' own.
- `files.cpp`: MinGW's `dirent` has no `d_type`, so directories are told
  apart with `stat()`.
- `voyage.cpp`: the program's folder comes from `GetModuleFileNameA()`
  (declared by hand: `<windows.h>` defines `interface`, a name the game
  uses), folders are made with Windows' one-argument `mkdir()`, and the
  save, scores and log go to `%APPDATA%\rogue-star`.

## Packaging (new files)

- `asciiverse/win-pdcurses.sh`: PDCurses 3.9 for the Windows build,
  pinned by its commit.
- `asciiverse/build.sh`, `asciiverse/package.sh`, `asciiverse/README.txt`,
  `asciiverse/record.sh` and the preview `asciiverse/rogue-star.cast`.
- `.github/workflows/release.yml`: static Linux (Alpine, musl, x86-64 and
  ARM64) and macOS (Intel and Apple silicon) archives and SHA256SUMS on a
  tag.

- **A closed terminal ends the game**: every key read goes through
  `checked_getch()` (`window.cpp`, put in place of `getch()` by
  `window.h`). When `getch()` returns ERR and the terminal is gone, it
  restores the screen and exits. Before, a game that lost its terminal
  without a hangup signal (started with setsid or nohup, for example)
  spun at full CPU for ever.
