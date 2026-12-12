# Helpers for the menu pak

`tools/menu-pak.py` builds the pak that adds our rows to the game's Options menu; `docs/settings-integration.md` ("The one-row pak") describes the recipe, the checks and the test. These two helpers do the binary work it cannot do in plain Python.

- `assetjson/`: cooked UE 5.4 `.uasset` to UAssetAPI JSON and back, with the game's `.usmap`. It references UAssetAPI's source, built outside the repo from its tagged release v1.1.0:

  ```bash
  dotnet build tools/game-menu/assetjson -c Release -p:UAssetApiDir=/path/to/UAssetAPI-1.1.0/UAssetAPI
  ```

- `pakfile/`: writes and lists the small legacy `.pak` that carries the Gameplay Tags ini (repak, pinned by commit in `Cargo.toml`):

  ```bash
  cargo build --release --manifest-path tools/game-menu/pakfile/Cargo.toml
  ```

retoc (trumank, 0.1.5, built from its source release) converts the game's containers to legacy assets and packs ours. Reading the game's own containers needs an Oodle decoder; see the doc.

Everything these produce is the player's own game data: build it locally and never commit it. `.gitignore` covers the build folders and the asset and pak file types.
