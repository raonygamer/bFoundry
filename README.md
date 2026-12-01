# Blackout I18N

Blackout I18N provides the versioned `blackout-i18n.localization.1` service. Declare a dependency on `blackout-i18n` in the module manifest. Register text, translations, and assets in the consumer's load callback. Use UTF-8 for text and BCP 47 tags for languages.

## Registering a localization asset

Place the JSON file inside the module package and register its relative path. This example registers a key owned by a module with the manifest ID `mission-journal`.

```cpp
#include <blackout/LocalizationAssets.hpp>

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*)
{
    return api && blackout::LocalizationAssets::publish(*api, "assets/locales/journal.json");
}
```

```json
{
  "keys": {
    "mission-journal/remaining": "{count, plural, one {# mission} other {# missions}}"
  }
}
```

A translation pack can supply the following asset independently. A pack can declare several languages, contribute to an existing language, or register translations before the owning module loads.

```json
{
  "languages": [
    { "id": "pt-BR", "display_name": "Português (Brasil)", "fallback": "en-US" }
  ],
  "translations": {
    "pt-BR": {
      "mission-journal/remaining": "{count, plural, one {# missão} other {# missões}}"
    }
  }
}
```

Acquire `blackout::I18N` through `blackout::ServiceRef` and call `text` with the key and named arguments. Pass an explicit language for an independent lookup. Omit the language to use the active selection. The SDK returns owned strings. Enumeration passes borrowed strings valid for the duration of the callback.

## Resolution and ownership

- A key belongs to the module named before its first slash. Each contributor can update its own entries. Translations of a key can come from any module.
- For the same key, language, and domain, the highest integer priority wins. The default priority is zero. Ties resolve by ascending module ID. Resolving a duplicate language merges its domains. The first contributor in ascending ID order supplies its display name and the first nonempty fallback applies.
- Resolution tries the requested language, its explicit fallback, less specific parent tags, and finally US English. Each tag is visited once. Missing translations use the key's default text. Unknown keys return the identifier.
- On discs with British English text as the only English text asset, US English falls back to British English. A translation pack can use the same English fallback tag on both discs. Text and speech availability are checked independently.
- Translation resources can include a `resources` array. Each entry declares a `language`, scoped `key`, `domain` and package-relative `path`. Available domains are `interface`, `game_text`, and `speech`. Registering an asset validates its relative paths and applies its contents together.
- A connected module owns its registrations for its loaded lifetime. It can call `clear` to withdraw its contributions together. Other contributors retain their registrations. The loader releases the owner's registration when initialization fails or the module retires.
- Publish a `blackout::LanguageObserver` to refresh cached content when the language or its registered resources change. Observer callbacks run outside the catalog lock.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-i18n`. The build writes `blackout-i18n@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
