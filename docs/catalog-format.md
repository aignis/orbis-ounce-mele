# Game catalog format

`games/catalog.json` uses schema version `1`. It keeps game-specific detection
data outside the generic wizard. `entries` are checked in order against paths
relative to the selected dump root.

Each entry requires an `id`, `name`, `elf_relpath`, and `status`. Optional
fields are:

- `expected_sha256`: mark the entry `Unknown` if the detected executable does
  not match this digest.
- `build_config`: path relative to the catalog; the wizard loads the first
  `Supported` entry's profile when opened with `--catalog`.
- `profile`: informational path for a profile that is not yet a build config.
- `notes_en` and `notes_es`: localized status text shown by the GUI.
- `is_launcher`: identifies a collection launcher for catalog consumers.

Example:

```json
{
  "schema": 1,
  "collection": "Example Collection",
  "entries": [
    {
      "id": "example-game",
      "name": "Example Game",
      "elf_relpath": "Game/Game.elf",
      "status": "Supported",
      "expected_sha256": "0123456789abcdef",
      "build_config": "example/build-config.json",
      "notes_en": "Verified executable",
      "notes_es": "Ejecutable verificado"
    }
  ]
}
```
