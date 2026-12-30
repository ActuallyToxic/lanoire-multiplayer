# L.A. Noire multiplayer (experiment)

Goal: see a second player walk around the city in L.A. Noire on PC. Co-op cases would come much later, if at all.

**Status: there is no mod to play yet.** The player and partner can be read live. A test plugin can send
the partner 10 metres ahead with F8, and stop them following with F9. F5 swaps how you and the partner look (works, longer test still to do), F2 makes the partner copy you live (works for walking, falls behind when a run starts). Another one saves and restores a car with F6 and the notebook with F11.

- [docs/MAP.md](docs/MAP.md): what is inside the game and what multiplayer would use
- [docs/PLAN-partner-plugin.md](docs/PLAN-partner-plugin.md): the next step, a plugin that moves the partner
- [docs/PLAN-true-multiplayer.md](docs/PLAN-true-multiplayer.md): the other route, one shared world with the host in charge
- [docs/PLAN-second-pc.md](docs/PLAN-second-pc.md): how two PCs will see each other walk. The connection works (tested 2026-12-30). Both walking at once (F3 host, F4 guest) is built, not run yet
- `map/classes.csv`: game classes, with method table address and parents
- `map/fields.csv`: named fields, with their offset inside the object
- `map/singletons.csv`: where each manager's global pointer probably is
- `plugin/`: the plugins' source and tests. `build.sh` builds ActuallyToxic's partner plugin, `build.py` the frame watcher
- `map/save_objects.csv`: classes the game can save, with their save and load code
- `tools/`: the scripts that made these. None of them change the game

## Remake the map
You need your own copy of the game, build 2675.1, and Python 3. Nothing else to install.

    python -I tools/class_map.py "<game folder>/LANoire.exe" map/classes.csv
    python -I tools/field_map.py "<game folder>/LANoire.exe" map/classes.csv map/fields.csv map/singletons.csv
    python -I tools/save_map.py "<game folder>/LANoire.exe" map/classes.csv map/save_objects.csv

## Look at the running game
These open the game with read rights only. Load a save first.

    python -I tools/live.py          check the managers, player and partner
    python -I tools/watch.py 15      show positions for 15 seconds

## Rules
- Never put game files in this repo.
- Mark every finding as read from the file, tested in the game, or theory.
